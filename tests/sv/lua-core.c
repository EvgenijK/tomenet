#define _POSIX_C_SOURCE 200809L
#include "lua/runtime.h"
#include "lua/gameplay.h"
#include "lua/reload.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    unsigned diagnostics, warnings, events, warning_event, guide_error_event;
    SvLuaResult last;
} Evidence;
static const char *user_root, *library;
static void diagnostic(void *context, const SvLuaResult *result)
{
    Evidence *evidence = context;
    ++evidence->events;
    assert(result->diagnostic[0]);
    if (strstr(result->diagnostic,"restarting the game is recommended")) {
        ++evidence->warnings; evidence->warning_event=evidence->events;
    }
    if (strstr(result->diagnostic,"Cannot rebuild Lua Guide metadata"))
        evidence->guide_error_event=evidence->events;
    if (result->status != SV_LUA_OK) {
        ++evidence->diagnostics; evidence->last = *result;
    }
}
static void path(char *out, const char *root, const char *name)
{
    int count = snprintf(out,4096,"%s/scpt/%s",root,name);
    assert(count > 0 && count < 4096);
}
static void write_script(const char *name, const char *text)
{
    char destination[4096]; path(destination,user_root,name);
    FILE *stream = fopen(destination,"wb"); assert(stream);
    assert(fputs(text,stream) >= 0 && !fclose(stream));
}
static void remove_script(const char *name)
{
    char destination[4096]; path(destination,user_root,name);
    assert(!unlink(destination));
}
static void append_bundled(const char *name, const char *extra)
{
    char source[4096], destination[4096], bytes[4096];
    path(source,library,name); path(destination,user_root,name);
    FILE *input=fopen(source,"rb"), *output=fopen(destination,"wb");
    assert(input && output);
    size_t size;
    while ((size=fread(bytes,1,sizeof(bytes),input)))
        assert(fwrite(bytes,1,size,output)==size);
    assert(!ferror(input) && !fclose(input));
    assert(fputs("\n",output)>=0 && fputs(extra,output)>=0 && !fclose(output));
}
static long number(SvLuaRuntime *runtime, const char *name)
{
    long value=-999; assert(sv_lua_number(runtime,name,&value)==SV_LUA_OK);
    return value;
}
static void expect_ready(SvLuaRuntime *runtime, SvLuaResult result)
{
    if (result.status!=SV_LUA_OK)
        fprintf(stderr,"Lua startup failure: %s: %s\n",result.path,result.diagnostic);
    assert(result.status==SV_LUA_OK && sv_lua_ready(runtime));
    assert(sv_lua_school_count(runtime)>0 && sv_lua_spell_count(runtime)>0);
    assert(sv_lua_school(runtime,0)->name[0] && sv_lua_spell(runtime,0)->name[0]);
}
static void runtime_cases(SvLuaRuntime *runtime, Evidence *evidence)
{
    SvLuaFeatures features={.rpg=true,.temporary=4};
    assert(sv_lua_init(runtime).status==SV_LUA_OK);
    SvLuaResult result=sv_lua_open(runtime,features);
    expect_ready(runtime,result);
    assert(result.scripts_loaded>20);
    assert(number(runtime,"RPG_SERVER")==1 && number(runtime,"TEMP2")==4);
    size_t count;
    assert(sv_lua_guide_count(runtime,SV_LUA_GUIDE_SKILLS,&count)==SV_LUA_OK && count==40);
    size_t schools=sv_lua_school_count(runtime), spells=sv_lua_spell_count(runtime);
    printf("bundled closure: scripts=%u schools=%zu spells=%zu guide_skills=%zu\n",
        result.scripts_loaded,schools,spells,count);
    write_script("native-return.lua","return 6*8, 'native-file-result'\n");
    char fixture[4096], extra[8192]; path(fixture,user_root,"native-return.lua");
    int length=snprintf(extra,sizeof(extra),
        "guide_races=1+1\nguide_race={'Overlay '..(6*7),'Second'}\n"
        "native_dostring,native_string=dostring(\"return 6*7, 'native-string-result'\")\n"
        "native_dofile,native_file_string=dofile('%s')\n",fixture);
    assert(length>0 && (size_t)length<sizeof(extra));
    append_bundled("guide.lua",extra);
    expect_ready(runtime,sv_lua_reload(runtime,features));
    char text[128];
    assert(sv_lua_guide_count(runtime,SV_LUA_GUIDE_RACES,&count)==SV_LUA_OK && count==2);
    assert(sv_lua_guide_entry(runtime,SV_LUA_GUIDE_RACES,0,text,sizeof(text))==SV_LUA_OK);
    assert(!strcmp(text,"Overlay 42"));
    assert(number(runtime,"native_dostring")==42 && number(runtime,"native_dofile")==48);
    assert(sv_lua_string(runtime,"native_string",0,text,sizeof(text))==SV_LUA_OK);
    assert(!strcmp(text,"native-string-result"));
    assert(sv_lua_string(runtime,"native_file_string",0,text,sizeof(text))==SV_LUA_OK);
    assert(!strcmp(text,"native-file-result"));
    assert(sv_lua_school_count(runtime)==schools && sv_lua_spell_count(runtime)==spells);
    unsigned before=evidence->diagnostics;
    append_bundled("c-init.lua","pern_dofile(Ind, 'nested-fixture.lua')\n");
    result=sv_lua_reload(runtime,features);
    assert(result.status!=SV_LUA_OK && !sv_lua_ready(runtime));
    assert(evidence->diagnostics>before && strstr(evidence->last.path,"nested-fixture.lua"));
    before=evidence->diagnostics;
    write_script("nested-fixture.lua","not valid Lua !!!\n");
    result=sv_lua_reload(runtime,features);
    assert(result.status!=SV_LUA_OK && !sv_lua_ready(runtime));
    assert(evidence->diagnostics>before && strstr(evidence->last.path,"nested-fixture.lua"));
    remove_script("nested-fixture.lua"); remove_script("c-init.lua");
    expect_ready(runtime,sv_lua_reload(runtime,(SvLuaFeatures){0}));
    assert(number(runtime,"RPG_SERVER")==0 && number(runtime,"TEMP2")==0);
    sv_lua_clear(runtime);
    assert(!sv_lua_ready(runtime) && !sv_lua_school_count(runtime) && !sv_lua_spell_count(runtime));
    remove_script("guide.lua"); remove_script("native-return.lua");
    puts("runtime: real overlay expressions/native chunks, nested failures, reload and cleanup PASS");
}


static void completion_cases(Evidence *evidence)
{
    SvLuaReload *owner=sv_lua_reload_create(user_root,library,diagnostic,evidence);
    assert(owner && sv_lua_reload_init(owner).status==SV_LUA_OK);
    assert(sv_lua_reload_begin(owner,10,(SvLuaFeatures){.fun=true}).status==SV_LUA_OK);
    /* Rejected INIT has no effect on the process-lifetime sticky flags. */
    assert(sv_lua_reload_file_init(owner,10,"scpt/audio.lua",false));
    assert(sv_lua_reload_file_init(owner,10,"scpt/guide.lua",false));
    assert(sv_lua_reload_end(owner,10,0,true));
    SvLuaCompletion result;
    assert(sv_lua_reload_take(owner,&result));
    assert(result.reload_attempted && result.runtime.status==SV_LUA_OK);
    assert(!result.audio_warning && !result.guide_rebuilt);
    assert(!sv_lua_reload_take(owner,&result));
    /* Successful INIT followed by disconnect BEFORE END must retain flags. */
    assert(sv_lua_reload_file_init(owner,10,"scpt/audio.lua",true));
    assert(sv_lua_reload_file_init(owner,10,"scpt/guide.lua",true));
    sv_lua_reload_close(owner,10);
    assert(!sv_lua_reload_completion(owner));
    assert(!sv_lua_ready(sv_lua_reload_runtime(owner)));
    unsigned before=evidence->events;
    assert(!sv_lua_reload_file_init(owner,10,"guide.lua",true));
    assert(!sv_lua_reload_end(owner,10,0,true) && evidence->events==before);
    assert(sv_lua_reload_begin(owner,11,(SvLuaFeatures){0}).status==SV_LUA_OK);
    append_bundled("guide.lua","guide_races=1+1\nguide_race={'Transferred '..(3*7),'Second'}\n");
    before=evidence->events;
    assert(sv_lua_reload_end(owner,11,1,true));
    assert(sv_lua_reload_take(owner,&result) && !result.reload_attempted);
    assert(evidence->events==before && !sv_lua_reload_take(owner,&result));
    /* The failed close and successful reload are independent production results. */
    assert(sv_lua_reload_end(owner,11,0,false));
    assert(sv_lua_reload_take(owner,&result));
    assert(!result.transfer_success && result.reload_attempted && result.runtime.status==SV_LUA_OK);
    assert(result.audio_warning && result.guide_rebuilt && result.guide_status==SV_LUA_OK);
    assert(sv_lua_reload_guide_valid(owner));
    assert(sv_lua_reload_guide_count(owner,SV_LUA_GUIDE_RACES)==2);
    assert(!strcmp(sv_lua_reload_guide_entry(owner,SV_LUA_GUIDE_RACES,0),"Transferred 21"));
    unsigned warnings=evidence->warnings;
    before=evidence->events;
    assert(sv_lua_reload_completion(owner)->audio_warning);
    assert(sv_lua_reload_completion(owner)->guide_rebuilt);
    assert(!sv_lua_reload_take(owner,&result));
    assert(!sv_lua_reload_end(owner,10,0,true));
    assert(evidence->events==before && evidence->warnings==warnings);
    /* A genuine second END occurrence retains baseline behavior, unlike reads. */
    assert(sv_lua_reload_end(owner,11,0,true));
    assert(sv_lua_reload_take(owner,&result) && result.reload_attempted);
    assert(evidence->warnings==warnings+1);
    /* Malformed metadata is evaluated after the warning, with no false rebuild. */
    append_bundled("guide.lua","guide_races='invalid count'\n");
    evidence->warning_event=evidence->guide_error_event=0;
    assert(sv_lua_reload_end(owner,11,0,true));
    assert(sv_lua_reload_take(owner,&result));
    assert(result.runtime.status==SV_LUA_OK && result.audio_warning && !result.guide_rebuilt);
    assert(result.guide_status!=SV_LUA_OK && !sv_lua_reload_guide_valid(owner));
    assert(evidence->warning_event && evidence->guide_error_event>evidence->warning_event);
    assert(!sv_lua_reload_guide_entry(owner,SV_LUA_GUIDE_RACES,0));
    remove_script("guide.lua");
    sv_lua_reload_close(owner,11);
    assert(!sv_lua_ready(sv_lua_reload_runtime(owner)));
    assert(!sv_lua_reload_take(owner,&result));
    sv_lua_reload_destroy(owner);
    puts("completion: last END/replay/stale, INIT-disconnect sticky flags, failed close and warning order PASS");
}

static void enable_shipped_item_callback(void)
{
    char source[4096],destination[4096];
    path(source,library,"s_convey.lua");path(destination,user_root,"s_convey.lua");
    FILE *input=fopen(source,"rb"),*output=fopen(destination,"wb");assert(input && output);
    char line[2048];bool changed=false;
    while(fgets(line,sizeof(line),input)) {
        if(strstr(line,"if (def_hack(\"TEMP1\", nil) == 0) then")) {
            assert(fputs("if 1 then -- exercise actual alternate shipped callback form\n",output)>=0);changed=true;
        } else assert(fputs(line,output)>=0);
    }
    assert(changed && !ferror(input) && !fclose(input) && !fclose(output));
}
static bool gameplay_item(void *context,int slot,SvLuaGameItem *out)
{
    SvLuaGameItem *items=context;
    if(slot<0 || slot>=38 || items[slot].number<=0)return false;
    *out=items[slot];return true;
}
static void gameplay_cases(SvLuaRuntime *runtime)
{
    expect_ready(runtime,sv_lua_open(runtime,(SvLuaFeatures){0}));
    SvLuaGameItem items[38]={{0}};
    items[0]=(SvLuaGameItem){.tval=111,.sval=100,.number=1,.xtra={1}};
    items[1]=(SvLuaGameItem){.tval=80,.weight=1,.number=1};
    items[2]=(SvLuaGameItem){.tval=80,.weight=30000,.number=99};
    items[24]=items[0];
    SvLuaGameSnapshot snapshot={.generation=1,.revision=1,.player_available=true,
        .stats_available=true,.mana_available=true,.hp_available=true,
        .hp=50,.maximum_hp=100,.mana=500,.read_item=gameplay_item,.item_context=items};
    for(int i=0;i<128;++i){snapshot.skills[i]=50000;snapshot.skill_available[i]=true;}
    for(int i=0;i<6;++i){snapshot.stat_index[i]=37;snapshot.stat_use[i]=238;}
    assert(sv_lua_game_set(runtime,&snapshot)==SV_LUA_OK);
    int ids[16];size_t count;
    assert(sv_lua_game_book(runtime,0,100,0,ids,16,&count)==SV_LUA_OK && count==1 && ids[0]==0);
    SvLuaGameSpell spell,wield,limited;
    assert(sv_lua_game_spell(runtime,0,0,0,&spell)==SV_LUA_OK);
    assert(spell.name[0] && spell.description[0] && spell.usable && spell.eligibility_available);
    assert(spell.numbers_available && spell.info_available && spell.needs_direction);
    /* Every shipped school record must support actual eligibility/cost/fail;
     * optional info can remain unavailable only when its input is absent. */
    size_t missing_info=0;
    for(size_t id=0;id<sv_lua_spell_count(runtime);++id) {
        SvLuaGameSpell row;
        SvLuaStatus status=sv_lua_game_spell(runtime,(int)id,0,0,&row);
        if(status!=SV_LUA_OK)fprintf(stderr,"spell %zu: %s\n",id,sv_lua_game_diagnostic(runtime));
        assert(status==SV_LUA_OK && row.eligibility_available && row.numbers_available);
        if(!row.info_available)++missing_info;
    }
    printf("gameplay records: spells=%zu unavailable-info=%zu\n",sv_lua_spell_count(runtime),missing_info);
    assert(sv_lua_game_spell(runtime,0,24,0,&wield)==SV_LUA_OK);
    assert(wield.level==spell.level+1 && wield.cost<=spell.cost && wield.fail<=spell.fail);
    assert(sv_lua_game_spell(runtime,0,0,5,&limited)==SV_LUA_OK && limited.eligibility_available);
    int identify=(int)number(runtime,"STARIDENTIFY"),telekinesis=(int)number(runtime,"TELEKINESIS");
    SvLuaGamePrompt prompt;
    assert(sv_lua_game_extra(runtime,identify,false,false,&prompt)==SV_LUA_OK);
    assert(prompt.needed && !prompt.default_yes && strstr(prompt.prompt,"yourself"));
    assert(sv_lua_ready(runtime));
    assert(sv_lua_game_extra(runtime,identify,true,false,&prompt)==SV_LUA_OK && prompt.value==0);
    assert(sv_lua_game_extra(runtime,identify,true,true,&prompt)==SV_LUA_OK && prompt.value==1);
    /* def_hack returns nil for TEMP1=0, so current shipped numeric ==0
     * gate selects server-item mode. A supported overlay selects the real
     * alternate callback body without reimplementing its predicate in tests. */
    assert(sv_lua_game_item(runtime,telekinesis,&prompt)==SV_LUA_OK && !prompt.needed);
    enable_shipped_item_callback();
    expect_ready(runtime,sv_lua_reload(runtime,(SvLuaFeatures){0}));
    assert(sv_lua_game_set(runtime,&snapshot)==SV_LUA_OK);
    assert(sv_lua_game_item(runtime,telekinesis,&prompt)==SV_LUA_OK && prompt.needed && prompt.inventory);
    bool allowed;
    assert(sv_lua_game_item_ok(runtime,telekinesis,1,&allowed)==SV_LUA_OK && allowed);
    assert(sv_lua_game_item_ok(runtime,telekinesis,2,&allowed)==SV_LUA_OK && !allowed);
    SvLuaGameRune rune;uint32_t u=0,previous[4];
    for(int i=0;i<4;++i){
        assert(sv_lua_game_rune(runtime,u,&rune)==SV_LUA_OK && !rune.done && rune.count>0 && rune.rows[0].name[0]);
        assert(rune.code==u && rune.runes[0][0].skill_available && rune.runes[0][0].skill==50000);
        assert(rune.runes[0][0].bit==1 && rune.runes[1][0].bit==256);
        assert(rune.runes[0][5].name[0] && rune.runes[1][5].name[0]);
        if(i==0)assert(rune.selected_runes[0]==-1 && rune.selected_mode==-1);
        if(i==1)assert(rune.selected_runes[0]==0 && rune.selected_rune_names[0][0] &&
            !strcmp(rune.runes[1][1].element,"confusion"));
        if(i==2)assert(rune.selected_runes[1]==0 && rune.rows[0].modifiers_available &&
            rune.rows[0].cost_percent==60 && rune.rows[0].fail_adjustment==-20 &&
            rune.rows[0].damage_percent==60 && rune.rows[0].radius_adjustment==-1 &&
            rune.rows[0].duration_percent==80 && rune.rows[0].energy_percent==100);
        if(i==3)assert(rune.selected_mode==0 && rune.selected_mode_name[0] &&
            rune.rows[0].numbers_available && rune.rows[0].required_level==5 &&
            rune.rows[0].dice>0 && rune.rows[0].sides>0 && rune.rows[0].radius>=1 &&
            rune.rows[0].duration>=3 && rune.rows[0].info[0]);
        previous[i]=u;u|=rune.rows[0].bit;
    }
    assert(sv_lua_game_rune(runtime,u,&rune)==SV_LUA_OK && rune.done && rune.needs_direction);
    assert(rune.selected_type==0 && !strcmp(rune.selected_type_name,"bolt") && rune.element[0]);
    assert(previous[3]!=u && (u>>16)!=0 && (u&65535)!=0);
    SvLuaGameSpell mimic;
    assert(sv_lua_game_mimic(runtime,0,&mimic)==SV_LUA_OK && mimic.name[0] && mimic.numbers_available);
    SvLuaGameChat chat;
    assert(sv_lua_game_chat(runtime,0,0,&chat)==SV_LUA_OK && chat.count>=2 && chat.lines[0][0]);
    int found,book;
    assert(sv_lua_game_find(runtime,spell.name,0,&found,&book)==SV_LUA_OK && found==0 && book>=0);
    snapshot.skill_available[number(runtime,"SKILL_MANA")]=false;
    assert(sv_lua_game_set(runtime,&snapshot)==SV_LUA_OK);
    assert(sv_lua_game_spell(runtime,0,0,0,&spell)==SV_LUA_INVALID && sv_lua_ready(runtime));
    remove_script("s_convey.lua");
    sv_lua_clear(runtime);
    assert(sv_lua_game_book(runtime,0,100,0,ids,16,&count)==SV_LUA_NOT_READY);
    puts("gameplay: real book/rules/wield/limit/callbacks/runes/mimic/chat/lifetime PASS");
}

int main(int argc,char **argv)
{
    assert(argc==3); user_root=argv[1]; library=argv[2];
    Evidence evidence={0};
    SvLuaRuntime *runtime=sv_lua_create(user_root,library,diagnostic,&evidence);
    assert(runtime);
    runtime_cases(runtime,&evidence);
    gameplay_cases(runtime);
    sv_lua_destroy(runtime);
    completion_cases(&evidence);
    puts("PASS: production Lua startup/reload core");
    return 0;
}
