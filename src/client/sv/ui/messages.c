#include "ui/messages.h"
#include "ui/cursor.h"
#include "input/text-field.h"
#include "messages/colours.h"
#include "login/ui/scale.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <limits.h>

/* The presentation owns copied view state and glyph rasters, never delivery.
 * Source byte IDs use the selected font's actual encoded profile, including
 * PCF high bytes; shell UTF-8/ASCII substitution is not a message decoder. */
typedef struct{unsigned char glyph[SV_MESSAGE_BYTES],colour[SV_MESSAGE_BYTES];size_t count;} MessageVisual;
typedef struct{uint64_t id;size_t offset;unsigned char initial;bool marked;MessageVisual value;} MessageProjection;
typedef struct {SDL_Texture *texture;uint32_t rgb;unsigned char glyph;int width,height;} MessageGlyph;
struct SvMessagesUi {
    const SvMessagesUiConfig *ui;
    SvMessagesLayout layout;
    SvRecall recall;
    SvTextField editor;
    uint64_t entered_ns,generation,panel_revision,panel_anchor,query_epoch,unread_revision;
    size_t unread,query_scroll,query_prefix;
    bool goto_query,input_suspended,scroll_drag;
    float scroll_grab;
    float query_text_x;
    unsigned char paired_keypad_text;
    char hint[128];
    char feedback[160];
    SvRecallQuery applied;
    SvFont *font;
    SDL_Renderer *renderer;
    MessageGlyph glyphs[1024];
    SvMapEffects *effects;
    int cell_width,cell_height,panel_cell_width,panel_cell_height;
    float scale;
    float pointer_x, pointer_y;
    MessageProjection projections[256];
    size_t next_projection;
    uint64_t target_text_revision,target_caption_revision;
    bool target_description_visible;
    char target_caption[SV_MESSAGE_BYTES],target_notice[160];
};
static bool hit(SDL_FRect r,float x,float y)
{return r.w>0&&r.h>0&&x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;}
static bool hovered(const SvMessagesUi *u, SDL_FRect bounds)
{
    return !u->layout.suspended && hit(bounds,u->pointer_x,u->pointer_y);
}
/* Backend keyboard clocks can lag SDL_GetTicksNS after an idle scene. Queue
 * ownership, rather than those timestamps, separates history and query input.
 * Pump first so a physically held key remains a repeat after the boundary. */
static void input_boundary(SvMessagesUi *u)
{
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_KEY_DOWN,SDL_EVENT_KEY_UP);
    SDL_FlushEvents(SDL_EVENT_TEXT_EDITING,SDL_EVENT_TEXT_INPUT);
    u->entered_ns=SDL_GetTicksNS();u->paired_keypad_text=0;u->scroll_drag=false;
}
static bool label(SvMessagesUi *u,const char *text,float x,float y,float size,SDL_Color c)
{
    if(!*text)return true;
    SDL_Surface *s=sv_font_render_surface(u->font,text,size,u->scale,c,false);
    if(!s)return false;
    SDL_Texture *t=SDL_CreateTextureFromSurface(u->renderer,s);
    SDL_FRect d={x,y,s->w,s->h};SDL_DestroySurface(s);
    bool ok=t&&SDL_RenderTexture(u->renderer,t,NULL,&d);if(t)SDL_DestroyTexture(t);return ok;
}
void sv_messages_ui_reset(SvMessagesUi *u)
{
    if(!u)return;
    for(size_t i=0;i<SDL_arraysize(u->glyphs);++i){if(u->glyphs[i].texture)SDL_DestroyTexture(u->glyphs[i].texture);u->glyphs[i].texture=NULL;}
    u->font=NULL;u->scroll_drag=false;
}
SvMessagesUi *sv_messages_ui_create(const SvMessagesUiConfig *ui)
{
    SvMessagesUi *u=calloc(1,sizeof(*u));
    if(u)u->ui=ui;
    return u;
}
void sv_messages_ui_destroy(SvMessagesUi *u){if(u){sv_messages_ui_reset(u);free(u);}}
bool sv_messages_ui_open(const SvMessagesUi *u){return u&&u->recall.open;}
bool sv_messages_ui_editing(const SvMessagesUi *u){return u&&u->recall.open&&(u->recall.query!=SV_RECALL_QUERY_NONE||u->goto_query);}
const SvMessagesLayout *sv_messages_ui_layout(const SvMessagesUi *u){return u?&u->layout:NULL;}
const SvRecall *sv_messages_ui_recall(const SvMessagesUi *u){return u?&u->recall:NULL;}
static bool suspended(SvAppView v)
{return v.paused||v.request.pending||v.direction.active||v.direction.ready||v.target_interaction.active||v.quantity_active||v.temporary.store_open||v.temporary.document_open||v.temporary.sell_pending;}
static bool prepare(SvMessagesUi *u,SvApp *app,SDL_Renderer *r,SvFont *font,float scale)
{
    SvFontMetrics m;if(!sv_font_metrics(font,&m))return false;
    int size=u->ui->history.text_size,feed_size=u->ui->feed.text_size;
    int w=SDL_max(1,(int)SDL_roundf(m.width*scale*size/18.f));
    int h=SDL_max(1,(int)SDL_roundf(m.height*scale*size/18.f));
    if(u->font!=font||u->renderer!=r||u->cell_width!=w||u->cell_height!=h)sv_messages_ui_reset(u);
    u->font=font;u->renderer=r;u->cell_width=w;u->cell_height=h;u->scale=scale;u->effects=sv_app_map_effects(app);
    u->panel_cell_width=SDL_max(1,(int)SDL_roundf(m.width*scale*feed_size/18.f));
    u->panel_cell_height=SDL_max(1,(int)SDL_roundf(m.height*scale*feed_size/18.f));
    return true;
}
static const MessageVisual *visual(SvMessagesUi *u,const char *raw,bool marked,unsigned char initial_colour,uint64_t id,size_t offset)
{
    for(size_t i=0;i<SDL_arraysize(u->projections);++i){MessageProjection *p=&u->projections[i];
        if(p->id==id&&p->offset==offset&&p->marked==marked&&p->initial==initial_colour)return &p->value;}
    MessageProjection *projection=&u->projections[u->next_projection++%SDL_arraysize(u->projections)];
    *projection=(MessageProjection){.id=id,.offset=offset,.marked=marked,.initial=initial_colour};
    MessageVisual out={0};unsigned char colour=initial_colour,first=initial_colour,previous=initial_colour;bool initial=true;
    for(size_t i=0;raw[i]&&i<SV_MESSAGE_BYTES-1;++i){unsigned char c=(unsigned char)raw[i];
        if(c>=252&&c<=254)continue;
        if(c==255){c=(unsigned char)raw[++i];if(!c)break;
            if(c==255)c='{';
            else if(c=='-'){previous=colour;colour=first;continue;}
            else if(c=='.'){unsigned char old=colour;colour=previous;previous=old;continue;}
            else if(c=='%')continue;
            else {int a=sv_message_colour(c);if(a>=0){previous=colour;colour=(unsigned char)a;if(initial)first=colour;continue;}}}
        initial=false;out.glyph[out.count]=c;out.colour[out.count++]=marked?59:colour;
    }projection->value=out;return &projection->value;
}
static bool glyph_run(SvMessagesUi *u,const MessageVisual *v,size_t begin,size_t end,float x,float y,int width,int height)
{
    for(size_t i=begin;i<end;++i){unsigned a=v->colour[i],g=v->glyph[i];
        SvMapColour colour=sv_map_effects_colour(u->effects,(unsigned char)a,(int)i,0,SV_EFFECT_MESSAGE);
        uint32_t rgb=(uint32_t)colour.r<<16|(uint32_t)colour.g<<8|colour.b;
        size_t at=((rgb*2654435761u)^(g*131u)^(width*31u)^(height*97u))%SDL_arraysize(u->glyphs);
        MessageGlyph *cached=&u->glyphs[at];
        if(!cached->texture||cached->glyph!=g||cached->rgb!=rgb||cached->width!=width||cached->height!=height){
            SDL_Surface *s=sv_font_render_glyph(u->font,g,width,height,(SDL_Color){colour.r,colour.g,colour.b,255},NULL);
            if(!s)return false;
            SDL_Texture *replacement=SDL_CreateTextureFromSurface(u->renderer,s);SDL_DestroySurface(s);if(!replacement)return false;
            if(cached->texture)SDL_DestroyTexture(cached->texture);*cached=(MessageGlyph){replacement,rgb,(unsigned char)g,width,height};
        }
        SDL_FRect d={x,y,width,height};if(!SDL_RenderTexture(u->renderer,cached->texture,NULL,&d))return false;x+=width;
    }return true;
}
static bool glyph_line(SvMessagesUi *u,const MessageVisual *v,size_t begin,size_t end,float x,float y)
{return glyph_run(u,v,begin,end,x,y,u->cell_width,u->cell_height);}
static bool draw_message_input(SvMessagesUi *u, SDL_FRect bar, const SvMessageInputView *input)
{
    const int width = u->panel_cell_width, height = u->panel_cell_height;
    const float inset = u->ui->topline.inset*u->scale;
    const float x = bar.x + inset, y = bar.y + (bar.h - height)/2;
    MessageVisual prompt = {.glyph = {':'}, .colour = {11}};
    if (!glyph_run(u, &prompt, 0, 1, x, y, width, height)) return false;
    int columns = (int)((bar.w - 2*inset)/width) - 2;
    if (columns < 1) return true;

    MessageVisual draft;
    memcpy(draft.glyph, input->text, input->length);
    memset(draft.colour, 1, input->length);
    size_t first = input->cursor < (size_t)columns ? 0 : input->cursor - columns + 1;
    size_t end = SDL_min(input->length, first + columns);
    float start = x + 2*width;
    SDL_FRect caret = {start + (input->cursor - first)*width, y + height,
        width, SDL_max(1, u->scale)};
    return glyph_run(u, &draft, first, end, start, y, width, height) &&
        sv_ui_fill(u->renderer, caret, u->ui->topline.caret);
}
/* Feedback contains the player's encoded query, not UTF-8 or colour tokens. */
static bool query_feedback(SvMessagesUi *u)
{
    SDL_FRect box=u->layout.query;size_t length=strlen(u->feedback);
    float inset=u->ui->history.field_inset*u->scale/2;
    size_t columns=SDL_max(1,(int)((box.w-2*inset)/u->cell_width));
    MessageVisual text={0};text.count=SDL_min(length,columns);
    for(size_t i=0;i<text.count;++i){text.glyph[i]=(unsigned char)u->feedback[i];text.colour[i]=1;}
    if(length>text.count&&text.count>=3)for(size_t i=text.count-3;i<text.count;++i)text.glyph[i]='.';
    SDL_Rect clip={(int)box.x,(int)box.y,(int)box.w,(int)box.h};
    bool ok=SDL_SetRenderClipRect(u->renderer,&clip)&&glyph_line(u,&text,0,text.count,box.x+inset,box.y+(box.h-u->cell_height)/2);
    SDL_SetRenderClipRect(u->renderer,NULL);return ok;
}
static void panel_sync(SvMessagesUi *u,const SvMessageHistory *h)
{
    if(u->panel_revision==sv_message_history_revision(h))return;
    size_t n=sv_message_history_count(h,u->layout.panel_kind);
    if(u->layout.panel_age&&u->panel_anchor){bool found=false;for(size_t a=0;a<n;++a){SvHistoryMessage m;
        if(sv_message_history_read(h,u->layout.panel_kind,a,&m)==SV_OK&&m.id==u->panel_anchor){u->layout.panel_age=a;found=true;break;}}
        if(!found){u->layout.panel_age=n?n-1:0;SDL_strlcpy(u->hint,"Older messages were removed",sizeof(u->hint));}}
    if(u->layout.panel_age>=n)u->layout.panel_age=n?n-1:0;
    SvHistoryMessage m;u->panel_anchor=sv_message_history_read(h,u->layout.panel_kind,u->layout.panel_age,&m)==SV_OK?m.id:0;
    u->panel_revision=sv_message_history_revision(h);
}
static bool history_label(SvMessagesUi *,const char *,SDL_FRect,float,SDL_Color,bool);
static bool history_tracked_label(SvMessagesUi *,const char *,SDL_FRect,float,SDL_Color,bool,float);
static const char *mode_name(SvMessageKind kind)
{
    static const char *names[]={"ALL","CHAT","NO CHAT","CHAT + IMPORTANT"};
    return names[kind];
}
static bool header_glow(SvMessagesUi *u, SDL_FRect header, SDL_Color glow, float height)
{
    for(int y=0;y<height&&y*u->scale<header.h;++y){
        SDL_Color tint=glow;
        tint.a=(Uint8)(glow.a*(1-(float)y/height));
        SDL_FRect strip={header.x,header.y+y*u->scale,header.w,SDL_min(u->scale,header.h-y*u->scale)};
        if(!sv_ui_fill(u->renderer,strip,tint))return false;
    }
    return true;
}
static bool mode_tab(SvMessagesUi *u,SDL_FRect box,SvMessageKind kind,bool selected,bool compact)
{
    if(box.w<1||box.h<1)return true;
    const SvMessageTabsUi *modes=compact?&u->ui->feed.modes:&u->ui->history.modes;
    SvUiPaint paint=selected?modes->selected:hovered(u,box)?modes->tab.hover:modes->tab.normal;
    float s=u->scale;
    if(!compact&&selected){
        SDL_Color start=paint.background,end=u->ui->history.selected_tab_end;
        for(int y=0;y<(int)SDL_ceilf(box.h);++y){float t=SDL_min(1,y/SDL_max(1,box.h-1));
            SDL_Color c={(Uint8)(start.r+(end.r-start.r)*t),(Uint8)(start.g+(end.g-start.g)*t),
                (Uint8)(start.b+(end.b-start.b)*t),(Uint8)(start.a+(end.a-start.a)*t)};
            if(!sv_ui_fill(u->renderer,(SDL_FRect){box.x,box.y+y,box.w,1},c))return false;}
    }else if(!sv_ui_fill(u->renderer,box,paint.background))return false;
    if(compact){if(!sv_ui_outline(u->renderer,box,paint.border))return false;}
    else if(!sv_ui_fill(u->renderer,(SDL_FRect){box.x,box.y,s,box.h},paint.border))return false;
    float underline=SDL_min(box.h,modes->underline_height*s);
    if(selected&&!sv_ui_fill(u->renderer,(SDL_FRect){box.x,box.y+box.h-underline,box.w,underline},u->ui->accent))return false;
    if(compact)return history_label(u,mode_name(kind),box,modes->text_size,paint.text,true);
    return history_tracked_label(u,kind==SV_MESSAGES_ALL?"ALL MESSAGES":mode_name(kind),box,
        modes->text_size,paint.text,true,u->ui->history.mode_tracking/100.f);
}
static bool draw_panel(SvMessagesUi *u,const SvMessageHistory *h,const SvHudChromeUi *chrome)
{
    SDL_FRect b=u->layout.panel;if(b.w<1||b.h<1)return true;float s=u->scale;
    const SvMessageFeedUi *ui=&u->ui->feed;
    if(!SDL_SetRenderDrawBlendMode(u->renderer,SDL_BLENDMODE_BLEND)||!sv_hud_widget_surface(u->renderer,b,s,chrome))return false;
    SDL_FRect head={b.x+s,b.y+s,b.w-2*s,SDL_min(ui->header_height*s,SDL_max(0,b.h-2*s))};
    if(!sv_ui_fill(u->renderer,head,ui->header)||!header_glow(u,head,ui->header_glow,ui->glow_height)||
       !sv_ui_fill(u->renderer,(SDL_FRect){head.x,head.y+head.h-s,head.w,s},u->ui->rule))return false;
    float widths=0;for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)widths+=ui->modes.widths[i];
    float gap=ui->tab_gap*s, right_inset=ui->tab_inset*s;
    int title_width,title_height;
    if(!sv_font_measure(u->font,"MESSAGES",ui->title_size,s,&title_width,&title_height,false))return false;
    float available=SDL_max(0,head.w-right_inset-(ui->title_inset+ui->title_gap)*s-
        (SV_MESSAGES_KIND_COUNT-1)*gap-SDL_min(title_width,head.w/3));
    float tab_scale=SDL_min(s,available/widths);
    float x=head.x+head.w-right_inset-(SV_MESSAGES_KIND_COUNT-1)*gap-widths*tab_scale;
    u->layout.panel_title=(SDL_FRect){b.x,b.y,SDL_max(0,x-b.x),SDL_min(b.h,head.h+2*s)};
    SDL_FRect title={head.x+ui->title_inset*s,head.y,SDL_max(1,x-head.x-(ui->title_inset+ui->title_gap)*s),head.h};
    if(!history_label(u,"MESSAGES",title,ui->title_size,u->ui->feed_title,false))return false;
    for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i){
        float top=ui->tab_top*s;
        u->layout.filters[i]=(SDL_FRect){x,head.y+top,ui->modes.widths[i]*tab_scale,SDL_min(ui->tab_height*s,SDL_max(0,head.h-top))};
        if(!mode_tab(u,u->layout.filters[i],(SvMessageKind)i,(int)u->layout.panel_kind==i,true))return false;
        x+=u->layout.filters[i].w+gap;
    }
    SDL_FRect body={b.x+s,head.y+head.h,b.w-2*s,SDL_max(1,b.h-head.h-2*s)};
    if(!sv_ui_fill(u->renderer,body,ui->body))return false;
    SDL_FRect content={body.x+ui->text_inset*s,body.y+ui->text_top*s,
        body.w-2*ui->text_inset*s,body.h-(ui->text_top+ui->text_bottom)*s};
    if(content.w<1||content.h<1)return true;
    int cw=u->panel_cell_width,ch=u->panel_cell_height;float row_gap=ui->row_gap*s,step=ch+row_gap;
    size_t cols=SDL_max(1,(int)(content.w/cw)),capacity=SDL_max(1,(int)((content.h+row_gap)/step));
    size_t n=sv_message_history_count(h,u->layout.panel_kind),visible=0;
    for(size_t age=u->layout.panel_age;age<n&&visible<capacity;++age){SvHistoryMessage m;
        if(sv_message_history_read(h,u->layout.panel_kind,age,&m)!=SV_OK)break;
        const MessageVisual *v=visual(u,(const char*)m.message.bytes,false,1,m.id,0);
        visible+=SDL_min(capacity-visible,SDL_max((size_t)1,(v->count+cols-1)/cols));}
    float y=content.y+(visible?visible-1:0)*step;
    SDL_Rect clip={(int)content.x,(int)content.y,(int)content.w,(int)content.h};SDL_SetRenderClipRect(u->renderer,&clip);
    for(size_t age=u->layout.panel_age;age<n&&y>=content.y;++age){SvHistoryMessage m;
        if(sv_message_history_read(h,u->layout.panel_kind,age,&m)!=SV_OK)break;
        const MessageVisual *v=visual(u,(const char*)m.message.bytes,false,1,m.id,0);size_t lines=SDL_max(1,(v->count+cols-1)/cols);
        for(size_t line=lines;line>0&&y>=content.y;--line){size_t from=(line-1)*cols,to=SDL_min(v->count,from+cols);
            if(!glyph_run(u,v,from,to,content.x,y,cw,ch)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
            y-=step;}}
    if(!n&&!label(u,"No messages",content.x,content.y,ui->text_size,ui->empty)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
    return SDL_SetRenderClipRect(u->renderer,NULL);
}
/* History has its own translucent material; the permanent panel keeps the HUD
 * surface. All geometry below is in the existing owner's scaled logical units. */
static bool history_label(SvMessagesUi *u,const char *text,SDL_FRect box,float points,SDL_Color colour,bool center)
{
    if(box.w<1||box.h<1)return true;
    SDL_Surface *surface=sv_font_render_surface(u->font,text,points,u->scale,colour,false);
    if(!surface)return false;
    SDL_Texture *texture=SDL_CreateTextureFromSurface(u->renderer,surface);
    SDL_FRect at={center?box.x+(box.w-surface->w)/2:box.x,box.y+(box.h-surface->h)/2,surface->w,surface->h};
    SDL_DestroySurface(surface);
    SDL_Rect clip={(int)box.x,(int)box.y,(int)box.w,(int)box.h};
    bool ok=texture&&SDL_SetRenderClipRect(u->renderer,&clip)&&SDL_RenderTexture(u->renderer,texture,NULL,&at);
    SDL_SetRenderClipRect(u->renderer,NULL);if(texture)SDL_DestroyTexture(texture);return ok;
}
/* Header tracking follows the prototype without changing the selected Text
 * font or spacing the message byte glyphs themselves. Header labels are ASCII. */
static bool history_tracked_label(SvMessagesUi *u,const char *text,SDL_FRect box,float points,SDL_Color colour,bool center,float tracking)
{
    float width=0,gap=points*tracking*u->scale;
    for(const char *p=text;*p;++p){char ch[2]={*p,0};int w,h;
        if(!sv_font_measure(u->font,ch,points,u->scale,&w,&h,false))return false;
        width+=w+(p[1]?gap:0);}
    float x=center?box.x+(box.w-width)/2:box.x;
    for(const char *p=text;*p&&x<box.x+box.w;++p){char ch[2]={*p,0};int w,h;
        if(!sv_font_measure(u->font,ch,points,u->scale,&w,&h,false)||
           !history_label(u,ch,(SDL_FRect){x,box.y,SDL_min(w,box.x+box.w-x),box.h},points,colour,false))return false;
        x+=w+gap;}
    return true;
}
static bool history_button(SvMessagesUi *u,SDL_FRect rect,const char *text,bool selected)
{
    const SvMessageHistoryUi *ui=&u->ui->history;
    SvUiPaint paint=selected||hovered(u,rect)?ui->button.hover:ui->button.normal;
    return sv_ui_box(u->renderer,rect,paint.background,paint.border)&&
        history_label(u,text,rect,ui->button_size,paint.text,true);
}
static bool draw_history(SvMessagesUi *u,const SvMessageHistory *h)
{
    const SvMessageHistoryUi *ui=&u->ui->history;
    SDL_Renderer *renderer=u->renderer;
    float s=u->scale;int w,hh;if(!SDL_GetCurrentRenderOutputSize(renderer,&w,&hh))return false;
    bool narrow=w/s<=ui->narrow_width,low=hh/s<=ui->low_height;
    float bw=narrow?w-2*ui->narrow_margin*s:SDL_min(w-2*ui->margin*s,ui->max_width*s);
    float bh=low?hh-2*ui->low_margin*s:narrow?hh-2*ui->narrow_margin*s:SDL_min(hh-2*ui->margin*s,ui->max_height*s);
    float bands=(ui->header_height+ui->search_height+ui->composer_height+2)*s;
    bw=SDL_clamp(bw,SDL_min((float)w,((ui->close_width+2)*2+1)*s),(float)w);
    bh=SDL_clamp(bh,SDL_min((float)hh,bands+7*s),(float)hh);
    SDL_FRect b={(w-bw)/2,(hh-bh)/2,bw,bh};
    u->layout.history=b;
    u->layout.head=(SDL_FRect){b.x+s,b.y+s,b.w-2*s,ui->header_height*s};
    u->layout.footer=(SDL_FRect){b.x+s,b.y+b.h-(ui->composer_height+1)*s,b.w-2*s,ui->composer_height*s};
    u->layout.search=(SDL_FRect){b.x+s,u->layout.footer.y-ui->search_height*s,b.w-2*s,ui->search_height*s};
    u->layout.body=(SDL_FRect){b.x+3*s,b.y+(ui->header_height+1)*s,b.w-6*s,b.h-bands};
    SDL_FRect head=u->layout.head,body=u->layout.body,foot=u->layout.search,composer=u->layout.footer;
    if(!SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND)||
       !sv_ui_fill(renderer,(SDL_FRect){0,0,w,hh},ui->backdrop))return false;
    /* A bounded soft shadow, without adding a blur renderer or texture cache. */
    for(int i=ui->shadow_size;i>0;--i){
        float spread=i*s;SDL_FRect shadow={b.x-spread,b.y+ui->shadow_offset*s-spread,b.w+2*spread,b.h+2*spread};
        SDL_Color tint=ui->shadow;tint.a=SDL_min(255,tint.a+ui->shadow_size-i);
        if(!sv_ui_outline(renderer,shadow,tint))return false;
    }
    if(!sv_ui_box(renderer,b,ui->frame.background,ui->frame.border)||
       !sv_ui_outline(renderer,(SDL_FRect){b.x+s,b.y+s,b.w-2*s,b.h-2*s},ui->inset_border)||
       !sv_ui_outline(renderer,(SDL_FRect){b.x+3*s,b.y+3*s,b.w-6*s,b.h-6*s},ui->inner_border)||
       !sv_ui_fill(renderer,head,ui->band.background)||!sv_ui_fill(renderer,body,ui->body)||
       !sv_ui_fill(renderer,foot,ui->band.background)||!sv_ui_fill(renderer,composer,ui->band.background)||
       !sv_ui_fill(renderer,(SDL_FRect){head.x,head.y+head.h-s,head.w,s},u->ui->rule)||
       !sv_ui_fill(renderer,(SDL_FRect){foot.x,foot.y,foot.w,s},ui->band.border)||
       !sv_ui_fill(renderer,(SDL_FRect){composer.x,composer.y,composer.w,s},ui->band.border))return false;
    int label_width,label_height,hint_width,hint_height;
    const char *input_hint="Not available yet";
    if(!sv_font_measure(u->font,"Message:",ui->button_size,s,&label_width,&label_height,false)||
       !sv_font_measure(u->font,input_hint,ui->hint_size,s,&hint_width,&hint_height,false))return false;
    float inset=ui->footer_inset*s,top=ui->control_top*s,height=ui->control_height*s,field_gap=ui->field_gap*s;
    SDL_FRect message_label={composer.x+inset,composer.y+top,label_width,height};
    float input_x=message_label.x+message_label.w+field_gap;
    bool show_hint=!narrow&&input_x+hint_width+field_gap+inset<composer.x+composer.w;
    float hint_space=show_hint?hint_width+field_gap:0;
    u->layout.message_input=(SDL_FRect){input_x,composer.y+top,SDL_max(1,composer.x+composer.w-inset-hint_space-input_x),height};
    SDL_FRect input=u->layout.message_input;
    if(!history_label(u,"Message:",message_label,ui->button_size,ui->field.text,false)||
       !sv_ui_fill(renderer,input,ui->field.background)||
       !sv_ui_fill(renderer,(SDL_FRect){input.x,input.y+input.h-s,input.w,s},ui->field.border))return false;
    if(show_hint&&!history_label(u,input_hint,(SDL_FRect){input.x+input.w+field_gap,composer.y,hint_width,composer.h},ui->hint_size,ui->band.text,false))return false;
    if(!header_glow(u,head,ui->header_glow,ui->header_height*(ui->glow_percent/100.f)))return false;
    u->layout.close=(SDL_FRect){head.x+head.w-ui->close_width*s,head.y,ui->close_width*s,head.h};
    float mode_width=0;for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)mode_width+=ui->modes.widths[i];
    float reserve=SDL_max(narrow?ui->narrow_mode_reserve:ui->mode_reserve,2*(ui->close_width+1));
    float source_width=SDL_min(mode_width*s,SDL_max(1,b.w-reserve*s));
    u->layout.source=(SDL_FRect){b.x+(b.w-source_width)/2,head.y,source_width,head.h};
    SDL_FRect source=u->layout.source;
    SDL_FRect title={b.x+ui->title_inset*s,head.y,SDL_max(0,source.x-b.x-(ui->title_inset+ui->title_gap)*s),head.h};
    if(!history_tracked_label(u,"MESSAGE HISTORY",title,ui->title_size,ui->frame.text,false,ui->title_tracking/100.f))return false;
    float mode_x=source.x;
    for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i){
        u->layout.modes[i]=(SDL_FRect){mode_x,source.y,source.w*ui->modes.widths[i]/mode_width,source.h};
        if(!mode_tab(u,u->layout.modes[i],(SvMessageKind)i,(int)u->recall.kind==i,false))return false;
        mode_x+=u->layout.modes[i].w;
    }
    if(!sv_ui_fill(renderer,(SDL_FRect){mode_x-s,source.y,s,source.h},ui->modes.tab.normal.border))return false;
    SDL_FRect c=u->layout.close;
    SvUiPaint close=hovered(u,c)?ui->close.hover:ui->close.normal;
    if(!sv_ui_fill(renderer,c,close.background)||
       !sv_ui_fill(renderer,(SDL_FRect){c.x,c.y,s,c.h},close.border))return false;
    /* Draw the multiplication-shaped close icon as strokes, independent of a
     * Text font's optional U+00D7 glyph. Its whole header cell is clickable. */
    float cx=c.x+c.w/2,cy=c.y+c.h/2,d=ui->close_icon*s;
    if(!SDL_SetRenderDrawColor(renderer,close.text.r,close.text.g,close.text.b,close.text.a)||
       !SDL_RenderLine(renderer,cx-d,cy-d,cx+d,cy+d)||!SDL_RenderLine(renderer,cx-d,cy+d,cx+d,cy-d))return false;
    float px=(low?ui->low_row_inset:ui->row_inset)*s;
    float pt=(low?ui->low_row_top:ui->row_top)*s,pb=(low?ui->low_row_bottom:ui->row_bottom)*s;
    SDL_FRect area={body.x+px,body.y+pt,SDL_max(1,body.w-2*px),SDL_max(1,body.h-pt-pb)};
    float row_height=u->cell_height+ui->row_gap*s;
    size_t lines=SDL_clamp((int)(area.h/row_height),1,SV_HISTORY_PAGE_MAX);
    if(sv_recall_set_page_lines(&u->recall,h,lines)!=SV_OK)return false;
    uint64_t revision=sv_message_history_revision(h);
    if(u->recall.following)u->unread=0;
    else if(revision!=u->unread_revision)
        u->unread+=sv_recall_count_since(&u->recall,h,u->unread_revision);
    u->unread_revision=revision;
    u->layout.unread=u->unread;u->layout.latest=(SDL_FRect){0};
    if(u->unread||!u->recall.following){
        float width=SDL_min(ui->latest_width*s,body.w);
        float bottom=SDL_min(ui->latest_bottom*s,body.h/2);
        float height=SDL_min(ui->latest_height*s,body.h-bottom);
        u->layout.latest=(SDL_FRect){b.x+(b.w-width)/2,body.y+body.h-height-bottom,width,height};
    }
    SvRecallRow rows[SV_HISTORY_PAGE_MAX];size_t count=sv_recall_rows(&u->recall,h,rows,u->recall.page_lines);
    size_t span=sv_recall_scroll_span(&u->recall);
    u->layout.scrollbar=(SDL_FRect){0};u->layout.scroll_thumb=(SDL_FRect){0};
    if(span&&body.h>2*ui->scroll_inset*s&&body.w>(ui->scroll_width+ui->scroll_inset)*s){
        u->layout.scrollbar=(SDL_FRect){body.x+body.w-(ui->scroll_width+ui->scroll_inset)*s,
            body.y+ui->scroll_inset*s,ui->scroll_width*s,body.h-2*ui->scroll_inset*s};
        SDL_FRect track=u->layout.scrollbar;
        float thumb=SDL_max(ui->scroll_minimum*s,track.h*u->recall.page_lines/u->recall.row_count);
        thumb=SDL_min(track.h,thumb);
        float fraction=1.f-(float)sv_recall_scroll_row(&u->recall)/span;
        u->layout.scroll_thumb=(SDL_FRect){track.x,track.y+fraction*(track.h-thumb),track.w,thumb};
        if(!sv_ui_fill(renderer,track,ui->scroll_track)||!sv_ui_fill(renderer,u->layout.scroll_thumb,ui->scroll_thumb))return false;
        area.w=SDL_max(1,area.w-(ui->scroll_width+ui->scroll_gap)*s);
        area.w=SDL_max(1,SDL_min(area.w,track.x-area.x-ui->scroll_gap*s));
    }else u->scroll_drag=false;
    SDL_Rect clip={(int)area.x,(int)area.y,(int)area.w,(int)area.h};SDL_SetRenderClipRect(u->renderer,&clip);
    for(size_t i=0;i<count;++i){const MessageVisual *v=visual(u,rows[i].text,rows[i].highlighted,rows[i].initial_color,rows[i].occurrence.id,u->recall.horizontal);
        float y=area.y+(count-1-i)*row_height;
        size_t cols=SDL_max(1,(int)(area.w/u->cell_width));
        if(!glyph_line(u,v,0,SDL_min(v->count,cols),area.x,y)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
        if(rows[i].repetitions>1){char suffix[40];snprintf(suffix,sizeof(suffix)," (x%zu)",rows[i].repetitions);
            size_t counter_room=cols>strlen(suffix)?cols-strlen(suffix):0;
            float sx=area.x+SDL_min(SDL_min(v->count,(size_t)72),counter_room)*u->cell_width;
            MessageVisual counter={0};counter.count=strlen(suffix);
            for(size_t j=0;j<counter.count;++j){counter.glyph[j]=(unsigned char)suffix[j];counter.colour[j]=1;}
            if(!glyph_line(u,&counter,0,counter.count,sx,y)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}}}
    if(!count&&!label(u,"No messages recorded",area.x,area.y,ui->empty_size,ui->empty)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
    SDL_SetRenderClipRect(u->renderer,NULL);
    if(u->layout.latest.w){char latest[48];
        if(u->unread)snprintf(latest,sizeof(latest),"%zu NEW MESSAGES",u->unread);else SDL_strlcpy(latest,"LATEST",sizeof(latest));
        if(!history_button(u,u->layout.latest,latest,true))return false;}
    float gap=ui->button_gap*s;
    float available_buttons=SDL_max(1,(foot.w-2*inset-2*gap-field_gap-2*u->cell_width)/3);
    bool compact=b.w<ui->compact_width*s||available_buttons<ui->narrow_button_width*s;
    float button_width=SDL_min(available_buttons,(compact?ui->compact_button_width:narrow?ui->narrow_button_width:ui->button_width)*s);
    u->layout.find=(SDL_FRect){foot.x+inset,foot.y+top,button_width,height};
    u->layout.mark=(SDL_FRect){u->layout.find.x+button_width+gap,foot.y+top,button_width,height};
    u->layout.regex=(SDL_FRect){u->layout.mark.x+button_width+gap,foot.y+top,button_width,height};
    SvRecallQuery selected=sv_messages_ui_editing(u)?u->recall.query:u->recall.mark[0]?u->applied:SV_RECALL_QUERY_NONE;
    if(!history_button(u,u->layout.find,compact?"/":"/ Find",selected==SV_RECALL_FIND)||
       !history_button(u,u->layout.mark,compact?"=":"= Mark",selected==SV_RECALL_MARK)||
       !history_button(u,u->layout.regex,compact?"r":"r Regex",selected==SV_RECALL_REGEX))return false;
    float query_x=u->layout.regex.x+button_width+field_gap;
    u->layout.query=(SDL_FRect){query_x,foot.y+top,SDL_max(1,foot.x+foot.w-inset-query_x),height};
    float field_inset=ui->field_inset*s;
    u->query_text_x=query_x+field_inset;
    if(sv_messages_ui_editing(u)){
        SDL_FRect query=u->layout.query;
        if(!sv_ui_fill(renderer,query,ui->field.background)||
           !sv_ui_fill(renderer,(SDL_FRect){query.x,query.y+query.h-s,query.w,s},ui->field.border))return false;
        const char *prompt=u->goto_query?"Line: ":u->recall.query==SV_RECALL_MARK?"Mark: ":u->recall.query==SV_RECALL_REGEX?"Regex: ":"Find: ";
        MessageVisual prefix={0},draft={0};prefix.count=strlen(prompt);draft.count=u->editor.length;
        for(size_t i=0;i<prefix.count;++i){prefix.glyph[i]=(unsigned char)prompt[i];prefix.colour[i]=1;}
        for(size_t i=0;i<draft.count;++i){draft.glyph[i]=(unsigned char)u->editor.bytes[i];draft.colour[i]=1;}
        float clip_inset=ui->field_clip*s,caret_inset=ui->caret_inset*s;
        float tx=u->query_text_x,ty=query.y+(query.h-u->cell_height)/2;
        size_t columns=SDL_max(2,(int)((query.w-2*field_inset)/u->cell_width));
        u->query_prefix=SDL_min(prefix.count,columns-1);
        size_t body_columns=SDL_max((size_t)1,columns-u->query_prefix);
        u->query_scroll=u->editor.cursor>=body_columns?u->editor.cursor-body_columns+1:0;
        size_t until=SDL_min(draft.count,u->query_scroll+body_columns);
        SDL_Rect query_clip={(int)(query.x+clip_inset),(int)(query.y+clip_inset),
            (int)SDL_max(0,query.w-2*clip_inset),(int)(query.h-2*clip_inset)};
        if(!SDL_SetRenderClipRect(renderer,&query_clip))return false;
        size_t selected_from=SDL_min(u->editor.anchor,u->editor.cursor),selected_to=SDL_max(u->editor.anchor,u->editor.cursor);
        selected_from=SDL_max(selected_from,u->query_scroll);selected_to=SDL_min(selected_to,u->query_scroll+body_columns);
        bool ok=true;
        if(selected_to>selected_from)ok=sv_ui_fill(renderer,(SDL_FRect){tx+(u->query_prefix+selected_from-u->query_scroll)*u->cell_width,ty,(selected_to-selected_from)*u->cell_width,u->cell_height},ui->selection);
        ok=ok&&glyph_line(u,&prefix,0,u->query_prefix,tx,ty)&&glyph_line(u,&draft,u->query_scroll,until,tx+u->query_prefix*u->cell_width,ty);
        float caret_x=tx+(u->query_prefix+u->editor.cursor-u->query_scroll)*u->cell_width;
        ok=ok&&SDL_SetRenderDrawColor(renderer,ui->caret.r,ui->caret.g,ui->caret.b,ui->caret.a)&&
            SDL_RenderLine(renderer,caret_x,query.y+caret_inset,caret_x,query.y+query.h-caret_inset);
        SDL_SetRenderClipRect(u->renderer,NULL);if(!ok)return false;
        if(!u->layout.suspended)sv_cursor_text(u->renderer,u->layout.query);
    }else if(u->feedback[0]&&!u->recall.error[0]&&!u->recall.evicted&&!u->hint[0]){if(!query_feedback(u))return false;
    }else{char footer[180];snprintf(footer,sizeof(footer),"%zu/%zu  offset %zu  %s",u->recall.position,u->recall.count,u->recall.horizontal,
        *u->recall.error?u->recall.error:u->recall.evicted?"Older messages removed":*u->hint?u->hint:"PgUp/PgDn  Home/End  #  Esc");
        if(!history_label(u,footer,u->layout.query,narrow?ui->narrow_hint_size:ui->button_size,
            *u->recall.error?ui->error:ui->hint,false))return false;}
    return true;
}
bool sv_messages_ui_draw(SvMessagesUi *u,SvApp *app,SDL_Renderer *r,SvFont *font,SvAppView v,SDL_FRect panel,SDL_FRect bar,float scale,bool obscured,
    const SvHudChromeUi *chrome)
{
    if(!u||!app)return false;SvMessageHistory *h=sv_app_message_history(app);if(!h)return true;
    if(u->generation!=v.generation){sv_recall_close(&u->recall);u->goto_query=false;u->scroll_drag=false;u->generation=v.generation;u->target_text_revision=UINT64_MAX;}
    if(!prepare(u,app,r,font,scale))return false;
    u->layout.panel=panel;u->layout.suspended=suspended(v)||obscured;
    /* A covering primary may omit only the feed, retaining this history
     * owner. Retire its old pointer regions along with the panel rectangle. */
    if(panel.w<1||panel.h<1){
        memset(u->layout.filters,0,sizeof(u->layout.filters));
        u->layout.panel_title=(SDL_FRect){0};
    }
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    SDL_GetMouseState(&u->pointer_x,&u->pointer_y);
    u->pointer_x*=density;u->pointer_y*=density;
    if(u->layout.suspended){u->input_suspended=true;u->scroll_drag=false;}
    else if(u->input_suspended){if(u->recall.open)input_boundary(u);u->input_suspended=false;}
    panel_sync(u,h);
    if(!draw_panel(u,h,chrome))return false;
    u->layout.topline=(SDL_FRect){0};
    const char *direction_prompt=sv_hud_direction_topline(v.direction);
    bool prompt=v.paused||v.target_interaction.active||direction_prompt;
    bool composing=sv_messages_ui_composing(&v);
    if(composing||((!u->recall.open||prompt)&&(!v.map_interaction.overview||v.paused)&&(!suspended(v)||prompt))){
        u->layout.topline=bar;
        const SvMessageToplineUi *ui=&u->ui->topline;
        if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND)||!sv_ui_fill(r,bar,ui->background)||
           !sv_ui_fill(r,(SDL_FRect){bar.x,bar.y+bar.h-scale,bar.w,scale},ui->border))return false;
        if(composing) {
            if(!draw_message_input(u,bar,&v.message_input))return false;
        }else if(v.message_topline_visible||prompt||v.map_interaction.locate){
            const char *source=(const char*)v.message_topline.bytes;
            uint64_t revision=UINT64_MAX-v.message_topline_revision;
            static const char locate_help[]="Directions examine panels | Space / Esc close";
            static const char locate_separator[]=" \377w| ";
            char locate_caption[sizeof(v.map_interaction.status)+sizeof(locate_help)+sizeof(locate_separator)];
            if(v.paused){
                source="Paused - press a key to continue";
                revision=UINT64_MAX/16;
            }else if(v.target_interaction.active){
                if(u->target_text_revision!=v.target_interaction.info.text_revision||
                   u->target_description_visible!=v.target_interaction.description_visible||strcmp(u->target_notice,v.notice)){
                    source=v.notice[0]?v.notice:v.target_interaction.description_visible?(const char*)v.target_interaction.info.text:"";
                    snprintf(u->target_caption,sizeof(u->target_caption),"%s",source);
                    /* Keep raw server bytes/history intact, omitting only the
                     * legacy keyboard help in this native presentation. */
                    char *hint=strstr(u->target_caption,"[<dir>");
                    if(hint){char *end=strchr(hint,']');if(end)memmove(hint,end+1,strlen(end+1)+1);}
                    u->target_text_revision=v.target_interaction.info.text_revision;
                    u->target_description_visible=v.target_interaction.description_visible;
                    snprintf(u->target_notice,sizeof(u->target_notice),"%s",v.notice);++u->target_caption_revision;
                }
                source=u->target_caption;revision=UINT64_MAX/2-u->target_caption_revision;
            }else if(direction_prompt){
                source=direction_prompt;
                revision=UINT64_MAX/4+v.direction.command+32*v.direction.combat;
            }else if(v.map_interaction.locate){
                const char *status=v.map_interaction.status;
                snprintf(locate_caption,sizeof(locate_caption),"%s%s%s",
                    status,*status?locate_separator:"",locate_help);
                source=locate_caption;
                revision=UINT64_MAX/8-v.map_interaction.revision;
            }
            const MessageVisual *caption=visual(u,source,false,1,revision,v.generation);
            float inset=ui->inset*scale;
            SDL_Rect clip={(int)(bar.x+inset),(int)bar.y,(int)SDL_max(1,bar.w-2*inset),(int)bar.h};SDL_SetRenderClipRect(r,&clip);
            size_t cols=SDL_max(1,(int)((bar.w-2*inset)/u->panel_cell_width));
            bool ok=glyph_run(u,caption,0,SDL_min(caption->count,cols),bar.x+inset,bar.y+(bar.h-u->panel_cell_height)/2,u->panel_cell_width,u->panel_cell_height);
            SDL_SetRenderClipRect(r,NULL);if(!ok)return false;
        }
    }
    /* Targeting exposes the map while retaining the actual history/query
     * owner, editor and scroll for restoration after the child returns. */
    if(u->recall.open&&!v.target_interaction.active&&!draw_history(u,h))return false;
    u->layout.open=u->recall.open;u->layout.editing=sv_messages_ui_editing(u);
    if(!u->layout.suspended){
        if(u->recall.open){for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)sv_cursor_interactive(r,u->layout.modes[i]);sv_cursor_interactive(r,u->layout.close);sv_cursor_interactive(r,u->layout.find);sv_cursor_interactive(r,u->layout.mark);sv_cursor_interactive(r,u->layout.regex);sv_cursor_interactive(r,u->layout.latest);sv_cursor_region(r,u->layout.scrollbar,u->scroll_drag?SV_CURSOR_GRABBING:SV_CURSOR_INTERACTIVE);}
        else for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)sv_cursor_interactive(r,u->layout.filters[i]);
    }return true;
}
static void begin_query(SvMessagesUi *u,SvRecallQuery kind)
{
    if(sv_recall_query_begin(&u->recall,kind)==SV_OK){sv_text_begin(&u->editor,sv_recall_query_default(&u->recall),SV_HISTORY_QUERY,false);u->query_epoch=u->recall.epoch;input_boundary(u);}
}
static void after_key(SvMessagesUi *u)
{
    if(u->recall.query!=SV_RECALL_QUERY_NONE){sv_text_begin(&u->editor,sv_recall_query_default(&u->recall),SV_HISTORY_QUERY,false);u->query_epoch=u->recall.epoch;}
    if(u->recall.child==SV_RECALL_CHILD_GOTO){u->goto_query=true;sv_text_begin(&u->editor,"0",10,false);u->recall.child=SV_RECALL_CHILD_NONE;}
    else if(u->recall.child!=SV_RECALL_CHILD_NONE){const char *names[]={"","Chat editor","Export","Clipboard","Screenshot"};
        unsigned kind=u->recall.child;snprintf(u->hint,sizeof(u->hint),"%s unavailable: later consumer pending",kind<SDL_arraysize(names)?names[kind]:"Action");u->recall.child=SV_RECALL_CHILD_NONE;}
    if(sv_messages_ui_editing(u)||!u->recall.open)input_boundary(u);
}
static void scroll_to_pointer(SvMessagesUi *u,const SvMessageHistory *h,float y)
{
    if(sv_recall_sync(&u->recall,h)!=SV_OK)return;
    SDL_FRect track=u->layout.scrollbar,thumb=u->layout.scroll_thumb;
    float travel=track.h-thumb.h;if(travel<=0)return;
    float fraction=SDL_clamp((y-u->scroll_grab-track.y)/travel,0.f,1.f);
    size_t span=sv_recall_scroll_span(&u->recall);
    (void)sv_recall_scroll_to(&u->recall,h,(size_t)SDL_roundf((1.f-fraction)*span));
}
static void cancel_query(SvMessagesUi *u)
{
    SvRecallQuery kind=u->recall.query;
    if(!u->goto_query)sv_recall_query_cancel(&u->recall);
    if(kind==SV_RECALL_MARK)u->applied=SV_RECALL_QUERY_NONE;
    SDL_strlcpy(u->feedback,u->goto_query?"Line jump cancelled":kind==SV_RECALL_MARK?"Highlight cleared (cancelled)":"Search cancelled",sizeof(u->feedback));
    u->goto_query=false;input_boundary(u);
}
static void submitted_query(SvMessagesUi *u,SvRecallQuery kind,SvResult result)
{
    const char *name=kind==SV_RECALL_FIND?"Find":kind==SV_RECALL_MARK?"Highlight":"Regex";
    u->hint[0]=0;
    if(result==SV_OK){
        u->applied=u->recall.mark[0]?kind:SV_RECALL_QUERY_NONE;
        if(!u->recall.mark[0])SDL_strlcpy(u->feedback,kind==SV_RECALL_FIND?"Find applied; highlight cleared":"Highlight cleared",sizeof(u->feedback));
        else snprintf(u->feedback,sizeof(u->feedback),"%s applied%s: \"%s\"",name,kind==SV_RECALL_MARK&&u->recall.regex?" (regex)":"",u->editor.bytes);
    }else if(result==SV_WAITING){
        u->applied=!u->recall.mark[0]?SV_RECALL_QUERY_NONE:u->recall.regex?SV_RECALL_REGEX:SV_RECALL_MARK;
        snprintf(u->feedback,sizeof(u->feedback),"%s: no match; %s",name,u->recall.mark[0]?"previous highlight kept":"highlight off");
    }
}
static void query_key(SvMessagesUi *u,SvApp *app,const SvMessageHistory *h,const SDL_KeyboardEvent *k)
{
    if(k->key==SDLK_ESCAPE){cancel_query(u);return;}
    if(k->key==SDLK_RETURN||k->key==SDLK_KP_ENTER){
        if(u->goto_query){char *end;errno=0;long n=strtol(u->editor.bytes,&end,10);
            if(end==u->editor.bytes||n<0)n=0;else if(errno==ERANGE)n=LONG_MAX;
            sv_recall_goto(&u->recall,h,(size_t)n);u->goto_query=false;
            snprintf(u->feedback,sizeof(u->feedback),"Line jump applied: %zu",u->recall.position);}
        else {SvRecallQuery kind=u->recall.query;SvResult result=sv_recall_query_submit(&u->recall,h,u->query_epoch,u->editor.bytes);
            submitted_query(u,kind,result);
            if(result==SV_RECOVERED&&u->recall.error[0]){unsigned char local[SV_MESSAGE_BYTES];
                int length=snprintf((char*)local,sizeof(local),"\377y%s",u->recall.error);
                if(length>0&&(size_t)length<sizeof(local))(void)sv_app_local_message(app,u->generation,local,(size_t)length);}}input_boundary(u);return;}
    if(k->mod&SDL_KMOD_CTRL){
        if(k->key==SDLK_A){sv_text_select(&u->editor,0,u->editor.length);return;}
        if(k->key==SDLK_U){sv_text_select(&u->editor,0,u->editor.cursor);sv_text_key(&u->editor,SV_EDIT_BACKSPACE);return;}
        if(k->key==SDLK_W){sv_text_key(&u->editor,SV_EDIT_WORD_DELETE);return;}
    }
    SvEditKey edit;
    switch(k->key){case SDLK_LEFT:edit=SV_EDIT_LEFT;break;case SDLK_RIGHT:edit=SV_EDIT_RIGHT;break;case SDLK_HOME:edit=SV_EDIT_HOME;break;case SDLK_END:edit=SV_EDIT_END;break;case SDLK_BACKSPACE:edit=SV_EDIT_BACKSPACE;break;case SDLK_DELETE:edit=SV_EDIT_DELETE;break;default:return;}
    sv_text_key(&u->editor,edit);
}
static void open_history(SvMessagesUi *u,SvApp *app,const SvMessageHistory *h,SvMessageKind kind,uint64_t generation)
{
    size_t lines=u->recall.page_lines?u->recall.page_lines:20;
    if(sv_recall_open(&u->recall,h,kind,generation,lines)!=SV_OK)return;
    (void)sv_app_cancel_map_entry(app,generation);input_boundary(u);
    u->goto_query=false;u->hint[0]=u->feedback[0]=0;u->applied=SV_RECALL_QUERY_NONE;
    u->unread=0;u->unread_revision=sv_message_history_revision(h);
}
bool sv_messages_ui_event(SvMessagesUi *u,SvApp *app,SDL_Renderer *r,const SDL_Event *e)
{
    if(!u||!app||!e)return false;SvAppView v=sv_app_view(app);SvMessageHistory *h=sv_app_message_history(app);if(!h)return false;
    if(u->generation!=v.generation){sv_recall_close(&u->recall);u->goto_query=false;u->scroll_drag=false;u->generation=v.generation;u->target_text_revision=UINT64_MAX;}
    if(e->type==SDL_EVENT_RENDER_DEVICE_RESET){sv_messages_ui_reset(u);return false;}
    if(suspended(v)){u->input_suspended=true;u->scroll_drag=false;return false;}
    if(u->input_suspended){if(u->recall.open)input_boundary(u);u->input_suspended=false;}
    if(e->type==SDL_EVENT_WINDOW_FOCUS_LOST)u->scroll_drag=false;
    if(e->type==SDL_EVENT_WINDOW_FOCUS_GAINED&&u->recall.open)input_boundary(u);
    bool key=e->type==SDL_EVENT_KEY_DOWN,text=e->type==SDL_EVENT_TEXT_INPUT;
    if(key)u->paired_keypad_text=0;
    if(key&&(e->key.mod&SDL_KMOD_CTRL)&&!(e->key.mod&(SDL_KMOD_ALT|SDL_KMOD_GUI))&&(e->key.key==SDLK_P||e->key.key==SDLK_O)){
        SvMessageKind kind=e->key.key==SDLK_P?SV_MESSAGES_ALL:SV_MESSAGES_IMPORTANT;
        if(!e->key.repeat&&(!u->recall.open||u->recall.kind!=kind))open_history(u,app,h,kind,v.generation);
        return true;}
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));float x=0,y=0;
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN){x=e->button.x*density;y=e->button.y*density;}
    if(u->recall.open){
        if(e->type==SDL_EVENT_MOUSE_BUTTON_UP&&e->button.button==SDL_BUTTON_LEFT){u->scroll_drag=false;return true;}
        if(e->type==SDL_EVENT_MOUSE_MOTION&&u->scroll_drag){
            if(!sv_messages_ui_editing(u))scroll_to_pointer(u,h,e->motion.y*density);
            return true;
        }
        if(key)u->scroll_drag=false;
        if((e->type==SDL_EVENT_MOUSE_BUTTON_DOWN||e->type==SDL_EVENT_MOUSE_WHEEL)&&e->common.timestamp&&e->common.timestamp<u->entered_ns)return true;
        if(key&&e->key.repeat&&(e->key.key==SDLK_ESCAPE||
           (sv_messages_ui_editing(u)&&(e->key.key==SDLK_RETURN||e->key.key==SDLK_KP_ENTER))))return true;
        if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN){
            if(u->layout.history.w>0&&!hit(u->layout.history,x,y)){
                if(sv_messages_ui_editing(u))cancel_query(u);
                sv_recall_close(&u->recall);input_boundary(u);return true;
            }
            if(e->button.button==SDL_BUTTON_LEFT)for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)if(hit(u->layout.modes[i],x,y)){
                if((int)u->recall.kind!=i)open_history(u,app,h,(SvMessageKind)i,v.generation);return true;
            }
            if(!sv_messages_ui_editing(u)&&e->button.button==SDL_BUTTON_LEFT&&hit(u->layout.scrollbar,x,y)){
                u->scroll_grab=hit(u->layout.scroll_thumb,x,y)?y-u->layout.scroll_thumb.y:u->layout.scroll_thumb.h/2;
                u->scroll_drag=true;scroll_to_pointer(u,h,y);return true;
            }
            if(sv_messages_ui_editing(u)&&hit(u->layout.query,x,y)){
                long column=(long)((x-u->query_text_x)/u->cell_width)-(long)u->query_prefix;
                size_t at=(size_t)SDL_clamp(column+(long)u->query_scroll,0,(long)u->editor.length);
                sv_text_select(&u->editor,at,at);return true;
            }
            if(hit(u->layout.close,x,y)){if(sv_messages_ui_editing(u))cancel_query(u);else {sv_recall_close(&u->recall);input_boundary(u);}}
            else if(!sv_messages_ui_editing(u)){if(hit(u->layout.find,x,y))begin_query(u,SV_RECALL_FIND);else if(hit(u->layout.mark,x,y))begin_query(u,SV_RECALL_MARK);else if(hit(u->layout.regex,x,y))begin_query(u,SV_RECALL_REGEX);else if(hit(u->layout.latest,x,y))sv_recall_navigate(&u->recall,h,SV_RECALL_NEWEST);}return true;}
        if(e->type==SDL_EVENT_MOUSE_WHEEL){if(!sv_messages_ui_editing(u)){int n=SDL_min(20,(int)SDL_ceilf(SDL_fabsf(e->wheel.y)*3));while(n-->0)sv_recall_navigate(&u->recall,h,e->wheel.y>0?SV_RECALL_OLDER_LINE:SV_RECALL_NEWER_LINE);}return true;}
        if(key||text){
            if(sv_messages_ui_editing(u)){if(key)query_key(u,app,h,&e->key);else sv_text_insert_utf8(&u->editor,e->text.text);return true;}
            if(text){const unsigned char *p=(const unsigned char*)e->text.text;
                if(p&&*p&&!p[1]){if(u->paired_keypad_text==*p){u->paired_keypad_text=0;return true;}sv_recall_key(&u->recall,h,*p);after_key(u);}return true;}
            unsigned char c=0;
            if(e->key.mod&SDL_KMOD_CTRL){if(e->key.key>='a'&&e->key.key<='z')c=e->key.key-'a'+1;}
            else switch(e->key.key){case SDLK_ESCAPE:c=27;break;case SDLK_BACKSPACE:c=8;break;case SDLK_RETURN:case SDLK_KP_ENTER:c=13;break;
            case SDLK_KP_2:c='2';u->paired_keypad_text=c;break;case SDLK_KP_4:c='4';u->paired_keypad_text=c;break;
            case SDLK_KP_6:c='6';u->paired_keypad_text=c;break;case SDLK_KP_8:c='8';u->paired_keypad_text=c;break;
            case SDLK_UP:c='8';break;case SDLK_DOWN:c='2';break;case SDLK_LEFT:c='4';break;case SDLK_RIGHT:c='6';break;case SDLK_PAGEUP:c='p';break;case SDLK_PAGEDOWN:c='n';break;case SDLK_HOME:c='g';break;case SDLK_END:c='G';break;default:break;}
            if(c){sv_recall_key(&u->recall,h,c);after_key(u);}return true;}
        return e->type==SDL_EVENT_KEY_UP||e->type==SDL_EVENT_TEXT_EDITING||e->type==SDL_EVENT_MOUSE_MOTION||e->type==SDL_EVENT_MOUSE_BUTTON_UP;
    }
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&hit(u->layout.topline,x,y))return true;
    if(e->type==SDL_EVENT_MOUSE_MOTION&&hit(u->layout.topline,e->motion.x*density,e->motion.y*density))return true;
    if(e->type==SDL_EVENT_MOUSE_WHEEL&&hit(u->layout.topline,e->wheel.mouse_x*density,e->wheel.mouse_y*density))return true;
    if(e->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&hit(u->layout.panel,x,y)){
        if(e->button.button!=SDL_BUTTON_LEFT)return true;
        for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i)if(hit(u->layout.filters[i],x,y)){u->layout.panel_kind=i;u->layout.panel_age=0;u->panel_anchor=0;u->panel_revision=0;return true;}
        if(hit(u->layout.panel_title,x,y)){
            open_history(u,app,h,u->layout.panel_kind,v.generation);}

        return true;
    }
    if(e->type==SDL_EVENT_MOUSE_WHEEL){x=e->wheel.mouse_x*density;y=e->wheel.mouse_y*density;if(hit(u->layout.panel,x,y)){
        size_t count=sv_message_history_count(h,u->layout.panel_kind);int shift=(int)(e->wheel.y*3);
        u->layout.panel_age=SDL_clamp((long)u->layout.panel_age+shift,0,count?(long)count-1:0);u->panel_anchor=0;u->panel_revision=0;panel_sync(u,h);return true;}}
    return false;
}
