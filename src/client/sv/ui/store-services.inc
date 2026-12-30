/* Included by store.c. The server can change actions without replacing the
 * store. Keep original packet slots for activation and for keyboard focus. */
static bool has_stock_panel(const SvStore *st) { return sv_store_actions(st).stock; }
static int sell_slot(const SvStore *st) { return sv_store_actions(st).sell; }

static bool service_button(Canvas *c,const SvAppView *v,SDL_FRect b,int slot,
    const char *label,int kind,bool allowed)
{
    const SvStoreAction *a=&v->store->actions[slot];
    const SvStoreInput *in=v->store_input;
    bool enabled=allowed && !v->store->special && in->stage==SV_STORE_ROOT;
    int icon=a->action;
    if (kind==SERVICE && icon!=72 && icon!=77 && icon!=78 && icon!=82 && icon!=85) icon=0;
    return shortcut(c,b,ACTION+slot,a->letter,label,enabled,in->action_focus==slot,icon,kind);
}

static const char *services_title(int id)
{
    switch (id) {
    case STORE_MAYOR: return "Town affairs";
    case STORE_CASTLE: case STORE_SEATRULING: case STORE_KINGTOWER: return "Royal court";
    case STORE_CASINO: return "Casino games";
    case 17: case 30: return "Enchantment";
    case 18: case 25: case 33: return "Arcane services";
    case 19: case 26: return "Healing";
    case 20: case 37: return "Aid & armour";
    case 21: case 36: return "Archery";
    case 23: return "The looking glass";
    case 31: return "Herbal medicine";
    case 32: return "Songs";
    case STORE_SEADOME: return "Restoration & quests";
    case STORE_MERCHANTS_GUILD: return "Bank & mail";
    case 80: return "Selling items";
    default: return "Services";
    }
}

static bool stock_heading(Canvas *c,const SvAppView *v,SDL_FRect b)
{
    const SvStore *st=v->store;
    SvStoreActions a=sv_store_actions(st);
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale,gap=u->gap*s;
    bool home=st->store_num==STORE_HOME || st->store_num==STORE_HOME_DUN;
    bool museum=st->store_num==STORE_MATHOM_HOUSE;
    const char *title=!a.stock?services_title(st->store_num):
        home?"Storage":museum?"Exhibits":"Shop stock";
    b.x+=gap; b.w-=gap;
    int tw,th;
    SvFont *heading=c->layout->serif?c->layout->serif:c->font;
    if (!sv_font_measure(heading,title,u->title_size,s,&tw,&th,false) ||
        !sv_ui_label(c->renderer,heading,b,title,u->title_size,s,u->parchment,false)) return false;
    if (!a.stock) return true;
    b.x+=tw+2*gap; b.w-=tw+3*gap;
    int count=st->stock_num;
    if (!home) for (int i=0;i<st->stock_num;++i)
        if (st->stock[i].present && st->stock[i].weight<0) --count;
    char text[24];
    snprintf(text,sizeof(text),"%d item%s",count,count==1?"":"s");
    return sv_font_measure(c->font,text,u->small_size,s,&tw,&th,false) &&
        (b.w<tw || sv_ui_label(c->renderer,c->font,b,text,u->small_size,s,c->theme->ink,false));
}

typedef struct {
    char name[sizeof(((SvStoreAction *)0)->name)], cost[24];
    bool closed, poor;
} ServiceLabel;

/* show_building() can retain the previous action's numeric cost when the
 * new label has no price. Only an explicit "(...gp)" is a quoted price.
 * Its full digits also survive older servers' 16-bit numeric field. */
static ServiceLabel service_label(const SvStoreAction *a,int gold)
{
    ServiceLabel label={0};
    SvMessageText plain=display(a->name);
    char *start=plain.text;
    while (*start==' ') ++start;
    if (*start && *start==a->letter && start[1]==')') start+=2;
    while (*start==' ') ++start;
    size_t n=strlen(start);
    while (n && start[n-1]==' ') start[--n]=0;
    char *suffix=strrchr(start,'(');
    if (suffix && suffix>start && suffix[-1]==' ') {
        if (!strcmp(suffix,"(closed)")) {
            label.closed=true;
            suffix[-1]=0;
        } else {
            size_t digits=strspn(suffix+1,"0123456789");
            if (digits && digits<=10 && !strcmp(suffix+1+digits,"gp)")) {
                snprintf(label.cost,sizeof(label.cost),"%.*s Au",(int)digits,suffix+1);
                label.poor=strtol(suffix+1,NULL,10)>gold;
                suffix[-1]=0;
            }
        }
    }
    SDL_strlcpy(label.name,*start?start:"Service",sizeof(label.name));
    return label;
}

static const char *service_group(int id,const SvStoreAction *a)
{
    if (id==STORE_MERCHANTS_GUILD)
        return a->bact==BACT_DEPOSIT || a->bact==BACT_WITHDRAW?"BANKING":"MAIL";
    if (id==STORE_CASINO)
        return a->bact==BACT_GAMBLE_RULES || a->bact==BACT_GO?"INFORMATION & CHALLENGES":"WAGER GAMES";
    if (id==23) return a->action==80 || a->action==81?"MEMORY":"DIVINATION";
    return id==STORE_MAYOR?"PUBLIC SERVICES":"SERVICES";
}

static bool service_row(Canvas *c,const SvAppView *v,SDL_FRect row,int slot,const ServiceLabel *label)
{
    const SvStoreUi *u=&c->theme->store;
    const SvStoreAction *a=&v->store->actions[slot];
    const SvStoreInput *in=v->store_input;
    float s=c->scale,gap=u->gap*s;
    bool enabled=!v->store->special;
    bool reset=a->action==80 || a->action==81;
    bool selected=in->stage==SV_STORE_ROOT?in->action_focus==slot:in->action_slot==slot;
    SvUiControl item=control(c,ACTION+slot,row,enabled && in->stage==SV_STORE_ROOT);
    bool hover=item.enabled && SDL_PointInRectFloat(&c->mouse,&row);
    SDL_Color bg=selected?u->selection:hover?u->hover:reset?u->brown:enabled?u->service_bg:u->stock_alt;
    SDL_Color ink=enabled?c->theme->ink:c->theme->muted;
    if (item.enabled) sv_cursor_interactive(c->renderer,row);
    if (!sv_ui_box(c->renderer,row,bg,selected?u->focus:hover?u->trim:u->rule)) return false;
    float side=SDL_min(row.h-gap,u->icon_width*s);
    SDL_FRect cap={row.x+gap,row.y+(row.h-side)/2,side,side};
    if (selected && !store_icon(c,cap,STORE_ART_RIGHT,u->focus)) return false;
    cap.x+=side+gap;
    char key[]={(char)a->letter,0};
    if (!sv_ui_box(c->renderer,cap,selected?u->focus:u->stock_bg,u->border) ||
        !sv_ui_label(c->renderer,c->font,cap,key,u->text_size,s,selected?u->brown:u->parchment,true)) return false;
    SDL_FRect text={cap.x+side+2*gap,row.y,row.x+row.w-cap.x-side-5*gap,row.h};
    const char *state=label->closed?"Closed":label->poor?"Not enough gold":reset?"Skill reset":
        (a->flags & BACT_F_GOLD_MORE)?"Wager":"";
    int tw,th;
    if (*label->cost) {
        if (!sv_font_measure(c->font,label->cost,u->text_size,s,&tw,&th,false) ||
            !sv_ui_label_right(c->renderer,c->font,text,label->cost,u->text_size,s,
                label->poor?u->danger:u->focus)) return false;
        text.w-=tw+2*gap;
    }
    if (*state) {
        if (!sv_font_measure(c->font,state,u->small_size,s,&tw,&th,false) ||
            !sv_ui_label_right(c->renderer,c->font,text,state,u->small_size,s,
                (a->flags & BACT_F_GOLD_MORE)?ink:u->danger)) return false;
        text.w-=tw+2*gap;
    }
    return sv_ui_label(c->renderer,c->font,text,label->name,u->text_size,s,ink,false);
}

static bool service_list(Canvas *c,const SvAppView *v,SDL_FRect b)
{
    const SvStore *st=v->store;
    const SvStoreUi *u=&c->theme->store;
    SvStoreActions a=sv_store_actions(st);
    float s=c->scale,gap=u->gap*s,heading=u->column_height*s;
    int groups=0;
    const char *group[SV_STORE_ACTIONS];
    ServiceLabel labels[SV_STORE_ACTIONS];
    bool priced=false;
    for (int i=0;i<a.count;++i) {
        const SvStoreAction *action=&st->actions[a.services[i]];
        group[i]=service_group(st->store_num,action);
        if (!i || strcmp(group[i-1],group[i])) ++groups;
        labels[i]=service_label(action,v->hud.currency.carried);
        if (labels[i].cost[0]) priced=true;
    }
    /* A constant service row size, even if the server hides optional
     * actions. Reduce the vista first on short screens. */
    float space=b.h-groups*(heading+gap)-gap;
    float step=SDL_min(u->service_height*s+gap,(b.h-SDL_max(groups,2)*(heading+gap)-gap)/SV_STORE_ACTIONS);
    float vista=a.count?SDL_min(2*u->service_height*s,space-step*a.count):b.h*.55f;
    if (!sv_ui_fill(c->renderer,b,u->stock_bg)) return false;
    if (vista>=u->row_height*s && !store_service_vista(c,(SDL_FRect){b.x,b.y,b.w,vista},st->store_num))
        return false;
    float y=b.y+vista;
    if (!a.count) {
        SDL_FRect line={b.x,y,b.w,u->action_height*s};
        if (!sv_ui_label(c->renderer,c->font,line,a.sell>=0?"This merchant buys items":"No services available",
                u->title_size,s,u->parchment,true)) return false;
        line.y+=line.h;
        if (a.sell>=0 && !sv_ui_label(c->renderer,c->font,line,"Double-click an item on the right to sell it.",
                u->text_size,s,c->theme->ink,true)) return false;
    }
    for (int i=0;i<a.count;++i) {
        if (!i || strcmp(group[i-1],group[i])) {
            SDL_FRect title={b.x,y,b.w,heading};
            if (!sv_ui_fill(c->renderer,title,u->parchment)) return false;
            title.x+=4*gap; title.w-=8*gap;
            if (!sv_ui_label(c->renderer,c->font,title,group[i],u->small_size,s,u->brown,false) ||
                (priced && !sv_ui_label_right(c->renderer,c->font,title,"COST",u->small_size,s,u->brown))) return false;
            y+=heading+gap;
        }
        SDL_FRect row={b.x+2*gap,y,b.w-4*gap,step-gap};
        if (!service_row(c,v,row,a.services[i],&labels[i])) return false;
        y+=step;
    }
    return sv_ui_outline(c->renderer,b,u->border);
}

static const char *service_short_name(const SvStoreAction *a,const ServiceLabel *label)
{
    /* Only the names in the narrow footer are abbreviated. */
    switch (a->action) {
    case 5: return "Rest";
    case 6: return "Food & drink";
    case 7: return "Rumors";
    case 16: return "Events";
    case 33: return "Dungeon recall";
    case 34: return "Level teleport";
    case 62: return "Extend house";
    case 68: return "Reports";
    case 70: return "Floor records";
    case 72: return "Order";
    case 82: return "Contact owner";
    default: return label->name;
    }
}

static bool service_strip(Canvas *c,const SvAppView *v,SDL_FRect *bar,const SvStoreActions *a)
{
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale,gap=u->gap*s;
    char labels[SV_STORE_ACTIONS][112];
    float width[SV_STORE_ACTIONS];
    int tw,th;
    if (!sv_font_measure(c->font,"Services",u->text_size,s,&tw,&th,false)) return false;
    float heading=tw+4*gap,total=0;
    for (int i=0;i<a->count;++i) {
        const SvStoreAction *act=&v->store->actions[a->services[i]];
        ServiceLabel label=service_label(act,v->hud.currency.carried);
        const char *cost=label.closed?"Closed":label.cost;
        snprintf(labels[i],sizeof(labels[i]),"%s%s%s",service_short_name(act,&label),*cost?" ":"",cost);
        if (!sv_font_measure(c->font,labels[i],u->small_size,s,&tw,&th,false)) return false;
        width[i]=tw+(u->icon_width+u->row_height)*s+4*gap;
        total+=width[i]+gap;
    }
    SDL_FRect b=*bar;
    b.w=SDL_min(bar->w,total+heading+gap);
    b.h=SDL_min(bar->h,u->action_height*s+2*gap);
    b.y+=(bar->h-b.h)/2;
    if (!sv_ui_box(c->renderer,b,u->service_bg,u->border)) return false;
    bar->x=b.x+b.w+gap;
    if (b.w<total+heading) heading=gap;
    if (heading>gap && !sv_ui_label(c->renderer,c->font,(SDL_FRect){b.x,b.y,heading,b.h},
            "Services",u->text_size,s,u->parchment,true)) return false;
    float shrink=(b.w-heading-gap)/total;
    SDL_FRect button={b.x+heading,b.y+gap,0,b.h-2*gap};
    for (int i=0;i<a->count;++i) {
        button.w=(width[i]+gap)*shrink-gap;
        if (!service_button(c,v,button,a->services[i],labels[i],SERVICE,true)) return false;
        button.x+=button.w+gap;
    }
    return true;
}

/* Lay out help from the right, omitting whole hints before shrinking the
 * service strip. */
static bool footer_hint(Canvas *c,SDL_FRect *bar,const char *key,const char *text,bool focus)
{
    const SvUiHelpStyle *keys=&c->theme->skills.ability_help;
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale,gap=u->gap*s;
    int kw,tw,h;
    if (!sv_font_measure(c->font,key,u->small_size,s,&kw,&h,false) ||
        !sv_font_measure(c->font,text,u->small_size,s,&tw,&h,false)) return false;
    float cap_w=kw+2*keys->key_padding*s;
    float width=cap_w+tw+3*gap;
    if (width>bar->w) return true;
    SDL_FRect b={bar->x+bar->w-width,bar->y,width,bar->h};
    bar->w-=width+gap;
    float cap_h=SDL_min(bar->h,(u->small_size+keys->key_padding)*s);
    SDL_FRect cap={b.x+gap,b.y+(b.h-cap_h)/2,cap_w,cap_h};
    SDL_FRect label={cap.x+cap.w+gap,b.y,tw+gap,b.h};
    return sv_ui_box(c->renderer,cap,focus?u->focus:keys->key_background,focus?u->focus:keys->key_border) &&
        sv_ui_label(c->renderer,c->font,cap,key,u->small_size,s,focus?u->brown:u->parchment,true) &&
        sv_ui_label(c->renderer,c->font,label,text,u->small_size,s,focus?u->focus:c->theme->ink,false);
}

static bool store_footer(Canvas *c,const SvAppView *v,SDL_FRect b)
{
    const SvStore *st=v->store;
    const SvStoreInput *in=v->store_input;
    const SvStoreUi *u=&c->theme->store;
    SvStoreActions a=sv_store_actions(st);
    float s=c->scale,gap=u->gap*s;
    bool root=in->stage==SV_STORE_ROOT;
    bool pack_focus=c->layout->pack && c->layout->pack->store_focus;
    const char *leave=root&&!pack_focus?(st->store_num==STORE_HOME || st->store_num==STORE_HOME_DUN?"Leave house":
        st->store_num==STORE_MATHOM_HOUSE?"Leave museum":st->store_num==STORE_CASINO?"Leave casino":
        a.stock?"Exit store":"Leave"):"Back";
    float h=SDL_min(u->action_height*s,b.h);
    SDL_FRect hints={b.x,b.y+(b.h-h)/2,b.w,h};
    hints.w-=u->pocket_width*s+gap;
    SDL_FRect exit={hints.x+hints.w+gap,hints.y,u->pocket_width*s,h};
    if (!shortcut(c,exit,pack_focus&&root?PACK_BACK:27,27,leave,true,false,0,LOCAL)) return false;
    if (st->stock_num && store_key_free(st,'c') && !footer_hint(c,&hints,"c","Paste to chat",false))
        return false;
    /* Reserve the trade shortcuts before fitting the optional navigation
     * hints. Focus follows the same BACT slots as Tab and the arrow keys. */
    bool book=in->index>=0 && in->index<st->stock_num && st->stock[in->index].tval==TV_BOOK;
    int slots[]={a.sell,a.examine,a.buy};
    const char *names[]={store_sell_label(st),book?"Browse":"Examine",store_buy_label(v)};
    for (int i=0;i<3 && !st->special;++i) {
        if (slots[i]<0 || !names[i]) continue;
        char key[]={(char)st->actions[slots[i]].letter,0};
        if (!footer_hint(c,&hints,key,names[i],!pack_focus && in->action_focus==slots[i])) return false;
    }
    float steal=(u->price_width+u->icon_width)*s;
    if (a.stock && a.count) {
        b.w=hints.w-gap-(a.steal>=0?steal+gap:0);
        if (!service_strip(c,v,&b,&a)) return false;
    }
    if (a.steal>=0) {
        SDL_FRect button={b.x,exit.y,steal,h};
        if (!service_button(c,v,button,a.steal,"Steal",DANGER,st->stock_num>0)) return false;
        b.x+=steal+gap;
    }
    if (st->special || (!a.stock && !a.count)) return true;
    hints.w-=b.x-hints.x;
    hints.x=b.x;
    bool choose=in->action_focus>=0 || !root || pack_focus;
    return footer_hint(c,&hints,choose?"Enter":"Tab",choose?"Choose":"Actions",false) &&
        footer_hint(c,&hints,"Arrows","Select",false);
}

static bool casino_panel(Canvas *c,const SvAppView *v,SDL_FRect b)
{
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale,gap=u->gap*s;
    SDL_FRect title={b.x+gap,b.y,b.w-2*gap,u->page_head*s};
    if (!sv_ui_label(c->renderer,c->font,title,"Game table",u->title_size,s,u->parchment,false)) return false;
    b.y+=title.h;
    b.h-=title.h+u->page_foot*s;
    if (!sv_ui_box(c->renderer,b,u->pack_bg,u->border)) return false;
    float scale=SDL_min(s,SDL_min(b.w/360,b.h/420));
    SDL_FRect dice={b.x+(b.w-360*scale)/2,b.y+b.h/2-195*scale,360*scale,195*scale};
    SDL_FRect line={b.x,b.y+b.h/2+gap,b.w,u->action_height*s};
    if (!store_dice(c,dice) || !sv_ui_label(c->renderer,c->font,line,"Welcome to the casino",
            u->title_size,s,u->parchment,true)) return false;
    line.y+=line.h;
    const char *message=v->store->special?"Casino games are not supported yet.":"Choose a game on the left.";
    if (!sv_ui_label(c->renderer,c->font,line,message,u->text_size,s,c->theme->ink,true)) return false;
    line.y+=line.h+gap;
    return sv_ui_label(c->renderer,c->font,line,"Use /wager to set your standard wager.",
        u->small_size,s,u->focus,true);
}
