#include "settings/config.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef enum { SAVE_NUMBER, SAVE_STRING, SAVE_WIDGET } ConfigSaveType;
typedef struct {
    const char *key;
    size_t offset, capacity;
    unsigned bit;
    ConfigSaveType type;
} ConfigSaveField;
#define ACCOUNT_FIELD (1u<<9)
#define STR(k,f,b) {k,offsetof(SvSettingsConfig,f),sizeof(((SvSettingsConfig *)0)->f),b,SAVE_STRING}
#define NUM(k,f,b) {k,offsetof(SvSettingsConfig,f),0,b,SAVE_NUMBER}
static const ConfigSaveField resources[]={
    STR("svTextFont",text_font,SV_CONFIG_TEXT_FONT), STR("svMapFont",map_font,SV_CONFIG_MAP_FONT),
    STR("svTextProfile",text_profile,SV_CONFIG_TEXT_PROFILE), STR("svMapProfile",map_profile,SV_CONFIG_MAP_PROFILE),
    STR("svGraphicsFilter",graphics_filter,SV_CONFIG_GRAPHICS_FILTER), STR("svPcfFilter",pcf_filter,SV_CONFIG_PCF_FILTER),
    NUM("graphicsForceOutline",graphics_force_outline,SV_CONFIG_OUTLINE),
    NUM("graphics",graphics,SV_CONFIG_GRAPHICS), STR("graphic_tiles",graphic_tiles,SV_CONFIG_TILESET),
    STR("nick",nick,ACCOUNT_FIELD)
};
#undef STR
#undef NUM
static int numeric_value(const SvSettingsConfig *config,const ConfigSaveField *field)
{
    if (field->type==SAVE_WIDGET) return (config->widget_visibility&field->bit)!=0;
    return *(const int *)((const char *)config+field->offset);
}
static bool equal(const SvSettingsConfig *a, const SvSettingsConfig *b, const ConfigSaveField *f)
{
    if (f->type!=SAVE_STRING) return numeric_value(a,f)==numeric_value(b,f);
    return !strcmp((const char *)a+f->offset,(const char *)b+f->offset);
}
static bool valid(const SvSettingsConfig *c,const ConfigSaveField *f)
{
    if (f->type==SAVE_WIDGET) return true;
    const char *value=(const char *)c+f->offset;
    if (f->type==SAVE_STRING) {
        const char *end=memchr(value,0,f->capacity);
        if (!end || strpbrk(value,"\r\n") || (*value &&
            (*value==' ' || *value=='\t' || end[-1]==' ' || end[-1]=='\t'))) return false;
        if (f->bit==SV_CONFIG_GRAPHICS_FILTER || f->bit==SV_CONFIG_PCF_FILTER)
            return !strcmp(value,"nearest") || !strcmp(value,"linear") || !strcmp(value,"pixelart");
        return true;
    }
    int n=numeric_value(c,f);
    return f->bit==SV_CONFIG_OUTLINE?n>=-1 && n<=6:n>=0 && n<=2;
}
static bool line_key(const char *line,size_t size,const char *key)
{
    while (size && (*line==' ' || *line=='\t')) { line++;size--; }
    size_t n=strlen(key);
    return size>=n && !memcmp(line,key,n) && (size==n || line[n]==' ' || line[n]=='\t' || line[n]=='\r');
}
static bool password_line(const char *line,size_t size)
{
    while (size && (*line==' ' || *line=='\t')) { line++;size--; }
    if (size && *line=='#') { line++;size--; }
    return line_key(line,size,"pass");
}
static SvFileResult save_fields(const SvFilePath *target,
    const SvSettingsConfig *opening,const SvSettingsConfig *edited,unsigned mask,
    unsigned *saved,unsigned *conflicts,const ConfigSaveField *fields,size_t count,
    bool widget_save)
{
    SvFilePublication op={0};
    SvSettingsConfig current;
    char *bytes=NULL;
    size_t size=0;
    unsigned changed=0,clash=0,accepted=0,already=0;
    SvFileResult result=SV_FILE_INVALID;
    if (saved) *saved=0;
    if (conflicts) *conflicts=0;
    if (!target || target->owner!=SV_FILE_PROFILE || !opening || !edited ||
        !opening->overwrite_allowed || !edited->overwrite_allowed) return result;
    for (size_t i=0;i<count;++i) {
        const ConfigSaveField *f=&fields[i];
        if (!(mask&f->bit)) continue;
        if (!valid(edited,f)) return SV_FILE_INVALID;
        if (f->type==SAVE_WIDGET || !equal(opening,edited,f)) changed|=f->bit;
    }
    if (!changed) return SV_FILE_OK;
    /* Observe before rereading: commit detects replacement during the read/merge. */
    result=sv_file_publish_begin(&op,target,false);
    if (result!=SV_FILE_OK && result!=SV_FILE_REPLACE_REQUIRED) return result;
    if (op.existed) {
        FILE *in=sv_file_open(target,"rb");
        if (!in) { result=SV_FILE_IO;goto end; }
        bytes=malloc(4*1024*1024+1);
        if (!bytes) { fclose(in);result=SV_FILE_IO;goto end; }
        size=fread(bytes,1,4*1024*1024+1,in);
        bool failed=ferror(in) || size>4*1024*1024;
        if (fclose(in)) failed=true;
        if (failed) { result=SV_FILE_IO;goto end; }
    }
    sv_settings_config_defaults(&current);
    SvSettingsConfigResult parsed=sv_settings_config_parse(&current,bytes,size);
    if ((parsed!=SV_SETTINGS_CONFIG_OK && !(widget_save && parsed==SV_SETTINGS_CONFIG_INVALID)) ||
        !current.overwrite_allowed) {
        sv_settings_config_dispose(&current);result=SV_FILE_INVALID;goto end;
    }
    for (size_t i=0;i<count;++i) {
        const ConfigSaveField *f=&fields[i];
        if (!(changed&f->bit)) continue;
        if (equal(&current,edited,f)) already|=f->bit;
        else if (!equal(&current,opening,f)) clash|=f->bit;
        else accepted|=f->bit;
    }
    sv_settings_config_dispose(&current);
    if (conflicts) *conflicts=clash;
    /* A conflicting group is left on disk as observed. */
    if (clash) { result=SV_FILE_CONFLICT;goto end; }
    if (!accepted) { if (saved) *saved=already; result=SV_FILE_OK;goto end; }
    bool needs_newline=false;
    for (size_t pos=0;pos<size;) {
        size_t start=pos;
        while (pos<size && bytes[pos]!='\n') pos++;
        size_t length=pos-start;
        if (pos<size) pos++;
        if (widget_save && password_line(bytes+start,length)) continue;
        bool replace=false;
        for (size_t i=0;i<count;++i)
            if ((accepted&fields[i].bit) && line_key(bytes+start,length,fields[i].key)) replace=true;
        if (replace) continue;
        if (sv_file_publish_write(&op,bytes+start,pos-start)!=SV_FILE_OK) { result=SV_FILE_IO;goto end; }
        needs_newline=bytes[pos-1]!='\n';
    }
    if (!widget_save) needs_newline=size && bytes[size-1]!='\n';
    if (needs_newline && sv_file_publish_write(&op,"\n",1)!=SV_FILE_OK) { result=SV_FILE_IO;goto end; }
    char separator=widget_save?'\t':' ';
    for (size_t i=0;i<count;++i) {
        const ConfigSaveField *f=&fields[i];
        if (!(accepted&f->bit)) continue;
        char line[SV_SETTINGS_TEXT_MAX+80];
        const char *value=(const char *)edited+f->offset;
        int n=f->type==SAVE_STRING?snprintf(line,sizeof(line),"%s%c%s\n",f->key,separator,value):
            snprintf(line,sizeof(line),"%s%c%d\n",f->key,separator,numeric_value(edited,f));
        if (n<0 || (size_t)n>=sizeof(line) || sv_file_publish_write(&op,line,(size_t)n)!=SV_FILE_OK) {
            result=SV_FILE_IO;goto end;
        }
    }
    result=sv_file_publish_commit(&op,true);
    if (result==SV_FILE_OK && saved) *saved=accepted|already;
end:
    sv_file_publish_cancel(&op);
    free(bytes);
    return result;
}

SvFileResult sv_settings_config_save_resources(const SvFilePath *target,
    const SvSettingsConfig *opening,const SvSettingsConfig *edited,unsigned mask,
    unsigned *saved,unsigned *conflicts)
{
    return save_fields(target,opening,edited,mask,saved,conflicts,resources,
        sizeof(resources)/sizeof(resources[0]),false);
}

bool sv_settings_config_read_widget_visibility(const SvFilePath *target,unsigned *visibility)
{
    if (!target || target->owner!=SV_FILE_PROFILE || !visibility) return false;
    SvSettingsConfig config;
    sv_settings_config_defaults(&config);
    SvSettingsConfigResult result=sv_settings_config_load(&config,target->path);
    bool usable=config.overwrite_allowed && (result==SV_SETTINGS_CONFIG_OK ||
        result==SV_SETTINGS_CONFIG_MISSING || result==SV_SETTINGS_CONFIG_INVALID);
    if (usable) *visibility=config.widget_visibility;
    sv_settings_config_dispose(&config);
    return usable;
}

SvFileResult sv_settings_config_save_widget_visibility(const SvFilePath *target,
    unsigned opening,unsigned edited,unsigned changed)
{
    const SvSettingsConfig before={.overwrite_allowed=1,.widget_visibility=opening};
    const SvSettingsConfig after={.overwrite_allowed=1,.widget_visibility=edited};
    ConfigSaveField fields[SV_WIDGET_COUNT];
    for (size_t i=0;i<SV_WIDGET_COUNT;++i)
        fields[i]=(ConfigSaveField){.key=sv_widget_fields[i].key,.bit=1u<<i,.type=SAVE_WIDGET};
    return save_fields(target,&before,&after,changed,NULL,NULL,fields,SV_WIDGET_COUNT,true);
}

SvFileResult sv_settings_config_remember_account(const char *root,const char *account)
{
    SvFilePath path;
    if(!account || !*account || strlen(account)>=80 ||
       !sv_file_path(&path,root,"sv/tomenet.cfg",SV_FILE_PROFILE))return SV_FILE_INVALID;
    SvSettingsConfig opening;
    sv_settings_config_defaults(&opening);
    SvSettingsConfigResult loaded=sv_settings_config_load(&opening,path.path);
    if((loaded!=SV_SETTINGS_CONFIG_OK && loaded!=SV_SETTINGS_CONFIG_MISSING) ||
       !opening.overwrite_allowed){sv_settings_config_dispose(&opening);return SV_FILE_INVALID;}
    SvSettingsConfig edited=opening;
    strcpy(edited.nick,account);
    SvFileResult result=sv_settings_config_save_resources(&path,&opening,&edited,
        ACCOUNT_FIELD,NULL,NULL);
    sv_settings_config_dispose(&opening);
    return result;
}
