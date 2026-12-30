/* Included by app.c. Network and UI events share this owner. Native views
 * never retain a row pointer and never construct a transaction themselves. */
static void store_detach(SvApp *app)
{
    if(app->store_selector_sequence || app->store_item_action) {
        sv_item_selector_reset(&app->item_selector);
        if(app->store_item_action)reset_item_action(app);
        app->store_item_action=false;
        app->store_selector_sequence=0;
        sync_item_selector(app);
    }
    if(app->view.store_chat) {
        app->view.message_input=(SvMessageInputView){0};
        app->view.store_chat=false;
    }
    if(app->view.store_book) {
        sv_spells_input_reset(&app->spells_input);
        app->view.store_book=false;
    }
    if(app->store_macro)clear_item_macro(app);
    app->store_input=(SvStoreInput){0};
    app->store_bag=-1;
    map_context(app);
}

static SvResult store_book(SvApp *app,int index)
{
    const SvStore *store=sv_session_store(app->session);
    if(index<0||index>=store->stock_num||!store->stock[index].present)return SV_STALE;
    const SvStoreItem *row=&store->stock[index];
    SvItem book={.revision=row->revision,.available=true,.wide=true,
        .tval=row->tval,.sval=row->sval,.pval=row->pval,.attr=row->attr,
        .weight=row->weight,.count=row->number};
    memcpy(book.xtra,row->xtra,sizeof(book.xtra));
    snprintf(book.name,sizeof(book.name),"%.*s",(int)sizeof(book.name)-1,row->name);
    app->view.store_book=true;
    SvResult result=sv_app_spells_browse_book(app,app->view.generation,-(index+1),&book);
    app->view.store_book=app->spells_input.view.stage!=SV_SPELL_CLOSED && result==SV_OK;
    if(result==SV_OK&&!app->view.store_book&&app->spells_input.view.store_examine) {
        SvAppView view=sv_app_view(app);
        return sv_store_empty_book(&app->store_input,&view,app->protocol,index);
    }
    return result;
}

static SvResult store_local(SvApp *app,unsigned char key)
{
    switch(key) {
    case 'i': case 'e': case 'b':
        if(app->view.store_list_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
        ++app->view.store_list_sequence;
        app->view.store_list_key=key;
        return SV_OK;
    case ':':
        if(app->view.message_input.active)return SV_BUSY;
        app->view.store_chat=true;
        return open_message_editor(app);
    default: {
        unsigned char command=key==23?'W':key==4?'k':key=='T'?'t':key;
        SvItemAction action=sv_item_action_binding(command,0);
        if(!action)return SV_WAITING;
        return sv_app_item_action(app,app->view.generation,action,command,0,-1);
    }
    }
}

static SvResult store_child(SvApp *app)
{
    SvStoreInput *input=&app->store_input;
    SvStoreChild child=input->child;
    input->child=SV_STORE_CHILD_NONE;
    switch(child) {
    case SV_STORE_CHILD_NONE:return SV_OK;
    case SV_STORE_CHILD_LOCAL:return store_local(app,input->local_key);
    case SV_STORE_CHILD_LEAVE:
        return sv_app_close_temporary(app,app->view.generation,input->sequence,false);
    case SV_STORE_CHILD_DECLINE: {
        SvResult result=sv_session_decline_sell(app->session,input->sequence);
        app->view.temporary=sv_session_temporary(app->session);
        return result;
    }
    case SV_STORE_CHILD_BOOK:return store_book(app,input->index);
    case SV_STORE_CHILD_ITEM: {
        if(app->item_action_sequence==UINT64_MAX)return SV_EVENT_OVERFLOW;
        SvItemSelectPolicy policy=input->policy;
        SvItemSelectPolicy prefs=item_policy(app,0,-1);
        policy.prefer_bag=prefs.prefer_bag;
        policy.autoswitch=prefs.autoswitch;
        policy.show_list=prefs.show_list;
        policy.show_weights=prefs.show_weights;
        policy.short_names=prefs.short_names;
        policy.id_selection=prefs.id_selection;
        policy.safe_macros=prefs.safe_macros;
        if(app->store_bag>=0 && input->flow==SV_STORE_FLOW_SELL) {
            policy.bag=app->store_bag;
            policy.sources=SV_ITEM_SOURCE_BAG;
        }
        app->store_selector_sequence=++app->item_action_sequence;
        sv_item_selector_begin(&app->item_selector,sv_app_items(app),policy,
            app->store_selector_sequence,true);
        return item_input_complete(app);
    }
    }
    return SV_INVALID;
}

static SvResult store_selected(SvApp *app)
{
    SvItemSelector *selector=&app->item_selector;
    int slot=selector->outcome==SV_ITEM_SELECT_CHOSEN?selector->selected_slot:-1;
    bool verified=selector->verified;
    if(selector->outcome==SV_ITEM_SELECT_UNAVAILABLE)item_notice(app,selector->view.hint);
    app->store_selector_sequence=0;
    sv_item_selector_reset(selector);
    sync_item_selector(app);
    SvAppView view=sv_app_view(app);
    SvResult result=sv_store_item(&app->store_input,&view,app->protocol,slot,verified);
    if(result==SV_OK)result=store_child(app);
    return result==SV_WAITING||result==SV_STALE?SV_OK:result;
}

/* Never retry a kick acknowledgement after a new visit has started. */
static SvResult pump_store(SvApp *app)
{
    const SvStore *store=sv_session_store(app->session);
    if(!store)return SV_OK;
    SvStoreInput *input=&app->store_input;
    if(input->sequence&&(!store->open||store->sequence!=input->sequence))store_detach(app);
    if(store->kick_sequence && store->kick_sequence!=app->store_kick) {
        if(store->kick_sequence==store->sequence&&!store->open) {
            SvStoreCommand leave={.kind=SV_STORE_LEAVE};
            SvResult sent=sv_protocol_send_store(app->protocol,&leave);
            if(sent!=SV_OK)return sent;
        }
        app->store_kick=store->kick_sequence;
    }
    if(!store->open||store->special)return SV_OK;
    if(!input->sequence) {
        cancel_route(app);
        app->store_bag=-1;
        clear_item_macro(app);
    }
    if(app->view.store_book) {
        int index=-(app->spells_input.view.book_slot+1);
        if(index<0||index>=store->stock_num||
           store->stock[index].revision!=app->spells_input.book_copy.revision) {
            sv_spells_input_reset(&app->spells_input);
            app->view.store_book=false;
        }
    }
    input->options=(SvStoreOptions){.items=sv_app_items(app),.ins=app->startup_ins,
        .lua=app->spell_lua&&sv_lua_ready(app->spell_lua)?app->spell_lua:NULL,
        .chat=app->item_chat_mode,.big_map=sv_map_rows(sv_session_map(app->session))==SV_MAP_BIG_ROWS,
        .no_verify_sell=input_option(app,"no_verify_sell"),
        .whole_ammo_stack=input_option(app,"whole_ammo_stack"),
        .auto_inscr_off=input_option(app,"auto_inscr_off"),.id_selection=input_option(app,"id_selection")};
    SvAppView view=sv_app_view(app);
    SvResult result=sv_store_sync(input,&view,app->protocol);
    if(app->store_selector_sequence&&input->stage!=SV_STORE_ITEM) {
        app->store_selector_sequence=0;
        sv_item_selector_reset(&app->item_selector);
        sync_item_selector(app);
    }
    if(result==SV_OK)result=store_child(app);
    map_context(app);
    return result==SV_WAITING||result==SV_STALE?SV_OK:result;
}

bool sv_app_store_allows_item(const SvApp *app,SvItemAction action)
{
    if(!app->view.temporary.store_open)return true;
    SvAppView view=sv_app_view(app);
    return view.store&&!view.store->special&&view.store_stage==SV_STORE_ROOT&&
        !view.store_chat&&!view.store_book&&!view.store_input->pending&&sv_store_allows_item(&view,action);
}

static SvResult store_input(SvApp *app,uint64_t generation,uint64_t revision,
    SvResult (*apply)(SvStoreInput *,const SvAppView *,SvProtocol *,int),int value)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    SvAppView view=sv_app_view(app);
    if(!view.store||!view.store->open||view.store->revision!=revision)return SV_STALE;
    if(view.paused||view.request.pending||view.temporary.document_open||view.store_chat||
       view.store_book||view.item_selector.phase!=SV_ITEM_SELECT_CLOSED)return SV_BUSY;
    if(view.store->special)return value==27&&apply==sv_store_key?
        sv_app_close_temporary(app,generation,view.store->sequence,false):SV_WAITING;
    if(app->change_pending||sv_protocol_pending(app->protocol))return SV_BUSY;
    if(app->store_input.flow==SV_STORE_FLOW_PASTE)spell_refresh_lua(app);
    app->view.notice[0]=0;
    result=apply(&app->store_input,&view,app->protocol,value);
    if(result==SV_OK)result=store_child(app);
    if(result==SV_OK||result==SV_WAITING) {
        map_context(app);
        publish(app,SV_PRESENT_INPUT,now(app),view.temporary.store_sequence,1);
    }
    return result;
}
SvResult sv_app_store_key(SvApp *app,uint64_t generation,uint64_t revision,int key)
{return store_input(app,generation,revision,sv_store_key,key);}
SvResult sv_app_store_choose(SvApp *app,uint64_t generation,uint64_t revision,int index)
{return store_input(app,generation,revision,sv_store_choose,index);}
SvResult sv_app_store_action(SvApp *app,uint64_t generation,uint64_t revision,int slot)
{return store_input(app,generation,revision,sv_store_action,slot);}
/* An explicit pointer selection must not trigger the selector's automatic
 * inscription shortcut for a different object. Reuse its policy and the
 * regular quantity, donation and offer handling for this exact slot. */
static SvResult sell_at(SvStoreInput *input,const SvAppView *view,SvProtocol *protocol,int item)
{
    int slot=sv_store_actions(view->store).sell;
    if(slot<0)return SV_WAITING;
    SvResult result=sv_store_action(input,view,protocol,slot);
    if(result!=SV_OK||input->stage!=SV_STORE_ITEM)return result;
    return sv_store_item(input,view,protocol,item,false);
}
SvResult sv_app_store_sell_at(SvApp *app,uint64_t generation,uint64_t revision,int item,uint64_t item_revision)
{
    const SvItem *current=sv_items_find(sv_app_items(app),item);
    if(!current||current->revision!=item_revision)return SV_STALE;
    return store_input(app,generation,revision,sell_at,item);
}
SvResult sv_app_store_sell(SvApp *app,uint64_t generation,int bag)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    const SvStore *store=sv_session_store(app->session);
    if(!store||!store->open||!sv_items_bag_capacity(sv_app_items(app),bag))return SV_STALE;
    int slot=sv_store_actions(store).sell;
    if(slot<0)return SV_WAITING;
    app->store_bag=bag;
    result=sv_app_store_action(app,generation,store->revision,slot);
    app->store_bag=-1;
    return result;
}
SvResult sv_app_store_edit(SvApp *app,uint64_t generation,uint64_t revision,SvEditKey key)
{
    SvResult result=accepts(app,generation);
    if(result!=SV_OK)return result;
    SvAppView view=sv_app_view(app);
    if(!view.store||!view.store->open||view.store->revision!=revision||
       view.store_stage!=SV_STORE_QUANTITY)return SV_STALE;
    if(view.paused||view.request.pending||view.temporary.document_open||
       app->change_pending||sv_protocol_pending(app->protocol))return SV_BUSY;
    result=sv_store_edit(&app->store_input,&view,app->protocol,key);
    if(result==SV_OK)result=store_child(app);
    if(result==SV_OK)publish(app,SV_PRESENT_INPUT,now(app),view.temporary.store_sequence,1);
    return result;
}
