/* Included by store.c. Reuse the normal inventory for browsing and the
 * application's item selector for transactions. A control id encodes a
 * real slot (including its bag), never the position of a filtered row. */
enum { PACK_TAB = ACTION + SV_STORE_ACTIONS, PACK_SLOT = PACK_TAB + 3 };
static const SvItemSource pack_sources[] = {
    SV_ITEM_SOURCE_INVENTORY, SV_ITEM_SOURCE_EQUIPMENT, SV_ITEM_SOURCE_BAG
};

static SvResult pack_pointer(SvNativeStore *n,SvApp *app,SvAppView v,int id,SDL_FPoint point,
    bool menu,bool twice)
{
    bool picking=sv_store_pack_picker(v);
    SvItemLists *lists=n->pack;
    const SvItems *items=sv_app_items(app);
    if (!lists || (!picking && v.store_stage!=SV_STORE_ROOT) ||
        n->pack_sequence!=(picking?v.item_selector.sequence:v.store_list_sequence) ||
        n->pack_revision!=sv_items_revision(items)) return SV_STALE;
    if (id<PACK_SLOT) {
        int tab=id-PACK_TAB;
        if (picking) return sv_app_item_select_source(app,v.generation,pack_sources[tab]);
        lists->parent=(SvItemListPage){0};
        sv_item_lists_open(lists,(SvItemListKind)(SV_ITEM_LIST_INVENTORY+tab));
        return SV_OK;
    }
    int slot=id-PACK_SLOT;
    if (picking) return sv_app_item_select_slot(app,v.generation,slot);
    const SvItem *item=sv_items_find(items,slot);
    if (!item) return SV_STALE;
    if (lists->page.kind==SV_ITEM_LIST_CLOSED)
        sv_item_lists_open(lists,SV_ITEM_LIST_INVENTORY);
    lists->store_focus=true;
    lists->page.focus=slot;
    if (!menu) {
        if (lists->page.kind==SV_ITEM_LIST_BROWSE)
            return sv_item_lists_open_bag(lists,app,slot)?SV_OK:SV_STALE;
        if (twice && sell_slot(v.store)>=0)
            return sv_app_store_sell_at(app,v.generation,n->revision,slot,item->revision);
        return SV_OK;
    }
    return sv_item_lists_open_action(lists,app,v,
        (SvItemListRow){.slot=slot,.revision=item->revision},point)?SV_OK:SV_STALE;
}

static bool pack_tabs(Canvas *c,const SvAppView *v,SDL_FRect tabs,int current,bool picking)
{
    const SvStoreUi *u=&c->theme->store;
    const SvUiHelpStyle *keys=&c->theme->skills.ability_help;
    static const char *names[]={"Inventory","Equipment","Bags"};
    static const int icons[]={STORE_ART_INVENTORY,STORE_ART_EQUIPMENT,STORE_ART_BAGS};
    const SvItems *items=sv_app_items(c->app);
    int used=0;
    for (int i=0;i<SV_ITEM_PACK;++i) if (sv_items_find(items,i)) ++used;
    float s=c->scale, gap=u->gap*s, x=tabs.x;
    float unit=tabs.w/3;
    for (int i=0;i<3;++i) {
        bool on=i==current;
        bool allowed=picking?(v->item_selector.sources&pack_sources[i])!=0:v->store_stage==SV_STORE_ROOT;
        char key[]={"ieb"[i],0},caption[40];
        bool show_key=!picking;
        for (int j=0;j<SV_STORE_ACTIONS;++j)
            if (v->store->actions[j].action && v->store->actions[j].letter==key[0]) show_key=false;
        SDL_FRect b={x,tabs.y,unit+(i==0?1:i==2?-1:0)*u->icon_width*s,tabs.h};
        x+=b.w;
        float rise=SDL_min((on?1:2)*gap,b.h/3);
        b.x+=s; b.w-=2*s; b.y+=rise; b.h-=rise;
        bool hover=control(c,PACK_TAB+i,b,allowed).enabled && SDL_PointInRectFloat(&c->mouse,&b);
        if (c->enabled && allowed) sv_cursor_interactive(c->renderer,b);
        SDL_Color ink=on?u->brown:allowed?u->parchment:c->theme->muted;
        if (!sv_ui_box(c->renderer,b,on?u->parchment:hover?u->pack:u->cover,on?u->trim:u->border))
            return false;
        float glyph=SDL_min(b.h-2*gap,keys->key_height*s);
        float cap=show_key?SDL_max(glyph,(keys->key_size+2*keys->key_padding)*s):0;
        int w,h;
        snprintf(caption,sizeof(caption),"%s %d/%d",names[i],used,SV_ITEM_PACK);
        if (i || !sv_font_measure(c->font,caption,u->small_size,s,&w,&h,false) ||
            w+cap+glyph+4*gap>b.w) strcpy(caption,names[i]);
        if (!sv_font_measure(c->font,caption,u->small_size,s,&w,&h,false)) return false;
        if (w+cap+glyph+4*gap>b.w) glyph=0;
        float width=SDL_min(w,b.w-cap-glyph-3*gap);
        float left=b.x+(b.w-width-(cap?cap+gap:0)-(glyph?glyph+gap:0))/2;
        if (glyph) {
            SDL_FRect icon={left,b.y+(b.h-glyph)/2,glyph,glyph};
            if (!store_icon(c,icon,icons[i],ink)) return false;
            left+=glyph+gap;
        }
        if (!sv_ui_label(c->renderer,c->font,(SDL_FRect){left,b.y,width,b.h},caption,u->small_size,s,ink,true))
            return false;
        if (show_key) {
            SDL_FRect keycap={left+width+gap,b.y+(b.h-glyph)/2,cap,glyph};
            if (!glyph) { keycap.h=keys->key_height*s; keycap.y=b.y+(b.h-keycap.h)/2; }
            if (!sv_ui_box(c->renderer,keycap,on?u->parchment:keys->key_background,on?u->border:keys->key_border) ||
                !sv_ui_label(c->renderer,c->font,keycap,key,u->small_size,s,on?u->brown:keys->key_text,true)) return false;
        }
    }
    return true;
}

static bool pack_footer(Canvas *c,const SvAppView *v,SDL_FRect b,bool picking,int bag)
{
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale,gap=u->gap*s,height=SDL_min(b.h,u->action_height*s);
    float width=SDL_min(u->pocket_width*s,(b.w-gap)/2);
    SDL_FRect action={b.x+b.w-width,b.y+(b.h-height)/2,width,height};
    bool home=v->store->store_num==STORE_HOME || v->store->store_num==STORE_HOME_DUN;
    bool root=v->store_stage==SV_STORE_ROOT;
    const char *hint="Right-click for actions";
    char note[200];
    if (picking) {
        const SvItemSelectorView *selector=&v->item_selector;
        if (!shortcut(c,action,27,27,"Cancel",true,false,0,SECONDARY)) return false;
        snprintf(note,sizeof(note),"%s",selector->hint[0]?selector->hint:selector->prompt);
        hint=note;
    } else {
        if (home) {
            return shortcut(c,action,'$','$',"Deposit gold",root,false,STORE_ART_COIN,SECONDARY);
        }
        if (v->store->store_num==STORE_MATHOM_HOUSE) hint="Donations are permanent";
        else if (bag>=0) {
            const SvItem *item=sv_items_find(sv_app_items(c->app),bag);
            if (item) { snprintf(note,sizeof(note),"Bag: %s",display(item->name).text); hint=note; }
        } else if (c->layout->pack && c->layout->pack->store_focus) hint="Enter  Actions     Esc  Back";
    }
    if (picking) b.w-=width+gap;
    if (c->detail.length) {
        const char *name=c->detail.text;
        size_t cut=line_end(c,name,u->small_size,b.w);
        if (cut<strlen(name)) {
            char first[SV_MESSAGE_BYTES];
            memcpy(first,name,cut);
            first[cut]=0;
            b.h/=2;
            if (!sv_ui_label(c->renderer,c->font,b,first,u->small_size,s,u->parchment,false)) return false;
            b.y+=b.h;
            name+=cut;
        }
        hint=name;
    }
    return sv_ui_label(c->renderer,c->font,b,hint,u->small_size,s,picking?c->theme->gold:c->theme->muted,false);
}

static bool store_pack(Canvas *c,const SvAppView *v,SDL_FRect tabs,SDL_FRect table,SDL_FRect footer)
{
    SvNativeStore *n=c->layout;
    SvItemLists *lists=n->pack;
    SDL_Renderer *r=c->renderer;
    const SvStoreUi *u=&c->theme->store;
    const SvItems *items=sv_app_items(c->app);
    const SvItemSelectorView *selector=&v->item_selector;
    bool picking=sv_store_pack_picker(*v);
    int slots[SV_ITEM_TOTAL],base=0,bag=-1,count,current,focus=-1;
    if (!lists) return true;
    if (picking) {
        count=sv_item_selector_rows(c->app,*selector,slots,&base);
        current=selector->source==SV_ITEM_SOURCE_BAG?2:selector->source==SV_ITEM_SOURCE_EQUIPMENT?1:0;
        bag=selector->bag;
        focus=selector->focus_slot;
    } else {
        count=(int)sv_item_list_slots(lists,items,slots);
        current=lists->page.kind>=SV_ITEM_LIST_BROWSE?2:lists->page.kind==SV_ITEM_LIST_EQUIPMENT?1:0;
        if (lists->page.kind==SV_ITEM_LIST_BAG) bag=lists->bag;
        base=bag>=0?(bag+1)*SV_ITEM_BAG_MULTIPLIER:current==1?SV_ITEM_EQUIPMENT:0;
        if (lists->store_focus) {
            focus=lists->page.focus;
            int at=0;
            while (at<count && slots[at]!=focus) ++at;
            if (at==count) focus=lists->page.focus=count?slots[0]:-1;
        }
    }
    float s=c->scale, gap=u->gap*s, step=c->row_h, head=u->column_height*s;
    float key=u->key_width*s, icon=u->icon_width*s;
    float count_w=u->count_width*s, weight=n->weights?u->weight_width*s:0;
    float left=table.x+key+icon;
    float wx=table.x+table.w-2*gap-weight,qx=wx-count_w;
    float width=qx-left-gap;
    SDL_FRect body={table.x,table.y+head,table.w,table.h-head};
    if (body.h<=0 || width<=0 || step<=0) return true;
    if (!pack_tabs(c,v,tabs,current,picking) ||
        !sv_ui_fill(r,body,u->pack_bg) ||
        !sv_ui_fill(r,(SDL_FRect){table.x,table.y,table.w,head},u->parchment) ||
        !sv_ui_label(r,c->font,(SDL_FRect){left,table.y,width,head},"YOUR ITEM",u->small_size,s,u->brown,false) ||
        !sv_ui_label_right(r,c->font,(SDL_FRect){qx,table.y,count_w,head},"QUANTITY",u->small_size,s,u->brown) ||
        !sv_ui_label_right(r,c->font,(SDL_FRect){wx,table.y,weight,head},"WEIGHT",u->small_size,s,u->brown)) return false;

    /* All three item sources fit the 26-row stock grid, including bags
     * with SV_ITEM_SLOT_COUNT entries. Leave unused rows empty. */
    n->pack_revision=sv_items_revision(items);
    n->pack_sequence=picking?selector->sequence:v->store_list_sequence;
    lists->scroll_pending=false;
    lists->row_count=0;
    lists->layout_valid=true;
    lists->panel=body;
    lists->close=lists->back=(SDL_FRect){0};
    if (!count) {
        const char *empty=picking?"No eligible items":current==2?(bag>=0?"Empty bag":"No bags"):"Empty inventory";
        if (!sv_ui_label(r,c->font,body,empty,u->text_size,s,c->theme->muted,true)) return false;
    }

    int index=v->store_input->index;
    const SvStoreItem *stock=!picking && index>=0 && index<v->store->stock_num?&v->store->stock[index]:NULL;
    SvMessageText other=stock?row_name(stock->name,stock->number):(SvMessageText){0};
    for (int i=0;i<count;++i) {
        int slot=slots[i];
        SDL_FRect row={body.x,body.y+i*step,body.w,step};
        const SvItem *item=sv_items_find(items,slot);
        bool enabled=item && (picking||v->store_stage==SV_STORE_ROOT);
        bool active=control(c,PACK_SLOT+slot,row,enabled).enabled;
        if (active) sv_cursor_interactive(r,row);
        lists->rows[lists->row_count++]=(SvItemListRow){row,slot,item?item->revision:0};
        SvMessageText name=item?row_name(item->name,item->count):display("(empty)");
        bool match=item && stock && stock->present && stock->tval==item->tval && stock->sval==item->sval &&
            !strcmp(other.text,name.text);
        bool selected=slot==focus,hover=active && SDL_PointInRectFloat(&c->mouse,&row);
        SDL_Color bg=selected?u->selection:hover?u->hover:match?u->service_bg:i%2?u->pack_alt:u->pack_bg;
        if (!sv_ui_fill(r,row,bg) ||
            !sv_ui_fill(r,(SDL_FRect){row.x,row.y+step-s,row.w,s},u->rule) ||
            ((selected||match)&&!sv_ui_outline(r,row,selected?u->focus:u->hover))) return false;
        char letter[]={(char)('a'+slot-base),0};
        SDL_FRect mark={row.x,row.y+step/6,step*2/3,step*2/3};
        if (selected && !store_icon(c,mark,STORE_ART_RIGHT,u->focus)) return false;
        if (match&&!selected) {
            float x=mark.x+mark.w/2,y=mark.y+mark.h/2,d=gap*0.75f;
            SDL_Color ink=c->theme->item_lists.title;
            SDL_FPoint diamond[]={{x-d,y},{x,y-d},{x+d,y},{x,y+d},{x-d,y}};
            if (!SDL_SetRenderDrawColor(r,ink.r,ink.g,ink.b,ink.a) ||
                !SDL_RenderLines(r,diamond,SDL_arraysize(diamond))) return false;
        }
        SDL_FRect label={row.x+key/3,row.y,key*2/3,step};
        SDL_FRect box={left,row.y,width,step};
        if (!sv_ui_label(r,c->font,label,letter,u->text_size,s,u->trim,true) ||
            !row_text(c,&name,item?item->attr:2,box,selected)) return false;
        SDL_FRect glyph={row.x+key,row.y,icon,step};
        if (!item) {
            if (current==1) {
                float size=SDL_min(step,u->text_size*s);
                glyph.x+=(glyph.w-size)/2; glyph.y+=(glyph.h-size)/2;
                glyph.w=glyph.h=size;
                if (!sv_hud_icon_draw(r,sv_equipment_slot_icon(slot-SV_ITEM_EQUIPMENT,NULL),
                    glyph,c->theme->muted)) return false;
            }
            continue;
        }
        if (!item_icon(c,glyph,item->tval,item->sval,item->attr)) return false;
        char qty[32],lbs[32];
        unsigned capacity=sv_items_bag_capacity(items,slot);
        if (capacity) {
            unsigned used;
            sv_item_list_bag_info(items,slot,capacity,&used);
            snprintf(qty,sizeof(qty),"%u/%u",used,capacity);
        } else snprintf(qty,sizeof(qty),"%d",item->count);
        snprintf(lbs,sizeof(lbs),"%d.%d",item->weight/10,item->weight%10);
        if (!sv_ui_label_right(r,c->font,(SDL_FRect){qx,row.y,count_w,step},qty,u->text_size,s,c->theme->ink) ||
            !sv_ui_label_right(r,c->font,(SDL_FRect){wx,row.y,weight,step},lbs,u->text_size,s,c->theme->muted))
            return false;
    }
    return sv_ui_outline(r,table,u->border) && pack_footer(c,v,footer,picking,bag);
}
