#include "input/skills.h"
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

enum { HIDDEN = 1, DUMMY = 4 };
const char *sv_skills_local_ability_name(int id)
{
    switch(id){
    case SV_ABILITY_OPEN_MIND:return "Open / close mind";
    case SV_ABILITY_CLOAK:return "Toggle cloak";
    default:return NULL;
    }
}
static bool entry(const SvSkill *s) { return s && s->metadata_available; }
typedef struct {
    const SvSkill *skill[SV_SKILL_COUNT];
    int first[SV_SKILL_COUNT+1], next[SV_SKILL_COUNT];
    unsigned char active[SV_SKILL_COUNT];
    bool visited[SV_SKILL_COUNT];
} SkillTree;

/* One bounded adjacency per projection replaces the order x ID scan at every
 * recursive parent. Equal orders retain the baseline's ascending ID tie. */
static SkillTree tree(const SvSkills *skills)
{
    SkillTree tree={0};
    for(int i=0;i<=SV_SKILL_COUNT;++i)tree.first[i]=-1;
    for(int id=1;id<SV_SKILL_COUNT;++id){
        tree.next[id]=-1;
        const SvSkill *s=sv_skills_get(skills,id);if(!entry(s))continue;
        tree.skill[id]=s;
        if(s->father< -1||s->father>=SV_SKILL_COUNT)continue;
        int *link=&tree.first[s->father+1];
        while(*link>=0){
            const SvSkill *previous=tree.skill[*link];
            if(previous->order>s->order||(previous->order==s->order&&*link>id))break;
            link=&tree.next[*link];
        }
        tree.next[id]=*link;*link=id;
    }
    return tree;
}
static bool active(SkillTree *tree,int id,unsigned depth)
{
    if(depth>=SV_SKILL_COUNT)return false;
    if(tree->active[id])return tree->active[id]==3;
    tree->active[id]=1;
    const SvSkill *s=tree->skill[id];
    bool usable=s->value||s->mod;
    /* Hidden and out-of-order descendants still keep an ancestor usable, as
     * in the baseline. Visibility filtering belongs only to rows(). */
    for(int child=tree->first[id+1];!usable&&child>=0;child=tree->next[child])
        usable=active(tree,child,depth+1);
    tree->active[id]=usable?3:2;
    return usable;
}
static void rows(SvSkillsInput *input,SkillTree *tree,int parent,int depth)
{
    if(depth>=SV_SKILL_COUNT)return;
    for(int id=tree->first[parent+1];id>=0;id=tree->next[id]){
        const SvSkill *s=tree->skill[id];
        if(s->order<1||s->order>=SV_SKILL_COUNT||tree->visited[id]||(s->flags&HIDDEN))continue;
        if(input->hide_unusable&&!active(tree,id,0))continue;
        tree->visited[id]=true;
        if(input->view.row_count==SV_SKILL_COUNT)return;
        input->view.rows[input->view.row_count++]=(SvSkillRow){id,depth};
        if(input->development[id])rows(input,tree,id,depth+1);
    }
}
static int selected_row(const SvSkillsInput *input)
{
    for(int i=0;i<input->view.row_count;++i)if(input->view.rows[i].id==input->view.selected)return i;
    return -1;
}
static void scroll(SvSkillsInput *input)
{
    int at=selected_row(input), visible=input->view.visible_rows;
    if(visible<1)visible=1;
    if(at<0){input->view.top=0;return;}
    if(input->view.top>at)input->view.top=at;
    if(at>=input->view.top+visible)input->view.top=at-visible+1;
    if(input->view.top<0)input->view.top=0;
}
static void choice(SvSkillsInput *input,const SvSkill *skill,int id)
{
    uint64_t sequence=input->view.choice.sequence+1;
    input->view.choice=(SvSkillChoice){skill?SV_SKILL_CHOICE_SELECTED:SV_SKILL_CHOICE_CANCELLED,
        input->view.generation,sequence,skill?id:-1,skill?skill->mkey:0};
    if(!skill){input->chosen=false;input->chosen_id=input->view.chosen_id=-1;}
}
static void reconcile_choice(SvSkillsInput *input,const SvSkills *skills)
{
    SvSkillChoice *result=&input->view.choice;
    if(result->kind!=SV_SKILL_CHOICE_SELECTED)return;
    const SvSkill *skill=sv_skills_get(skills,result->id);
    if(result->generation==input->view.generation&&entry(skill)&&skill->state_available&&
       skill->value>=SV_SKILL_STEP&&skill->mkey==result->mkey)return;
    /* Expiration is neither a fresh choice nor user cancellation. In particular,
     * never replace an @ duplicate with the first entry sharing its mkey. */
    *result=(SvSkillChoice){.kind=SV_SKILL_CHOICE_NONE,.generation=input->view.generation,
        .sequence=result->sequence,.id=-1};
    input->chosen=false;input->chosen_id=input->view.chosen_id=-1;
    ++input->view.revision;
}
static void editor_view(SvSkillsInput *input)
{
    size_t length=input->editor.length;
    if(length>=sizeof(input->view.text))length=sizeof(input->view.text)-1;
    memcpy(input->view.text,input->editor.bytes,length);input->view.text[length]=0;
    input->view.cursor=input->editor.cursor;
    input->view.anchor=input->editor.anchor;
}
void sv_skills_input_reset(SvSkillsInput *input)
{ *input=(SvSkillsInput){.view={.selected=-1,.visible_rows=20,.chosen_id=-1},.chosen_id=-1}; }
void sv_skills_input_sync(SvSkillsInput *input,const SvSkills *skills,bool hide_unusable)
{
    bool effective_hide=input->visibility_override?!input->view.show_unavailable:hide_unusable;
    bool filter_changed=input->hide_unusable!=effective_hide;
    uint64_t revision=sv_skills_revision(skills);
    bool model_changed=!input->projection_valid||input->projection_revision!=revision;
    input->hide_unusable=effective_hide;
    input->view.show_unavailable=!input->hide_unusable;
    if(model_changed)for(int i=1;i<SV_SKILL_COUNT;++i) {
        const SvSkill *s=sv_skills_get(skills,i);
        if(s && s->revision!=input->seen[i]) {
            input->seen[i]=s->revision;
            if(!input->dirty[i])input->development[i]=s->dev;
        }
    }
    if(model_changed||filter_changed||input->projection_dirty){
        SkillTree hierarchy=tree(skills);
        input->view.row_count=0;
        rows(input,&hierarchy,-1,0);
        input->projection_dirty=false;
    }
    if(model_changed){
        input->view.ability_count=0;
        for(int id=1;id<SV_SKILL_COUNT;++id) {
            const SvSkill *s=sv_skills_get(skills,id);
            if(!entry(s)||!s->state_available||!s->mkey||s->value<=999)continue;
            bool duplicate=false;
            for(int i=0;i<input->view.ability_count;++i) {
                const SvSkill *prior=sv_skills_get(skills,input->view.ability_ids[i]);
                if(prior->mkey==s->mkey){duplicate=true;break;}
            }
            if(!duplicate)input->view.ability_ids[input->view.ability_count++]=id;
        }
        input->view.ability_ids[input->view.ability_count++]=SV_ABILITY_OPEN_MIND;
        input->view.ability_ids[input->view.ability_count++]=SV_ABILITY_CLOAK;
    }
    input->projection_revision=revision;input->projection_valid=true;
    reconcile_choice(input,skills);
    if(input->view.surface==SV_SKILLS_TREE && selected_row(input)<0)
        input->view.selected=input->view.row_count?input->view.rows[0].id:-1;
    if(input->view.page>=input->view.ability_count && input->view.page)
        input->view.page=input->view.ability_count?((input->view.ability_count-1)/20)*20:0;
    if(input->view.surface==SV_SKILLS_ABILITIES) {
        bool found=false;
        for(int i=0;i<input->view.ability_count;++i)if(input->view.ability_ids[i]==input->view.selected)found=true;
        if(!found&&input->view.selected!=input->view.chosen_id)input->view.selected=input->view.ability_count?input->view.ability_ids[input->view.page]:-1;
    }
    if(!input->manual_scroll)scroll(input);
    else {
        int limit=input->view.row_count-input->view.visible_rows;
        if(limit<0)limit=0;
        if(input->view.top>limit)input->view.top=limit;
    }
}
void sv_skills_input_open(SvSkillsInput *input,const SvSkills *skills,uint64_t generation,
                          bool abilities,bool show_lists,bool hide_unusable)
{
    input->view.surface=abilities?SV_SKILLS_ABILITIES:SV_SKILLS_TREE;
    input->view.generation=generation;
    input->view.prompt=SV_SKILLS_PROMPT_NONE;
    input->view.list_visible=show_lists;
    input->visibility_override=false;
    input->projection_valid=false;
    input->manual_scroll=false;input->view.page=0;input->view.hint[0]=0;input->chosen=false;input->view.chosen_id=-1;input->view.choice.kind=SV_SKILL_CHOICE_NONE;
    sv_skills_input_sync(input,skills,hide_unusable);
    if(abilities&&!input->view.ability_count) {
        snprintf(input->view.hint,sizeof(input->view.hint),"You don't have any activable skills.");
        input->view.surface=SV_SKILLS_CLOSED;choice(input,NULL,-1);
    }
    ++input->view.revision;
}
void sv_skills_input_prompt(SvSkillsInput *input,SvSkillsPrompt prompt,bool macro)
{
    if(input->view.surface==SV_SKILLS_CLOSED)return;
    input->view.prompt=prompt;input->macro_prompt=macro;
    sv_text_begin(&input->editor,prompt==SV_SKILLS_PROMPT_LINE?"1":
        prompt==SV_SKILLS_PROMPT_ABILITY?"Cast a spell":"",
        prompt==SV_SKILLS_PROMPT_LINE?10:prompt==SV_SKILLS_PROMPT_ABILITY?79:80,false);
    editor_view(input);++input->view.revision;
}
static SvResult queue(SvSkillsInput *input,int id,bool dev,bool raise)
{
    if(input->command_count==SV_SKILL_COUNT)return SV_BACKPRESSURE;
    input->commands[input->command_count++]=(SvSkillCommand){id,dev,raise};
    return SV_OK;
}
static void fold(SvSkillsInput *input,int id,bool dev)
{input->development[id]=dev;input->dirty[id]=true;input->projection_dirty=true;}
static bool contains(const char *text,const char *pattern)
{
    for(;*text;++text) {
        const char *a=text,*b=pattern;
        while(*a&&*b&&tolower((unsigned char)*a)==tolower((unsigned char)*b)){++a;++b;}
        if(!*b)return true;
    }
    return !*pattern;
}
static bool same_name(const char *a,const char *b)
{
    while(*a&&*b&&tolower((unsigned char)*a)==tolower((unsigned char)*b)){++a;++b;}
    return !*a&&!*b;
}
static void invalid(SvSkillsInput *input,bool macro)
{
    snprintf(input->view.hint,sizeof(input->view.hint),"No matching ability.");
    if(macro&&input->safe_macros) {
        input->flush_macro=true;input->view.surface=SV_SKILLS_CLOSED;choice(input,NULL,-1);
        input->view.prompt=SV_SKILLS_PROMPT_NONE;
    }
}
SvResult sv_skills_input_pick(SvSkillsInput *input,const SvSkills *skills,int id,bool choose)
{
    if(input->view.surface==SV_SKILLS_CLOSED)return SV_STALE;
    bool found=false;
    if(input->view.surface==SV_SKILLS_TREE) {
        for(int i=0;i<input->view.row_count;++i)if(input->view.rows[i].id==id)found=true;
    } else for(int i=0;i<input->view.ability_count;++i)if(input->view.ability_ids[i]==id)found=true;
    const SvSkill *s=sv_skills_get(skills,id);
    bool local=input->view.surface==SV_SKILLS_ABILITIES&&sv_skills_local_ability_name(id);
    if(!found||(!local&&!entry(s)))return SV_STALE;
    input->manual_scroll=false;input->view.selected=id;scroll(input);
    if(choose&&input->view.surface==SV_SKILLS_ABILITIES) {
        input->chosen=true;input->chosen_id=input->view.chosen_id=id;
        if(local)input->view.choice=(SvSkillChoice){.kind=SV_SKILL_CHOICE_LOCAL,
            .generation=input->view.generation,.sequence=input->view.choice.sequence+1,.id=id};
        else choice(input,s,id);
        input->view.prompt=SV_SKILLS_PROMPT_NONE;
        if(local)input->view.hint[0]=0;
        else snprintf(input->view.hint,sizeof(input->view.hint),"This ability is not available yet.");
    }
    ++input->view.revision;return SV_OK;
}
static SvResult accept_editor(SvSkillsInput *input,const SvSkills *skills)
{
    SvSkillsPrompt prompt=input->view.prompt;
    input->view.prompt=SV_SKILLS_PROMPT_NONE;
    if(prompt==SV_SKILLS_PROMPT_LINE) {
        int n=atoi(input->editor.bytes)-1;
        if(n<0)n=0;
        if(n>=input->view.row_count)n=input->view.row_count-1;
        if(n>=0){input->view.selected=input->view.rows[n].id;input->view.top=n;scroll(input);}
    } else if(prompt==SV_SKILLS_PROMPT_SEARCH) {
        for(int order=1;order<SV_SKILL_COUNT;++order)for(int id=1;id<SV_SKILL_COUNT;++id) {
            const SvSkill *s=sv_skills_get(skills,id);
            if(!entry(s)||s->order!=order||(s->flags&HIDDEN)||!contains(s->name,input->editor.bytes))continue;
            int parent=id;
            bool visited[SV_SKILL_COUNT]={0};
            while(parent>0&&parent<SV_SKILL_COUNT&&!visited[parent]&&!input->development[parent]) {
                visited[parent]=true;fold(input,parent,true);queue(input,parent,true,false);
                const SvSkill *p=sv_skills_get(skills,parent);
                parent=entry(p)?p->father:-1;
            }
            sv_skills_input_sync(input,skills,input->hide_unusable);
            input->view.selected=id;scroll(input);return SV_OK;
        }
    } else if(prompt==SV_SKILLS_PROMPT_ABILITY) {
        int number=atoi(input->editor.bytes);
        for(int id=1;id<SV_SKILL_COUNT;++id) {
            const SvSkill *s=sv_skills_get(skills,id);
            if(!entry(s)||s->value<SV_SKILL_STEP)continue;
            if((s->action_desc[0]&&!strcmp(s->action_desc,input->editor.bytes)) ||
               (number&&s->mkey==number)) {
                /* @ searches every learned entry, including duplicate mkeys. */
                input->view.selected=id;input->chosen=true;input->chosen_id=input->view.chosen_id=id;choice(input,s,id);
                snprintf(input->view.hint,sizeof(input->view.hint),"This ability is not available yet.");
                return SV_OK;
            }
        }
        for(int id=SV_ABILITY_OPEN_MIND;id<=SV_ABILITY_CLOAK;++id)
            if(same_name(input->editor.bytes,sv_skills_local_ability_name(id))||
               same_name(input->editor.bytes,id==SV_ABILITY_OPEN_MIND?"Open mind":"Cloak"))
                return sv_skills_input_pick(input,skills,id,true);
        invalid(input,input->macro_prompt);
    }
    return SV_OK;
}
SvResult sv_skills_input_text(SvSkillsInput *input,const char *utf8)
{
    if(input->view.prompt==SV_SKILLS_PROMPT_NONE)return SV_STALE;
    SvTextResult r=sv_text_insert_utf8(&input->editor,utf8);
    if(r==SV_TEXT_ENCODING_ERROR||r==SV_TEXT_INVALID)return SV_INVALID;
    editor_view(input);++input->view.revision;return SV_OK;
}
SvResult sv_skills_input_edit(SvSkillsInput *input,const SvSkills *skills,SvEditKey key)
{
    if(input->view.prompt==SV_SKILLS_PROMPT_NONE)return SV_STALE;
    if(input->command_count)return SV_BACKPRESSURE;
    sv_text_key(&input->editor,key);editor_view(input);
    if(input->editor.cancelled) {
        if(input->view.prompt==SV_SKILLS_PROMPT_ABILITY) {
            input->view.surface=SV_SKILLS_CLOSED;choice(input,NULL,-1);
            if(input->macro_prompt&&input->safe_macros)input->flush_macro=true;
        }
        input->view.prompt=SV_SKILLS_PROMPT_NONE;
    } else if(input->editor.accepted)accept_editor(input,skills);
    ++input->view.revision;return SV_OK;
}
void sv_skills_input_page_rows(SvSkillsInput *input,int count)
{input->view.visible_rows=count>0?count:1;if(!input->manual_scroll)scroll(input);}
void sv_skills_input_toggle_unavailable(SvSkillsInput *input,const SvSkills *skills)
{
    int selected=input->view.selected;
    input->visibility_override=true;
    input->view.show_unavailable=!input->view.show_unavailable;
    input->view.hint[0]=0;
    sv_skills_input_sync(input,skills,input->hide_unusable);
    if(input->view.selected!=selected){input->manual_scroll=false;scroll(input);}
    ++input->view.revision;
}
SvResult sv_skills_input_key(SvSkillsInput *input,const SvSkills *skills,unsigned char key,bool macro)
{
    if(input->view.surface==SV_SKILLS_CLOSED)return SV_STALE;
    if(input->command_count)return SV_BACKPRESSURE;
    if(input->view.prompt!=SV_SKILLS_PROMPT_NONE) {
        input->macro_prompt|=macro;
        if(key==27)return sv_skills_input_edit(input,skills,SV_EDIT_CANCEL);
        if(key==13||key==10)return sv_skills_input_edit(input,skills,SV_EDIT_ACCEPT);
        if(key==8||key==127)return sv_skills_input_edit(input,skills,SV_EDIT_BACKSPACE);
        if(key>=32&&key<127)return sv_skills_input_text(input,(char[]){(char)key,0});
        if(key>=160)return sv_skills_input_text(input,(char[]){(char)(key<192?0xc2:0xc3),
            (char)(key<192?key:key-64),0});
        return SV_WAITING;
    }
    if(key==27||(input->view.surface==SV_SKILLS_TREE&&key==17)) {
        input->view.surface=SV_SKILLS_CLOSED;input->chosen=false;choice(input,NULL,-1);
        ++input->view.revision;return SV_OK;
    }
    input->view.hint[0]=0;
    if(input->view.surface==SV_SKILLS_ABILITIES) {
        if(key=='@'){sv_skills_input_prompt(input,SV_SKILLS_PROMPT_ABILITY,macro);return SV_OK;}
        if(key=='2'||key=='8') {
            int count=input->view.ability_count;if(!count)return SV_WAITING;
            int at=-1;
            for(int i=0;i<count;++i)if(input->view.ability_ids[i]==input->view.selected){at=i;break;}
            if(at<0)at=key=='2'?input->view.page-1:input->view.page;
            at+=key=='2'?1:-1;
            if(at<0)at=0;if(at>=count)at=count-1;
            input->view.selected=input->view.ability_ids[at];input->view.page=(at/20)*20;
            ++input->view.revision;return SV_OK;
        }
        if(key==13||key==10)return sv_skills_input_pick(input,skills,input->view.selected,true);
        if(key=='*'||key=='?'||key==' ')input->view.list_visible=!input->view.list_visible;
        else if(key=='+') {if(input->view.page+20<input->view.ability_count){input->view.page+=20;input->view.selected=input->view.ability_ids[input->view.page];}}
        else if(key=='-') {if(input->view.page>=20){input->view.page-=20;input->view.selected=input->view.ability_ids[input->view.page];}}
        else {
            int n=(int)tolower(key)-'a'+input->view.page;
            if(n>=0&&n<input->view.ability_count) return sv_skills_input_pick(input,skills,input->view.ability_ids[n],true);
            invalid(input,macro);
        }
        ++input->view.revision;return SV_OK;
    }
    if(key=='s'||key=='/'||key=='#') {
        sv_skills_input_prompt(input,key=='#'?SV_SKILLS_PROMPT_LINE:SV_SKILLS_PROMPT_SEARCH,macro);return SV_OK;
    }
    input->manual_scroll=false;
    int selected=selected_row(input), count=input->view.row_count;
    if(!count)return SV_WAITING;
    int step=(input->view.visible_rows+3)/4;
    if(key=='2'||key=='j'){++selected;if(selected>=count)selected=count-1;}
    else if(key=='8'||key=='k'){--selected;if(selected<0)selected=0;}
    else if(key=='g'||key=='7')selected=0;
    else if(key=='G'||key=='1')selected=count-1;
    else if(key=='n'||key==' '||key=='3'){selected+=step;if(selected>=count)selected=count-1;}
    else if(key=='p'||key=='b'||key=='9'){selected-=step;if(selected<0)selected=0;}
    else if(key=='6'||key=='l')return queue(input,input->view.selected,false,true);
    else if(key==13||key==10) {
        int id=input->view.selected;fold(input,id,!input->development[id]);
        queue(input,id,input->development[id],false);
        sv_skills_input_sync(input,skills,input->hide_unusable);
    } else if(key=='c'||key=='o') {
        /* Match legacy local folding on the pre-operation visible rows. Server
         * -1 applies all rows idempotently; one packet preserves that result. */
        for(int i=0;i<count;++i)fold(input,input->view.rows[i].id,key=='o');
        queue(input,-1,key=='o',false);
        sv_skills_input_sync(input,skills,input->hide_unusable);
        if(key=='c'){input->view.top=0;selected=0;}
        else selected=selected_row(input);
        if(selected>=input->view.row_count)selected=input->view.row_count-1;
    }
    if(selected>=0&&selected<input->view.row_count)input->view.selected=input->view.rows[selected].id;
    scroll(input);++input->view.revision;return SV_OK;
}
