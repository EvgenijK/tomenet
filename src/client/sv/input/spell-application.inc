/* Application assembly for C-owned spell interactions. Included by app.c so
 * private transport/child ownership does not become a public mutable API. */
static bool spell_read_item(void *context,int slot,SvLuaGameItem *out)
{
    SvApp *app=context;
    const SvItem *item=sv_items_find(sv_app_items(app),slot);
    if(!item)item=sv_spells_input_book(&app->spells_input,slot);
    if(!item || !out)return false;
    *out=(SvLuaGameItem){.tval=item->tval,.sval=item->sval,.pval=item->pval,
        .weight=item->weight,.number=item->count};
    for(int i=0;i<9;++i)out->xtra[i]=item->xtra[i];
    return true;
}
static void spell_refresh_lua(SvApp *app)
{
    if(!app->spell_lua || !sv_lua_ready(app->spell_lua) || !app->session)return;
    SvHud hud=sv_session_hud(app->session);
    SvCharacterIdentity identity=sv_session_identity(app->session);
    SvLuaGameSnapshot snapshot={.generation=app->view.generation,.revision=hud.revision+identity.revision+sv_skills_revision(sv_app_skills(app))+sv_items_revision(sv_app_items(app)),
        .player_available=identity.available&&sv_hud_has(&hud,SV_HUD_EXPERIENCE),
        .stats_available=sv_hud_has(&hud,SV_HUD_STATS),
        .mana_available=sv_hud_has(&hud,SV_HUD_MANA),
        .hp_available=sv_hud_has(&hud,SV_HUD_HP),
        .race=identity.race,.class_id=identity.class_id,.level=hud.experience.level,
        .mana=hud.mana.current,.hp=hud.hp.current,.maximum_hp=hud.hp.maximum,
        .stun=hud.stun,.blind=hud.blind,.confused=hud.confusion,
        .icky_wield=hud.encumbrance[6],.admin_dm=identity.admin_dm,
        .read_item=spell_read_item,.item_context=app};
    /* grace/anti_magic/antimagic are zero-initialized unsent fields in the
     * legacy client too; do not invent a new source for them in SV. */
    for(int i=0;i<6;++i) {
        snapshot.stats_available=snapshot.stats_available&&hud.stats[i].available;
        snapshot.stat_index[i]=hud.stats[i].index;snapshot.stat_use[i]=hud.stats[i].current;
    }
    for(int i=0;i<SV_LUA_GAME_SKILLS;++i) {
        const SvSkill *skill=sv_skills_get(sv_app_skills(app),i);
        if(skill&&skill->state_available){snapshot.skill_available[i]=true;snapshot.skills[i]=skill->value;}
    }
    (void)sv_lua_game_set(app->spell_lua,&snapshot);
}
static int spell_form_name(void *context,const char *name)
{
    SvApp *app=context;SvFilePath path={0};
    if(!name||!app->spell_library[0]||
       !sv_file_path(&path,app->spell_library,"game/r_info.txt",SV_FILE_BUNDLED))return -1;
    FILE *source=fopen(path.path,"r");if(!source)return -1;
    char line[1024];int found=-1,candidate=-1;
    bool discard=false;
    while(fgets(line,sizeof(line),source)) {
        line[strcspn(line,"\r\n")]=0;
        char *record=line;
        /* Match legacy local monster-name loading's condition stripping. */
        while(*record=='$'||*record=='%') {
            char *dollar=strchr(record+1,'$'),*bang=strchr(record+1,'!');
            char *end=!dollar?bang:!bang?dollar:dollar<bang?dollar:bang;
            if(!end)break;
            if(*record=='$'&&*end=='$'&&
               (!strncmp(record+1,"RPG_SERVER",10)||!strncmp(record+1,"TEST_SERVER",11)||
                !strncmp(record+1,"ARCADE_SERVER",13))){record="";break;}
            if(*record=='$'&&*end=='!'&&!strncmp(record+1,"HALLOWEEN",9)&&
               strstr(record,"JOKEANGBAND")){record="";break;}
            record=end+1;
        }
        if(record[0]=='F'&&record[1]==':'&&candidate>=0) {
            if(strstr(record,"PET")||strstr(record,"NEUTRAL")||strstr(record,"JOKEANGBAND"))discard=true;
            continue;
        }
        if(record[0]!='N'||record[1]!=':')continue;
        /* init_monster_list decides whether a name is retained only after
         * that monster's flags. Numeric form entry remains independent. */
        if(candidate>=0&&!discard){found=candidate;break;}
        candidate=-1;discard=false;
        char *end;long id=strtol(record+2,&end,10);
        if(*end!=':'||id<0||id>2767||strcasecmp(end+1,name))continue;
        candidate=(int)id;
        discard=id==1152||id==1153; /* RI_BLUE / RI_MIRROR. */
        for(const char *p=end+1;*p&&!discard;++p)
            if(!strncasecmp(p,"Test Blob",9))discard=true;
    }
    if(found<0&&candidate>=0&&!discard)found=candidate;
    fclose(source);return found;
}
static SvResult spell_chat(void *context,const char *text)
{return sv_protocol_send_message(((SvApp *)context)->protocol,text);}
static SvSpellContext spell_context(SvApp *app)
{
    spell_refresh_lua(app);
    SvCharacterIdentity identity=sv_session_identity(app->session);
    SvTitle title=sv_session_title(app->session);
    SvSpellContext context={.generation=app->view.generation,.skills=sv_app_skills(app),
        .items=sv_app_items(app),.spells=sv_session_spells(app->session),
        .lua=app->spell_lua&&sv_lua_ready(app->spell_lua)?app->spell_lua:NULL,
        .trait=identity.trait,.ghost=title.ghost,
        .player_revision=sv_session_hud(app->session).revision+identity.revision,
        .safe_macros=input_option(app,"safe_macros"),.macro_active=app->skills_macro,
        .show_lists=input_option(app,"always_show_lists"),
        .other_query=input_option(app,"other_query_flag"),
        .limit_spells=(app->view.server_flags[1]&0x00000008U)!=0,
        .form_by_name=spell_form_name,.form_context=app,.chat=spell_chat,.chat_context=app};
    sv_protocol_version(app->protocol,context.version);return context;
}
const SvSpellView *sv_app_spells_view(const SvApp *app)
{return app?&app->spells_input.view:NULL;}
const SvSpells *sv_app_spells(const SvApp *app)
{return app?sv_session_spells(app->session):NULL;}
const SvItem *sv_app_spell_book(const SvApp *app,int slot)
{
    const SvItem *item=sv_items_find(sv_app_items(app),slot);
    return item?item:app?sv_spells_input_book(&app->spells_input,slot):NULL;
}
SvResult sv_app_set_lua_gameplay(SvApp *app,SvLuaRuntime *runtime)
{
    if(!app)return SV_INVALID;
    if(app->busy)return SV_BUSY;
    app->spell_lua=runtime;return SV_OK;
}
SvResult sv_app_set_spell_library(SvApp *app,const char *library)
{
    if(!app||!library||strlen(library)>=sizeof(app->spell_library))return SV_INVALID;
    if(app->busy)return SV_BUSY;
    memcpy(app->spell_library,library,strlen(library)+1);return SV_OK;
}
static bool spell_item_filter(void *owner,const SvItems *items,const SvItem *item,int slot)
{
    (void)items;(void)item;SvApp *app=owner;SvSpellContext context=spell_context(app);
    return sv_spells_input_item_eligible(&app->spells_input,&context,slot);
}
/* Server spell requests wait for the real current owner, as legacy qbuf does.
 * Their dedicated session queue does not occupy the generic prompt slot. */
static SvResult pump_server_spell(SvApp *app,bool allow_send)
{
    (void)allow_send;
    if(!app->session||app->server_spell_sequence||
       app->spells_input.view.stage!=SV_SPELL_CLOSED||app->spells_input.chat_count)return SV_OK;
    SvServerRequest request=sv_session_spell_request(app->session);
    if(!request.pending)return SV_OK;
    SvServerRequest item=sv_session_item_request(app->session);
    if((item.pending&&item.sequence<request.sequence)||app->item_action.action||
       app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED||app->spell_item_sequence||
       app->view.direction.sequence||app->view.target_interaction.active||
       app->view.target_interaction.pending||app->skills_input.view.surface!=SV_SKILLS_CLOSED||
       app->view.paused||app->view.request.pending||app->quantity.active||app->quantity.completed||
       app->view.message_input.active||app->input.confirmation_waiting||
       app->view.temporary.document_open||app->view.temporary.sell_pending||
       app->view.temporary.store_open||(app->direction_blocked&&!app->item_c025_parent)||
       app->map_input.view.overview||
       app->map_input.view.locate||app->map_input.view.pending)return SV_OK;
    SvSpellContext context=spell_context(app);
    app->server_spell_sequence=request.sequence;
    app->spell_from_abilities=false;
    app->spell_from_item=false;
    SvResult result=sv_spells_input_choose(&app->spells_input,&context,request.item,app->skills_macro);
    if(result!=SV_OK){
        app->server_spell_sequence=0;
        return result;
    }
    if(app->spells_input.view.stage==SV_SPELL_CLOSED){
        result=sv_session_complete_spell_request(app->session,request.sequence);
        app->server_spell_sequence=0;
    }
    map_context(app);
    return result;
}
static SvResult start_item_spell(SvApp *app,int skill_id,int slot,bool trap,bool macro)
{
    if(app->spells_input.view.stage!=SV_SPELL_CLOSED||app->spells_input.chat_count||
       app->view.paused||app->view.request.pending||app->view.direction.sequence||
       app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED)return SV_BUSY;
    SvSpellContext context=spell_context(app);
    app->spell_from_abilities=false;
    app->spell_from_item=true;
    SvResult result=trap?sv_spells_input_use_trap(&app->spells_input,&context,slot,macro):
        sv_spells_input_use(&app->spells_input,&context,skill_id,slot,macro);
    if(result!=SV_OK&&result!=SV_RECOVERED&&result!=SV_UNSUPPORTED){
        app->spell_from_item=false;
        return result;
    }
    return spells_complete(app,result);
}
static void spell_finish_owner(SvApp *app)
{
    SvSpellsInput *input=&app->spells_input;
    app->view.store_book=false;
    if(app->server_spell_sequence) {
        (void)sv_session_complete_spell_request(app->session,app->server_spell_sequence);
        app->server_spell_sequence=0;
    }
    app->spell_from_item=false;
    if(input->view.notice[0]){
        snprintf(app->view.notice,sizeof(app->view.notice),"%.159s",input->view.notice);
        input->view.notice[0]=0;
    }
    if(input->flush_macro){app->input_macro_at=app->input_macro_size=0;input->flush_macro=false;}
    if(app->spell_item_sequence) {
        if(app->item_selector.local&&app->item_selector.view.sequence==app->spell_item_sequence)
            sv_item_selector_reset(&app->item_selector);
        app->spell_item_sequence=0;sync_item_selector(app);
    }
    if(app->spell_direction_sequence) {
        if(app->view.direction.sequence==app->spell_direction_sequence) {
            if(app->view.direction.targeting) {
                if(app->view.target_interaction.pending){app->target_cancel_pending=true;return;}
                if(app->view.target_interaction.active)finish_target(app,true);
            }
            app->view.direction=(SvDirectionView){0};
        }
        app->spell_direction_sequence=0;
    }
    if(app->spell_from_abilities) {
        if(input->view.cancelled)app->skills_input.view.surface=SV_SKILLS_ABILITIES;
        app->spell_from_abilities=false;
    }
}
static SvResult pump_spells(SvApp *app,bool allow_send)
{
    SvSpellsInput *input=&app->spells_input;
    if(input->view.stage==SV_SPELL_CLOSED&&!input->chat_count) {
        spell_finish_owner(app);
        SvResult next=pump_server_spell(app,allow_send);
        if(next!=SV_OK)return next;
        if(input->view.stage==SV_SPELL_CLOSED){map_context(app);return SV_OK;}
    }
    SvSpellContext context=spell_context(app);
    SvResult chat=sv_spells_input_flush_chat(input,&context);
    if(chat!=SV_OK&&chat!=SV_WAITING&&chat!=SV_BACKPRESSURE)return chat;
    if(input->view.stage==SV_SPELL_CLOSED){spell_finish_owner(app);map_context(app);return chat==SV_BACKPRESSURE?chat:SV_OK;}
    sv_spells_input_sync(input,&context);
    if(input->flush_macro){app->input_macro_at=app->input_macro_size=0;input->flush_macro=false;}
    if(input->view.notice[0])snprintf(app->view.notice,sizeof(app->view.notice),"%.159s",input->view.notice);
    if(app->view.paused||app->view.request.pending||app->view.temporary.document_open)return SV_OK;
    if(input->view.stage==SV_SPELL_ITEM&&!app->spell_item_sequence&&
       app->item_selector.view.phase==SV_ITEM_SELECT_CLOSED&&
       (!sv_session_item_request(app->session).pending||
        (app->server_spell_sequence&&app->server_spell_sequence<
         sv_session_item_request(app->session).sequence))) {
        if(app->item_action_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
        SvItemSelectPolicy policy=input->item_policy;
        policy.show_list=context.show_lists;policy.show_weights=input_option(app,"show_weights");
        policy.short_names=input_option(app,"short_item_names");
        policy.id_selection=input_option(app,"id_selection");
        policy.prefer_bag=input_option(app,"prefer_subinven");
        policy.autoswitch=input_option(app,"autoswitch_inven");
        policy.safe_macros=context.safe_macros;
        policy.context_filter=spell_item_filter;policy.filter_context=app;
        app->spell_item_sequence=++app->item_action_sequence;
        sv_item_selector_begin(&app->item_selector,context.items,policy,app->spell_item_sequence,true);
        sync_item_selector(app);
        if(app->item_selector.outcome!=SV_ITEM_SELECT_PENDING) {
            SvResult selected=pump_item_selector(app,allow_send);
            if(selected!=SV_OK)return selected;
        }
    }
    if(input->view.stage==SV_SPELL_DIRECTION) {
        if(!app->spell_direction_sequence) {
            SvResult started=start_direction(app,0,SV_DIRECTIONAL_NONE,&app->spell_direction_sequence);
            if(started!=SV_OK&&started!=SV_BUSY)return started;
        } else if(app->view.direction.ready&&!direction_input_busy(app)) {
            SvDirectionResult direction=app->direction_result;
            app->view.direction=(SvDirectionView){0};app->spell_direction_sequence=0;
            SvResult result=sv_spells_input_direction(input,&context,direction.direction,direction.cancelled);
            if(result!=SV_OK&&result!=SV_WAITING)return result;
        }
    }
    const SvSpellCommand *command=sv_spells_input_command(input);
    if(command&&allow_send) {
        bool item_parent=app->spell_from_item,server_reply=command->server_reply;
        SvResult sent=sv_protocol_send_spell(app->protocol,command);
        if(sent!=SV_OK)return sent;
        if(command->server_reply) {
            SvResult completed=sv_session_complete_spell_request(app->session,app->server_spell_sequence);
            if(completed!=SV_OK)return completed;
            app->server_spell_sequence=0;
        }
        sv_spells_input_sent(input);
        /* Use -> C024 keeps its bounded remainder for one server child, just
         * like direct activation. Ordinary C024 callers retain their policy. */
        if(app->skills_macro) {
            if(item_parent&&!server_reply) {
                app->item_macro_waiting_child=true;
                app->item_macro_child_sequence=0;
            } else clear_item_macro(app);
        }
    }
    if(input->view.stage==SV_SPELL_CLOSED)spell_finish_owner(app);
    map_context(app);return SV_OK;
}
static SvResult spells_complete(SvApp *app,SvResult result)
{
    if(result!=SV_OK&&result!=SV_WAITING&&result!=SV_RECOVERED&&result!=SV_UNSUPPORTED&&result!=SV_BACKPRESSURE&&
       !(result==SV_STALE&&app->spells_input.view.stage==SV_SPELL_CLOSED))return result;
    if(app->spell_item_sequence&&app->spells_input.view.stage!=SV_SPELL_ITEM) {
        sv_item_selector_reset(&app->item_selector);app->spell_item_sequence=0;sync_item_selector(app);
    }
    SvResult pumped=pump_spells(app,!app->change_pending&&!sv_protocol_pending(app->protocol));
    map_context(app);publish(app,SV_PRESENT_INPUT,now(app),0,1);
    return pumped==SV_BACKPRESSURE?SV_OK:pumped;
}
static SvResult spells_access(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    if(app->view.paused||app->view.request.pending||app->view.temporary.document_open||
       (app->view.temporary.sell_pending&&!app->view.store_book))return SV_BUSY;
    return app->spells_input.view.stage==SV_SPELL_CLOSED?SV_STALE:SV_OK;
}
SvResult sv_app_spells_key(SvApp *app,uint64_t generation,unsigned char key)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    return spells_complete(app,sv_spells_input_key(&app->spells_input,&context,key));
}
SvResult sv_app_spells_pick(SvApp *app,uint64_t generation,int row,bool describe)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    return spells_complete(app,sv_spells_input_pick(&app->spells_input,&context,row,describe));
}
SvResult sv_app_spells_text(SvApp *app,uint64_t generation,const char *text)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    if(app->spells_input.view.stage!=SV_SPELL_TEXT)return SV_BUSY;
    sv_spells_input_text(&app->spells_input,text);return spells_complete(app,SV_OK);
}
SvResult sv_app_spells_edit(SvApp *app,uint64_t generation,SvEditKey key)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    return spells_complete(app,sv_spells_input_edit(&app->spells_input,&context,key));
}
SvResult sv_app_spells_move(SvApp *app,uint64_t generation,int delta)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    sv_spells_input_move(&app->spells_input,delta);return spells_complete(app,SV_OK);
}
SvResult sv_app_spells_scroll(SvApp *app,uint64_t generation,int delta)
{return sv_app_spells_move(app,generation,delta);}
static SvResult spell_open_access(SvApp *app,uint64_t generation)
{
    SvResult result=accepts(app,generation);if(result!=SV_OK)return result;
    if(app->spells_input.view.stage!=SV_SPELL_CLOSED||app->spells_input.chat_count||app->item_selector.view.phase!=SV_ITEM_SELECT_CLOSED||
       app->view.direction.sequence||app->view.request.pending||app->view.paused||app->quantity.active||
       app->view.temporary.document_open||app->view.temporary.sell_pending)return SV_BUSY;
    return SV_OK;
}
SvResult sv_app_spells_browse(SvApp *app,uint64_t generation,int slot)
{
    SvResult result=spell_open_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    SvResult opened=sv_spells_input_browse(&app->spells_input,&context,slot);
    if(opened==SV_OK)replace_waiting_item_macro(app);
    return spells_complete(app,opened);
}
SvResult sv_app_spells_browse_book(SvApp *app,uint64_t generation,int slot,const SvItem *book)
{
    SvResult result=spell_open_access(app,generation);if(result!=SV_OK)return result;
    if(!book||slot>=0)return SV_INVALID;
    SvSpellContext context=spell_context(app);
    SvResult opened=sv_spells_input_browse_book(&app->spells_input,&context,slot,book);
    if(opened==SV_OK)replace_waiting_item_macro(app);
    return spells_complete(app,opened);
}
bool sv_app_spells_choosing_book(const SvApp *app)
{
    return app && sv_spells_input_choosing_book(&app->spells_input);
}
SvResult sv_app_spells_book_pick(SvApp *app,uint64_t generation,int slot)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    return spells_complete(app,sv_spells_input_book_pick(&app->spells_input,&context,slot));
}
SvResult sv_app_spells_ghost(SvApp *app,uint64_t generation)
{
    SvResult result=spell_open_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    SvResult opened=sv_spells_input_ghost(&app->spells_input,&context,false);
    if(opened==SV_OK)replace_waiting_item_macro(app);
    return spells_complete(app,opened);
}
SvResult sv_app_use_ability(SvApp *app,uint64_t generation,int32_t mkey)
{
    SvResult result=spell_open_access(app,generation);if(result!=SV_OK)return result;
    if(app->view.context!=SV_CONTEXT_GAME||app->view.message_input.active||
       app->view.temporary.store_open||app->direction_blocked||app->command_pending)return SV_BUSY;
    if(mkey<=0)return SV_INVALID;
    for(int id=1;id<SV_SKILL_COUNT;++id){
        const SvSkill *skill=sv_skills_get(sv_app_skills(app),id);
        if(!skill||!skill->metadata_available||!skill->state_available||
           skill->value<SV_SKILL_STEP||skill->mkey!=mkey)continue;
        SvSkillChoice choice={.kind=SV_SKILL_CHOICE_SELECTED,.generation=generation,.id=id,.mkey=mkey};
        SvSpellContext context=spell_context(app);context.show_lists=true;
        replace_waiting_item_macro(app);
        cancel_route(app);app->spell_from_abilities=false;
        return spells_complete(app,sv_spells_input_open(&app->spells_input,&context,&choice,false));
    }
    return SV_STALE;
}
SvResult sv_app_spells_confirm(SvApp *app,uint64_t generation,bool answer)
{
    SvResult result=spells_access(app,generation);if(result!=SV_OK)return result;
    SvSpellContext context=spell_context(app);
    return spells_complete(app,sv_spells_input_confirm(&app->spells_input,&context,answer));
}
