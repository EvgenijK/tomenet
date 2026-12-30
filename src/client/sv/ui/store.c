#include "ui/store.h"
#include "ui/frame.h"
#include "ui/item-lists.h"
#include "ui/message-text.h"
#include "ui/cursor.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PACK_BACK = 400, STOCK = 512, ACTION = STOCK + SV_STORE_MAX };
typedef struct {
    SvNativeStore *layout;
    SvApp *app;
    SDL_Renderer *renderer;
    SvFont *font;
    const SvWidgetSettingsConfig *theme;
    SDL_FPoint mouse;
    float scale;
    bool enabled;
    float row_h;
    SvMessageText tooltip, detail;
} Canvas;

#include "ui/store-art.inc"
#include "ui/store-menu.h"

static SDL_Color colour(Canvas *c, int attr)
{
    SvMapColour value = sv_map_effects_colour(sv_app_map_effects(c->app),attr,0,0,SV_EFFECT_MAP);
    return (SDL_Color){value.r,value.g,value.b,255};
}

#include "ui/store-tiles.inc"

static SvMessageText display(const char *source)
{
    SvMessage msg = {.length=SDL_min(strlen(source),SV_MESSAGE_BYTES-1)};
    memcpy(msg.bytes,source,msg.length);
    return sv_message_text(&msg);
}

/* Wrap descriptions using the active display profile. */
static size_t line_end(Canvas *c, const char *text, float size, float width)
{
    char line[SV_MESSAGE_BYTES];
    size_t n = strlen(text);
    int w,h;
    if (!n || (sv_font_measure(c->font,text,size,c->scale,&w,&h,false) && w<=width)) return n;
    size_t low=1, high=n-1;
    while (low <= high) {
        size_t mid = (low+high)/2;
        memcpy(line,text,mid);
        line[mid] = 0;
        if (sv_font_measure(c->font,line,size,c->scale,&w,&h,false) && w <= width) low = mid+1;
        else high = mid-1;
    }
    if (high == n) return n;
    for (size_t j=high; j>0; --j) if (text[j]==' ') return j+1;
    return SDL_max(1,high);
}

static bool name_lines(Canvas *c, const SvMessageText *name, SDL_Color base, SDL_FRect b,
    float size, float line_height, int *measure)
{
    int lines=0;
    for (size_t start=0; start<name->length; ++lines) {
        size_t end = start+line_end(c,name->text+start,size,b.w);
        if (!measure) {
            SDL_FRect run={b.x,b.y+lines*line_height,b.w,line_height};
            for (size_t i=start; i<end;) {
                size_t j=i+1;
                while (j<end && name->colors[i]==name->colors[j]) ++j;
                char text[SV_MESSAGE_BYTES];
                memcpy(text,name->text+i,j-i);
                text[j-i]=0;
                int w,h;
                SDL_Color ink=name->colors[i]==1?base:colour(c,name->colors[i]);
                if (!sv_font_measure(c->font,text,size,c->scale,&w,&h,false) ||
                    !sv_ui_label(c->renderer,c->font,run,text,size,c->scale,ink,false)) return false;
                run.x+=w;
                run.w-=w;
                i=j;
            }
        }
        start=end;
    }
    if (measure) *measure=lines;
    return true;
}

static SvUiControl control(Canvas *c, int id, SDL_FRect box, bool enabled)
{
    SvUiControl item={id,box,c->enabled&&enabled};
    if (item.enabled && c->layout->count < SDL_arraysize(c->layout->controls))
        c->layout->controls[c->layout->count++]=item;
    return item;
}

static bool button(Canvas *c, int id, SDL_FRect b, const char *text, bool enabled,
    bool focused, const SvUiStyle *style, int attr)
{
    const SvStoreUi *ui=&c->theme->store;
    SDL_Color ink;
    const SvUiStyle *paint=focused||!enabled?&c->theme->button:style;
    if (!sv_ui_control_draw(c->renderer,control(c,id,b,enabled),paint,
            SDL_PointInRectFloat(&c->mouse,&b),focused,&ink)) return false;
    if (attr>0 && enabled) ink=colour(c,attr);
    b.x+=ui->gap*c->scale;
    b.w-=2*ui->gap*c->scale;
    size_t len=line_end(c,text,ui->small_size,b.w);
    if (len && len<strlen(text) && b.h>=2*ui->line_height*c->scale) {
        char first[SV_MESSAGE_BYTES];
        memcpy(first,text,len);first[len]=0;
        b.h/=2;
        if (!sv_ui_label(c->renderer,c->font,b,first,ui->small_size,c->scale,ink,true)) return false;
        b.y+=b.h;
        text+=len;
    }
    return sv_ui_label(c->renderer,c->font,b,text,ui->small_size,c->scale,ink,true);
}

/* c-util.c method 0 alternates thousands groups from the right. */
static bool money(Canvas *c, SDL_FRect b, const char *text, bool affordable, SDL_Color ink)
{
    float size=c->theme->store.text_size;
    if (!c->layout->colour_numbers || !*text || b.w<=0)
        return sv_ui_label_right(c->renderer,c->font,b,text,size,c->scale,ink);
    size_t i=strlen(text);
    while (i) {
        size_t end=i;
        bool digits=text[i-1]>='0' && text[i-1]<='9';
        while (i && (text[i-1]>='0' && text[i-1]<='9')==digits) --i;
        bool alternate=false;
        while (end>i) {
            size_t start=digits && end-i>3 ? end-3 : i;
            char token[96];
            if (end-start>=sizeof(token)) return false;
            memcpy(token,text+start,end-start);
            token[end-start]=0;
            SDL_Color group=digits?colour(c,affordable?(alternate?11:1):(alternate?2:8)):ink;
            int width,height;
            if (!sv_font_measure(c->font,token,size,c->scale,&width,&height,false) ||
                !sv_ui_label_right(c->renderer,c->font,b,token,size,c->scale,group)) return false;
            b.w-=width;
            alternate=!alternate;
            end=start;
        }
    }
    return true;
}

static SvMessageText row_name(const char *raw, int count)
{
    SvMessageText name=display(raw);
    if (count>1) {
        char prefix[24];
        size_t len=(size_t)snprintf(prefix,sizeof(prefix),"%d ",count);
        if (name.length>len && !strncmp(name.text,prefix,len)) {
            name.length-=len;
            memmove(name.text,name.text+len,name.length+1);
            memmove(name.colors,name.colors+len,name.length);
        }
    }
    return name;
}

/* Keep one physical row per wire slot. A long label can be read in full
 * without pushing the last letters below the bottom of the table. */
static bool row_text(Canvas *c, const SvMessageText *name, int attr, SDL_FRect b, bool selected)
{
    const SvStoreUi *u=&c->theme->store;
    SvFont *font=c->layout->serif?c->layout->serif:c->font;
    float size=u->text_size+1;
    int w,h;
    if (!name->length || b.w<=0) return true;
    if (!sv_font_measure(font,name->text,size,c->scale,&w,&h,false)) return false;
    bool clipped=w>b.w;
    if (clipped) {
        if (SDL_PointInRectFloat(&c->mouse,&b)) c->tooltip=*name;
        if (selected) c->detail=*name;
        b.w-=size*2*c->scale;
        if (!sv_ui_label(c->renderer,font,
            (SDL_FRect){b.x+b.w,b.y,size*2*c->scale,b.h},"...",size,c->scale,u->trim,false)) return false;
    }
    for (size_t i=0;i<name->length && b.w>0;) {
        size_t j=i+1;
        while (j<name->length && name->colors[i]==name->colors[j]) ++j;
        char run[SV_MESSAGE_BYTES];
        memcpy(run,name->text+i,j-i);
        run[j-i]=0;
        int code=name->colors[i]==1?attr:name->colors[i];
        SDL_Color ink=code==1?c->theme->ink:colour(c,code);
        if (!sv_font_measure(font,run,size,c->scale,&w,&h,false) ||
            !sv_ui_label(c->renderer,font,b,run,size,c->scale,ink,false)) return false;
        b.x+=w;
        b.w-=w;
        i=j;
    }
    return true;
}

static bool stock_list(Canvas *c, const SvAppView *v, SDL_FRect area, bool home)
{
    SvNativeStore *n=c->layout;
    const SvStore *store=v->store;
    const SvStoreInput *in=v->store_input;
    const SvStoreUi *u=&c->theme->store;
    SDL_Renderer *r=c->renderer;
    float s=c->scale, gap=u->gap*s, step=c->row_h, head=u->column_height*s;
    bool priced=!home && store->store_num!=STORE_MATHOM_HOUSE;
    float price=priced?u->price_width*s:0, weight=n->weights?u->weight_width*s:0;
    float key=u->key_width*s, count=u->count_width*s;
    float right=area.x+area.w-2*gap, px=right-price, wx=px-weight, qx=wx-count;
    float left=area.x+key+u->icon_width*s, name_width=qx-left-gap;
    n->body=(SDL_FRect){area.x,area.y+head,area.w,area.h-head};
    if (!sv_ui_fill(r,area,u->stock_bg) ||
        !sv_ui_fill(r,(SDL_FRect){area.x,area.y,area.w,head},u->parchment) ||
        !sv_ui_label(r,c->font,(SDL_FRect){left,area.y,name_width,head},home?"STORED ITEM":priced?"ITEM":"EXHIBIT",u->small_size,s,u->brown,false) ||
        !sv_ui_label_right(r,c->font,(SDL_FRect){qx,area.y,count,head},priced?"STOCK":"QUANTITY",u->small_size,s,u->brown) ||
        !sv_ui_label_right(r,c->font,(SDL_FRect){wx,area.y,weight,head},"WEIGHT",u->small_size,s,u->brown) ||
        !sv_ui_label_right(r,c->font,(SDL_FRect){px,area.y,price,head},"PRICE",u->small_size,s,u->brown)) return false;
    int rows=SDL_clamp(store->stock_num-in->top,0,SDL_min(26,in->page_size));
    if (!rows && !sv_ui_label(r,c->font,n->body,"No stock",u->text_size,s,c->theme->muted,true)) return false;
    for (int i=0;i<rows;++i) {
        int index=in->top+i;
        const SvStoreItem *item=&store->stock[index];
        bool sign=!home&&item->weight<0;
        SDL_FRect row={n->body.x,n->body.y+i*step,n->body.w,step};
        bool selected=index==in->index && in->action_focus<0 && !sign && item->present &&
            !sv_store_pack_picker(*v) && !(n->pack&&n->pack->store_focus);
        bool enabled=in->stage==SV_STORE_ROOT||in->stage==SV_STORE_STOCK;
        bool hover=c->enabled && enabled && SDL_PointInRectFloat(&c->mouse,&row);
        if (!sv_ui_fill(r,row,selected?u->selection:hover?u->hover:i%2?u->stock_alt:u->stock_bg) ||
            !sv_ui_fill(r,(SDL_FRect){row.x,row.y+row.h-s,row.w,s},u->rule) ||
            (selected && !sv_ui_outline(r,row,u->trim))) return false;
        if (control(c,STOCK+index,row,enabled&&item->present&&!sign).enabled) sv_cursor_interactive(r,row);
        SvMessageText name=row_name(item->present?item->name:"Receiving stock...",sign?0:item->number);
        SDL_FRect label={sign?row.x+gap:left,row.y,sign?row.w-2*gap:name_width,row.h};
        if (!row_text(c,&name,item->present?item->attr:2,label,selected)) return false;
        if (sign || !item->present) continue;
        char letter[2]={(char)('a'+i),0},num[32],lbs[32],value[32]="";
        snprintf(num,sizeof(num),"%d",item->number);
        snprintf(lbs,sizeof(lbs),"%d.%d",item->weight/10,abs(item->weight%10));
        if (item->price>=0) snprintf(value,sizeof(value),"%d",item->price);
        else if (item->price==-3) strcpy(value,"SOLD OUT");
        bool affordable=item->price>=0 && item->price<=v->hud.currency.carried;
        if ((selected && !store_icon(c,(SDL_FRect){row.x,row.y+step/6,step*2/3,step*2/3},
                STORE_ART_RIGHT,u->focus)) ||
            !sv_ui_label(r,c->font,(SDL_FRect){row.x+key/3,row.y,key*2/3,step},letter,u->text_size,s,u->trim,true) ||
            !item_icon(c,(SDL_FRect){row.x+key,row.y,u->icon_width*s,step},item->tval,item->sval,item->attr) ||
            !sv_ui_label_right(r,c->font,(SDL_FRect){qx,row.y,count,step},num,u->text_size,s,c->theme->ink) ||
            !sv_ui_label_right(r,c->font,(SDL_FRect){wx,row.y,weight,step},lbs,u->text_size,s,c->theme->muted) ||
            (priced && !money(c,(SDL_FRect){px,row.y,price,step},value,affordable,affordable?u->focus:u->danger)))
            return false;
    }
    return sv_ui_outline(r,area,u->border);
}

enum { LOCAL, SECONDARY, DANGER, SERVICE };

static bool shortcut(Canvas *c, SDL_FRect b, int id, int key, const char *label,
    bool enabled, bool focused, int icon, int kind)
{
    const SvStoreUi *u=&c->theme->store;
    const SvUiHelpStyle *keys=&c->theme->skills.ability_help;
    SDL_Renderer *r=c->renderer;
    float s=c->scale, gap=u->gap*s;
    SvUiControl item=control(c,id,b,enabled);
    bool hover=item.enabled&&SDL_PointInRectFloat(&c->mouse,&b);
    if (item.enabled) sv_cursor_interactive(r,b);
    bool bright=enabled && focused;
    SDL_Color ink=!enabled?c->theme->muted:bright?u->brown:kind==DANGER?u->danger:c->theme->ink;
    SDL_Color border=focused?u->focus:hover?u->trim:kind==DANGER?u->danger:u->border;
    if (bright) {
        if (!sv_ui_gradient_vertical(r,b,u->focus,hover?u->parchment:u->trim) ||
            !sv_ui_outline(r,b,u->focus)) return false;
        SDL_FRect inset={b.x+2*s,b.y+2*s,b.w-4*s,b.h-4*s};
        if (!sv_ui_outline(r,inset,u->border)) return false;
    } else if (kind!=LOCAL || hover) {
        SDL_Color bg=hover?u->hover:kind==DANGER?u->brown:kind==SERVICE?u->service_bg:u->stock_bg;
        if (!sv_ui_box(r,b,bg,border)) return false;
    }
    while (*label==' ') ++label;
    if (*label && *label==key && label[1]==')') label+=2;
    while (*label==' ') ++label;
    float size=kind==SECONDARY?u->text_size:u->small_size;
    float cap_h=SDL_min(keys->key_height*s,b.h-2*s);
    float cap_w=key?SDL_max(cap_h,(keys->key_size+2*keys->key_padding)*s):0;
    float glyph=icon?SDL_min(u->text_size*s,b.h-2*gap):0;
    int w,h;
    if (!sv_font_measure(c->font,label,size,s,&w,&h,false)) return false;
    if (key==27 || key==13) cap_w+=(key==13?2:1)*u->small_size*s;
    float available=b.w-2*gap-(key?cap_w+gap:0);
    if (glyph>0 && w+glyph+gap>available) glyph=0;
    if (glyph>0) available-=glyph+gap;
    if (w>available && size>u->small_size) {
        size=u->small_size;
        if (!sv_font_measure(c->font,label,size,s,&w,&h,false)) return false;
    }
    float x=b.x+gap+SDL_max(0,available-w)/2;
    if (glyph>0) {
        if (!store_icon(c,(SDL_FRect){x,b.y+(b.h-glyph)/2,glyph,glyph},icon,ink)) return false;
        x+=glyph+gap;
    }
    SDL_FRect text={x,b.y,SDL_min(w+1,available),b.h};
    if (w>available && b.h>=2*u->line_height*s) {
        size_t cut=line_end(c,label,size,text.w);
        char first[SV_MESSAGE_BYTES];
        memcpy(first,label,cut);
        first[cut]=0;
        text.h/=2;
        if (!sv_ui_label(r,c->font,text,first,size,s,ink,true)) return false;
        text.y+=text.h;
        label+=cut;
    }
    if (!sv_ui_label(r,c->font,text,label,size,s,ink,true)) return false;
    if (key) {
        SDL_FRect cap={x+text.w+gap,b.y+(b.h-cap_h)/2,cap_w,cap_h};
        char letter[]={(char)key,0};
        if (!sv_ui_box(r,cap,bright?u->parchment:keys->key_background,bright?u->brown:keys->key_border) ||
            !sv_ui_label(r,c->font,cap,key==27?"Esc":key==13?"Enter":letter,u->small_size,s,ink,true)) return false;
    }
    return true;
}

#include "ui/store-prompt.inc"
#include "ui/store-services.inc"
#include "ui/store-pack.inc"

static bool navigation(Canvas *c,const SvAppView *v,SDL_FRect bar)
{
    const SvStore *st=v->store;
    const SvStoreInput *in=v->store_input;
    const SvStoreUi *u=&c->theme->store;
    float s=c->scale, gap=u->gap*s;
    int pages=in->page_size?(st->stock_num+in->page_size-1)/in->page_size:0;
    if (pages>1) {
        float side=SDL_min(u->column_height*s,(bar.w-u->pocket_width*s)/(pages+2)-gap);
        SDL_FRect b={bar.x+bar.w-side,bar.y+(bar.h-side)/2,side,side};
        for (int i=pages;i>=-1;--i) {
            char label[4];
            int key;
            if (i==pages) { key=' '; strcpy(label,">"); }
            else if (i<0) { key=8; strcpy(label,"<"); }
            else {
                key=i==9?'0':'1'+i;
                snprintf(label,sizeof(label),"%d",i+1);
            }
            if (!button(c,key,b,label,true,i==in->top/in->page_size,&c->theme->button,0)) return false;
            b.x-=side+gap;
        }
        bar.w=b.x+side-bar.x-gap;
    }
    const char *hint=in->notice;
    bool picking=in->stage==SV_STORE_STOCK;
    char line[160];
    if (st->special) hint="Special activities are unavailable. Esc to leave.";
    else if (!*hint && picking) hint=in->prompt;
    else if (!*hint && sv_store_pack_picker(*v)) hint="Select an item on the right";
    if (!*hint && c->layout->pack && c->layout->pack->store_focus)
        hint="Left / Right  Change tab";
    if (!*hint && in->action_focus>=0) hint=has_stock_panel(st)?
        "Enter to confirm    Tab to return":"Enter to choose this service";
    if (!*hint && c->detail.length) hint=c->detail.text;
    if (!*hint && pages>1) {
        snprintf(line,sizeof(line),"Num 1-%d    %d-%d of %d",pages,in->top+1,
            SDL_min(st->stock_num,in->top+in->page_size),st->stock_num);
        hint=line;
    }
    if (!*hint && in->index>=0 && in->index<st->stock_num) {
        const SvStoreItem *item=&st->stock[in->index];
        SvStoreActions actions=sv_store_actions(st);
        if (item->tval==TV_BOOK && actions.examine>=0) hint="x  Browse book     X  Examine item";
        else if (item->price==-3) hint="Sold out";
        else if (item->price>v->hud.currency.carried && actions.buy>=0) {
            snprintf(line,sizeof(line),"Need %lld Au more",(long long)item->price-v->hud.currency.carried);
            hint=line;
        } else if (actions.buy>=0 && st->store_num!=STORE_MATHOM_HOUSE &&
                   st->store_num!=STORE_HOME && st->store_num!=STORE_HOME_DUN && item->price>=0) {
            char price[32];
            snprintf(price,sizeof(price),"%d Au each",item->price);
            return sv_ui_label_right(c->renderer,c->font,bar,price,u->text_size,s,u->focus);
        }
    }
    if (!*hint && !has_stock_panel(st) && sv_store_actions(st).count)
        hint="Select a service or use its shortcut";
    if (!*hint) return true;
    float size=u->small_size;
    size_t cut=line_end(c,hint,size,bar.w);
    if (cut<strlen(hint)) {
        char first[SV_MESSAGE_BYTES];
        memcpy(first,hint,cut);
        first[cut]=0;
        bar.h/=2;
        if (!sv_ui_label(c->renderer,c->font,bar,first,size,s,u->parchment,false)) return false;
        bar.y+=bar.h;
        hint+=cut;
    }
    return sv_ui_label(c->renderer,c->font,bar,hint,size,s,picking?u->focus:u->parchment,false);
}

static bool header(Canvas *c,const SvAppView *v,SDL_FRect b,bool home)
{
    const SvStore *st=v->store;
    const SvStoreUi *u=&c->theme->store;
    SDL_Renderer *r=c->renderer;
    float s=c->scale, gap=u->gap*s, crest=u->crest_size*s, side=u->close_size*s;
    float center=b.y+b.h/2;
    bool below=sv_hud_has(&v->hud,SV_HUD_DEPTH) && v->hud.depth.z!=0;
    float vista_w=SDL_min(u->vista_width*s,b.w*.46f);
    vista_w=SDL_min(vista_w,SDL_max(0,b.w-2*(u->inset*s+side+2*u->pocket_width*s+gap*5)));
    SDL_FRect vista={b.x+(b.w-vista_w)/2,center-vista_w/20,vista_w,vista_w/10};
    SDL_FRect seal={b.x+u->inset*s,center-crest/2,crest,crest};
    SDL_FRect close={b.x+b.w-u->inset*s-side,center-side/2,side,side};
    bool hover=control(c,27,close,true).enabled && SDL_PointInRectFloat(&c->mouse,&close);
    if (c->enabled) sv_cursor_interactive(r,close);
    SDL_FRect cross={close.x+side/4,close.y+side/4,side/2,side/2};
    if (!sv_ui_gradient_vertical(r,b,u->brown,u->cover) ||
        !store_vista(c,vista,below) || !store_crest(c,seal,st->store_num) ||
        !sv_ui_box(r,close,hover?u->corner:u->cover,hover?u->focus:u->border) ||
        !store_icon(c,cross,STORE_ART_CLOSE,u->focus) ||
        !sv_ui_fill(r,(SDL_FRect){b.x,b.y+b.h-s,b.w,s},u->border)) return false;
    SvMessageText name=display(st->name[0]?st->name:home?"Home":"Store");
    SvMessageText owner=display(st->owner);
    char *race=strchr(owner.text,'(');
    if (race && race>owner.text && race[-1]!=' ' && owner.length+1<sizeof(owner.text)) {
        memmove(race+1,race,strlen(race)+1);
        *race=' ';
    }
    float left=seal.x+seal.w+2*gap;
    SDL_FRect title={left,b.y+gap,b.x+b.w*.34f-left,b.h/2};
    SvFont *serif=c->layout->serif?c->layout->serif:c->font;
    int w,h;
    if (!sv_font_measure(serif,name.text,u->title_size,s,&w,&h,false)) return false;
    float size=w>title.w?SDL_max(u->text_size,u->title_size*title.w/w):u->title_size;
    if (!*owner.text) title.y=center-title.h/2;
    if (!sv_ui_label(r,serif,title,name.text,size,s,u->focus,false)) return false;
    SDL_FRect subtitle={left,title.y+title.h,title.w,u->line_height*s};
    if (!sv_ui_label(r,c->font,subtitle,owner.text,u->small_size,s,u->parchment,false)) return false;
    char wallet[48]="--",limit[48]="";
    const char *caption="";
    if (sv_hud_has(&v->hud,SV_HUD_CURRENCY)) snprintf(wallet,sizeof(wallet),"%d Au",v->hud.currency.carried);
    if (home && st->max_cost>0) {
        caption="Storage";
        snprintf(limit,sizeof(limit),"%d / %d",st->stock_num,st->max_cost);
    } else if (st->store_num==STORE_MERCHANTS_GUILD && v->hud.currency.bank) {
        caption="Bank balance";
        snprintf(limit,sizeof(limit),"%d Au",v->hud.currency.bank);
    } else if (sell_slot(st)>=0 && st->max_cost>0 && st->store_num!=STORE_MATHOM_HOUSE) {
        caption="Max payout per item";
        snprintf(limit,sizeof(limit),"%d Au",st->max_cost);
    }
    float pocket=u->pocket_width*s;
    SDL_FRect label={close.x-3*gap-pocket,center-u->row_height*s,pocket,u->row_height*s};
    SDL_FRect amount={label.x,center,pocket,label.h};
    if (!sv_ui_label_right(r,serif,label,"Your gold",u->text_size,s,u->parchment) ||
        !money(c,amount,wallet,true,u->focus) ||
        !sv_font_measure(c->font,wallet,u->text_size,s,&w,&h,false)) return false;
    float coin=u->text_size*s;
    if (pocket>w+coin+gap && !store_icon(c,(SDL_FRect){amount.x+pocket-w-coin-gap,
            center+(amount.h-coin)/2,coin,coin},STORE_ART_COIN,u->focus)) return false;
    if (*limit) {
        if (!sv_ui_fill(r,(SDL_FRect){label.x-gap,label.y,s,label.h*2},u->border)) return false;
        label.x-=pocket+3*gap;
        amount.x=label.x;
        if (!sv_ui_label_right(r,serif,label,caption,u->text_size,s,u->parchment) ||
            !money(c,amount,limit,true,u->focus)) return false;
    }
    return true;
}

static bool spread(Canvas *c,SDL_FRect page,bool stock,bool active)
{
    const SvStoreUi *u=&c->theme->store;
    SDL_Renderer *r=c->renderer;
    float s=c->scale;
    SDL_FRect inside={page.x+4*s,page.y+4*s,page.w-8*s,page.h-8*s};
    SDL_Color edge=active?u->focus:u->border;
    return sv_ui_box(r,page,active?u->trim:u->brown,edge) &&
        sv_ui_gradient_horizontal(r,inside,stock?u->shop:u->pack,stock?u->service_bg:u->corner) &&
        sv_ui_outline(r,inside,active?u->brown:u->border);
}

static bool tooltip(Canvas *c,SDL_FRect panel)
{
    const SvStoreUi *u=&c->theme->store;
    const SvMessageText *text=&c->tooltip;
    float s=c->scale, gap=u->gap*s, line=u->line_height*s;
    SDL_FRect box={.w=panel.w/2-2*gap};
    int lines;
    name_lines(c,text,colour(c,1),box,u->small_size,line,&lines);
    box.w+=2*gap; box.h=lines*line+2*gap;
    box.x=SDL_clamp(c->mouse.x-box.w/2,panel.x,panel.x+panel.w-box.w);
    box.y=c->mouse.y+line;
    if (box.y+box.h>panel.y+panel.h) box.y=c->mouse.y-line-box.h;
    if (!sv_ui_box(c->renderer,box,u->cover,u->trim)) return false;
    box.x+=gap; box.y+=gap; box.w-=2*gap;
    return name_lines(c,text,colour(c,1),box,u->small_size,line,NULL);
}

static bool draw(Canvas *c, SvAppView *v, SDL_FRect screen, bool child)
{
    const SvStore *st=v->store;
    const SvStoreInput *in=v->store_input;
    const SvStoreUi *u=&c->theme->store;
    SvNativeStore *n=c->layout;
    bool home=st->store_num==STORE_HOME || st->store_num==STORE_HOME_DUN;
    bool modal=in->stage==SV_STORE_QUANTITY || in->stage==SV_STORE_DONATE || in->stage==SV_STORE_OFFER;
    bool active=!v->paused&&!v->request.pending&&!v->temporary.document_open&&!in->pending&&!v->store_chat;
    bool picking=sv_store_pack_picker(*v);
    c->enabled=active&&!modal&&!child;
    float s=c->scale, gap=u->gap*s, inset=u->inset*s, pad=u->page_inset*s;
    float width=SDL_min(u->width*s,screen.w-2*u->margin*s);
    float height=SDL_min(u->height*s,screen.h-2*u->margin*s);
    SDL_FRect panel={(screen.w-width)/2,(screen.h-height)/2,width,height};
    if (n->generation!=v->generation || n->sequence!=st->sequence || n->stage!=in->stage ||
        n->revision!=v->store_revision || child || modal) n->click_id=0;
    n->count=0; n->bounds=panel;
    n->generation=v->generation; n->sequence=st->sequence; n->revision=v->store_revision;
    n->index=in->index; n->stage=in->stage; n->chat=v->store_chat; n->top=in->top;
    n->body=(SDL_FRect){0};
    SDL_FRect top={panel.x+gap,panel.y+gap,width-2*gap,u->header_height*s-gap};
    SDL_FRect footer={panel.x+inset,panel.y+height-u->footer_height*s,width-2*inset,u->footer_height*s-gap};
    float y=top.y+top.h+gap, page_h=footer.y-y-gap;
    float first=SDL_floorf((footer.w-gap)*u->shop_percent/100);
    SDL_FRect left={footer.x,y,first,page_h};
    SDL_FRect right={left.x+left.w+gap,y,footer.w-first-gap,page_h};
    SDL_FRect rim={top.x,top.y,top.w,height-2*gap};
    bool pack_active=picking || in->flow==SV_STORE_FLOW_SELL ||
        (in->stage==SV_STORE_ROOT && n->pack && n->pack->store_focus);
    if (!sv_ui_fill(c->renderer,screen,c->theme->dialogs.backdrop) ||
        !sv_ui_box(c->renderer,panel,u->cover,u->trim) ||
        !header(c,v,top,home) || !sv_ui_outline(c->renderer,rim,u->border) ||
        !sv_ui_fill(c->renderer,(SDL_FRect){rim.x,footer.y,rim.w,s},u->border) ||
        !spread(c,left,true,!pack_active) || !spread(c,right,false,pack_active)) return false;
    float head=u->page_head*s, foot=u->page_foot*s;
    SDL_FRect title={left.x+pad,y,left.w-2*pad,head};
    SDL_FRect table={title.x,y+head,title.w,page_h-head-foot};
    SDL_FRect bar={title.x,table.y+table.h,title.w,foot};
    /* Reserve the same 26 rows even for short pages and small-map visits.
     * Both lists use identical fractional edges at non-integer scale. */
    c->row_h=SDL_min(u->row_height*s,(table.h-u->column_height*s)/26);
    bool interactive=c->enabled;
    c->enabled=interactive&&!picking;
    if (!stock_heading(c,v,title) ||
        !(has_stock_panel(st)?stock_list(c,v,table,home):service_list(c,v,table)) ||
        !navigation(c,v,bar) || !store_footer(c,v,footer)) return false;
    c->enabled=interactive;
    c->detail.length=0;
    title.x=table.x=bar.x=right.x+pad;
    title.w=table.w=bar.w=right.w-2*pad;
    title.y+=2*gap; title.h-=2*gap;
    if (st->store_num==STORE_CASINO && !picking && !(n->pack&&n->pack->store_focus)) {
        if (!casino_panel(c,v,(SDL_FRect){table.x,title.y,table.w,bar.y+bar.h-title.y-gap})) return false;
    } else if (!store_pack(c,v,title,table,bar)) return false;
    for (int i=0;i<7;++i) {
        float x=right.x-2*gap, r_y=table.y+u->column_height*s+i*table.h/7;
        for (int j=0;j<2;++j) {
            SDL_FRect ring={x,r_y+j*2*gap,3*gap,gap};
            if (!sv_ui_gradient_vertical(c->renderer,ring,u->focus,u->corner)) return false;
        }
    }
    if (modal) {
        c->enabled=active;
        /* Keep the shared dialog typography as legible as the item rows. */
        c->scale*= (float)u->text_size/c->theme->dialogs.body_size;
        if (!prompt(c,v,screen)) return false;
    } else if (interactive && c->tooltip.length && !tooltip(c,panel)) return false;
    n->valid=c->enabled;
    return true;
}

bool sv_native_store_draw(SvNativeStore *n, SvApp *app, SvAppView v, SDL_Renderer *r, SvFont *font,
    float scale, bool child, const SvWidgetSettingsConfig *theme)
{
    if (!v.temporary.store_open || !v.store || !v.store_input || (!v.store->special && !v.store_input->page_size)) {
        n->valid=false;
        return true;
    }
    int w,h;
    SDL_BlendMode blend;
    if (!SDL_GetCurrentRenderOutputSize(r,&w,&h) || !SDL_GetRenderDrawBlendMode(r,&blend) ||
        !SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND)) return false;
    const SvStoreUi *ui=&theme->store;
    float min_height=sv_store_min_height(ui);
    scale=SDL_min(scale,SDL_min((float)w/(ui->min_width+2*ui->margin),h/(min_height+2*ui->margin)));
    if (scale<=0) {
        n->valid=false;
        return SDL_SetRenderDrawBlendMode(r,blend);
    }
    SDL_FRect safe={0,0,w,h};
    SDL_FPoint mouse={-1,-1};
    SDL_Window *window=SDL_GetRenderWindow(r);
    if (window && window==SDL_GetMouseFocus()) {
        SDL_GetMouseState(&mouse.x,&mouse.y);
        float density=SDL_GetWindowPixelDensity(window);
        mouse.x*=density;mouse.y*=density;
    }
    Canvas c={.layout=n,.app=app,.renderer=r,.font=font,.theme=theme,.mouse=mouse,.scale=scale};
    bool ok=draw(&c,&v,safe,child);
    return SDL_SetRenderDrawBlendMode(r,blend)&&ok;
}

SvResult sv_native_store_pointer(SvNativeStore *n, SvApp *app, SvAppView v,
    SDL_Renderer *r, const SDL_Event *event)
{
    if (!n->valid || !v.store || !v.store_input || n->generation!=v.generation ||
        n->sequence!=v.store->sequence || n->revision!=v.store_revision || n->chat!=v.store_chat ||
        n->top!=v.store_input->top || n->stage!=v.store_stage) return SV_WAITING;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    if (event->type!=SDL_EVENT_MOUSE_BUTTON_DOWN) return SV_WAITING;
    bool menu=event->button.button==SDL_BUTTON_RIGHT;
    if (!menu && event->button.button!=SDL_BUTTON_LEFT) return SV_WAITING;
    SDL_FPoint p={event->button.x*density,event->button.y*density};
    const SvUiControl *hit=sv_ui_control_at(n->controls,n->count,p);
    int id=hit?hit->id:27;
    /* SDL counts neighbouring clicks too. Only trade on the second click
     * of the same row, still displaying the same revision. */
    uint64_t revision=id>=PACK_SLOT?n->pack_revision:n->revision;
    bool twice=!menu && event->button.clicks==2 && n->click_id==id && n->click_revision==revision;
    n->click_id=0;
    if (!hit && SDL_PointInRectFloat(&p,&n->bounds)) return SV_WAITING;
    bool row=id>=PACK_SLOT || (id>=STOCK && id<ACTION);
    if (menu && (!row || v.store_stage!=SV_STORE_ROOT)) return SV_WAITING;
    if (row && !menu && event->button.clicks==1 && v.store_stage==SV_STORE_ROOT) {
        n->click_id=id;
        n->click_revision=revision;
    }
    if (id==PACK_BACK && n->pack) {
        sv_item_lists_open(n->pack,SV_ITEM_LIST_CLOSED);
        return SV_OK;
    }
    if (id>=PACK_TAB) return pack_pointer(n,app,v,id,p,menu,twice);
    if (v.store_stage==SV_STORE_ROOT && n->pack) n->pack->store_focus=false;
    if (id>=ACTION) return sv_app_store_action(app,v.generation,n->revision,id-ACTION);
    if (id>=STOCK) {
        int index=id-STOCK;
        SvResult result=sv_app_store_choose(app,v.generation,n->revision,index);
        if (result!=SV_OK || v.store_stage!=SV_STORE_ROOT) return result;
        if (menu && n->pack) {
            n->pack->menu=(SvItemActionMenu){.open=true,.stock=true,.slot=index,
                .anchor=p,.store_revision=n->revision};
        } else if (twice && store_can_buy(&v,index)) {
            return store_stock_command(app,&v,index,sv_store_actions(v.store).buy);
        }
        return result;
    }
    if (sv_store_pack_picker(v)) {
        unsigned char key=(unsigned char)id;
        return sv_app_physical(app,v.generation,&key,1);
    }
    return sv_app_store_key(app,v.generation,n->revision,id);
}
