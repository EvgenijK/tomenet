#include "settings/form-macros.h"
#include <stdio.h>
#include <string.h>

static bool component(const char *text)
{
    return text && *text && strcmp(text,".") && strcmp(text,"..") &&
        !strchr(text,'/') && !strchr(text,'\\');
}
SvPreferences *sv_preferences_form_macros(const SvPreferences *effective,
    const char *character,const char *body,const SvPreferenceContext *context,
    SvPreferenceResult *result)
{
    if(result)*result=(SvPreferenceResult){SV_PREF_FATAL,0,0};
    SvPreferences *candidate=sv_preferences_clone(effective,true);
    if(!candidate)return NULL;
    if(!component(character)||!component(body)) {
        if(result)*result=(SvPreferenceResult){SV_PREF_PARTIAL,0,0};
        return candidate;
    }
    char name[SV_FILE_PATH];
    int length=!strcmp(body,"Player")?
        snprintf(name,sizeof(name),"%s.prf",character):
        snprintf(name,sizeof(name),"%s^%s.prf",character,body);
    if(length<0||(size_t)length>=sizeof(name)) {
        if(result)*result=(SvPreferenceResult){SV_PREF_PARTIAL,0,0};
        return candidate;
    }
    SvPreferenceContext ctx=context?*context:sv_preferences_default_context();
    /* This is ordinary preference loading, not data-only import or macro-only
     * filtering: ? is guarded, while !, #, options and mappings remain real. */
    ctx.bodymonster=true;ctx.macro_only=false;ctx.in_game=true;
    SvPreferenceResult loaded=sv_preferences_load(candidate,SV_OPTION_SHARED,
        name,SV_PREF_OPTIONAL,&ctx);
    if(loaded.status==SV_PREF_FATAL){sv_preferences_destroy(candidate);candidate=NULL;}
    if(result)*result=loaded;
    return candidate;
}
