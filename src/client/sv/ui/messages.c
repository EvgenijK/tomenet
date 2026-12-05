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
    SvMessagesLayout layout;
    SvRecall recall;
    SvTextField editor;
    uint64_t entered_ns,generation,panel_revision,panel_anchor,query_epoch,unread_revision;
    size_t unread,query_scroll,query_prefix;
    bool goto_query,input_suspended,scroll_drag;
    float scroll_grab;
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
    MessageProjection projections[256];
    size_t next_projection;
    uint64_t target_text_revision,target_caption_revision;
    bool target_description_visible;
    char target_caption[SV_MESSAGE_BYTES],target_notice[160];
};
static bool fill(SDL_Renderer *r,SDL_FRect a,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&a);}
static bool rim(SDL_Renderer *r,SDL_FRect a,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderRect(r,&a);}
static bool hit(SDL_FRect r,float x,float y)
{return r.w>0&&r.h>0&&x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;}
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
static bool label(SvMessagesUi *u,const char *text,float x,float y,SDL_Color c)
{
    if(!*text)return true;
    SDL_Surface *s=sv_font_render_surface(u->font,text,12,u->scale,c,false);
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
SvMessagesUi *sv_messages_ui_create(void){return calloc(1,sizeof(SvMessagesUi));}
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
    int w=SDL_max(1,(int)SDL_roundf(m.width*scale*14/18.f));
    int h=SDL_max(1,(int)SDL_roundf(m.height*scale*14/18.f));
    if(u->font!=font||u->renderer!=r||u->cell_width!=w||u->cell_height!=h)sv_messages_ui_reset(u);
    u->font=font;u->renderer=r;u->cell_width=w;u->cell_height=h;u->scale=scale;u->effects=sv_app_map_effects(app);
    u->panel_cell_width=SDL_max(1,(int)SDL_roundf(m.width*scale*12/18.f));
    u->panel_cell_height=SDL_max(1,(int)SDL_roundf(m.height*scale*12/18.f));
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
    const float x = bar.x + 12*u->scale, y = bar.y + (bar.h - height)/2;
    MessageVisual prompt = {.glyph = {':'}, .colour = {11}};
    if (!glyph_run(u, &prompt, 0, 1, x, y, width, height)) return false;
    int columns = (int)((bar.w - 24*u->scale)/width) - 2;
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
        fill(u->renderer, caret, (SDL_Color){228,196,83,255});
}
/* Feedback contains the player's encoded query, not UTF-8 or colour tokens. */
static bool query_feedback(SvMessagesUi *u)
{
    SDL_FRect box=u->layout.query;size_t length=strlen(u->feedback);
    size_t columns=SDL_max(1,(int)((box.w-6*u->scale)/u->cell_width));
    MessageVisual text={0};text.count=SDL_min(length,columns);
    for(size_t i=0;i<text.count;++i){text.glyph[i]=(unsigned char)u->feedback[i];text.colour[i]=1;}
    if(length>text.count&&text.count>=3)for(size_t i=text.count-3;i<text.count;++i)text.glyph[i]='.';
    SDL_Rect clip={(int)box.x,(int)box.y,(int)box.w,(int)box.h};
    bool ok=SDL_SetRenderClipRect(u->renderer,&clip)&&glyph_line(u,&text,0,text.count,box.x+3*u->scale,box.y+(box.h-u->cell_height)/2);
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
static bool mode_tab(SvMessagesUi *u,SDL_FRect box,SvMessageKind kind,bool selected,bool compact)
{
    float mx,my,density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(u->renderer));
    SDL_GetMouseState(&mx,&my);bool hover=!u->layout.suspended&&hit(box,mx*density,my*density);
    float s=u->scale;
    if(!compact&&selected){
        for(int y=0;y<(int)SDL_ceilf(box.h);++y){float t=y/SDL_max(1,box.h-1);
            SDL_Color c={(Uint8)(161-152*t),(Uint8)(126-114*t),(Uint8)(48-39*t),(Uint8)(51+13*t)};
            if(!fill(u->renderer,(SDL_FRect){box.x,box.y+y,box.w,1},c))return false;}
    }else if(!fill(u->renderer,box,selected?(SDL_Color){147,115,49,46}:hover?(SDL_Color){151,119,48,26}:(SDL_Color){0,0,0,34}))return false;
    if(compact){if(!rim(u->renderer,box,selected?(SDL_Color){154,124,57,255}:(SDL_Color){102,85,45,178}))return false;}
    else if(!fill(u->renderer,(SDL_FRect){box.x,box.y,s,box.h},(SDL_Color){91,76,41,163}))return false;
    if(selected&&!fill(u->renderer,(SDL_FRect){box.x,box.y+box.h-(compact?1:2)*s,box.w,(compact?1:2)*s},(SDL_Color){200,157,64,255}))return false;
    SDL_Color colour=selected?(SDL_Color){240,202,90,255}:hover?(SDL_Color){225,210,165,255}:(SDL_Color){119,123,115,255};
    if(compact)return history_label(u,mode_name(kind),box,8,colour,true);
    return history_tracked_label(u,kind==SV_MESSAGES_ALL?"ALL MESSAGES":mode_name(kind),box,9,colour,true,.08f);
}
static bool draw_panel(SvMessagesUi *u,const SvMessageHistory *h)
{
    SDL_FRect b=u->layout.panel;if(b.w<1||b.h<1)return true;float s=u->scale;
    if(!SDL_SetRenderDrawBlendMode(u->renderer,SDL_BLENDMODE_BLEND)||!sv_hud_widget_surface(u->renderer,b,s))return false;
    SDL_FRect head={b.x+s,b.y+s,b.w-2*s,30*s};
    if(!fill(u->renderer,head,(SDL_Color){8,11,8,255}))return false;
    for(int y=0;y<30;++y)if(!fill(u->renderer,(SDL_FRect){head.x,head.y+y*s,head.w,s},(SDL_Color){141,112,55,(Uint8)(41*SDL_max(0,1-y/21.f))}))return false;
    if(!fill(u->renderer,(SDL_FRect){head.x,head.y+head.h-s,head.w,s},(SDL_Color){141,113,56,255}))return false;
    const float widths[]={32,38,54,104};float total=6*s;for(size_t i=0;i<SV_MESSAGES_KIND_COUNT;++i)total+=widths[i]*s;
    float x=head.x+head.w-9*s-total;
    SDL_FRect title={head.x+13*s,head.y,SDL_max(1,x-head.x-22*s),head.h};
    if(!history_label(u,"MESSAGES",title,10,(SDL_Color){228,196,83,255},false))return false;
    for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i){u->layout.filters[i]=(SDL_FRect){x,head.y+5*s,widths[i]*s,20*s};
        if(!mode_tab(u,u->layout.filters[i],(SvMessageKind)i,(int)u->layout.panel_kind==i,true))return false;x+=(widths[i]+2)*s;}
    SDL_FRect body={b.x+s,head.y+head.h,b.w-2*s,SDL_max(1,b.h-head.h-2*s)};
    if(!fill(u->renderer,body,(SDL_Color){0,2,1,158}))return false;
    SDL_FRect content={body.x+10*s,body.y+9*s,SDL_max(1,body.w-20*s),SDL_max(1,body.h-19*s)};
    int cw=u->panel_cell_width,ch=u->panel_cell_height;float step=ch+s;
    size_t cols=SDL_max(1,(int)(content.w/cw)),capacity=SDL_max(1,(int)((content.h+s)/step));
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
    if(!n&&!label(u,"No messages",content.x,content.y,(SDL_Color){132,139,125,255})){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
    return SDL_SetRenderClipRect(u->renderer,NULL);
}
/* History has its own translucent material; the permanent panel keeps the HUD
 * surface. All geometry below is in the existing owner's scaled logical units. */
static bool history_label(SvMessagesUi *u,const char *text,SDL_FRect box,float points,SDL_Color colour,bool center)
{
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
    float mx,my,density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(u->renderer));
    SDL_GetMouseState(&mx,&my);bool hover=!u->layout.suspended&&hit(rect,mx*density,my*density);
    return fill(u->renderer,rect,selected||hover?(SDL_Color){99,77,31,96}:(SDL_Color){0,0,0,34})&&
        rim(u->renderer,rect,(SDL_Color){141,113,56,selected||hover?255:135})&&
        history_label(u,text,rect,10,selected||hover?(SDL_Color){240,202,90,255}:(SDL_Color){174,174,157,255},true);
}
static bool draw_history(SvMessagesUi *u,const SvMessageHistory *h)
{
    float s=u->scale;int w,hh;if(!SDL_GetCurrentRenderOutputSize(u->renderer,&w,&hh))return false;
    bool narrow=w/s<=760,low=hh/s<=520;
    float bw=narrow?w-16*s:SDL_min(w-96*s,1180*s);
    float bh=low?hh-12*s:narrow?hh-16*s:SDL_min(hh-96*s,760*s);
    SDL_FRect b={(w-bw)/2,(hh-bh)/2,SDL_max(1,bw),SDL_max(1,bh)};
    u->layout.history=b;
    u->layout.head=(SDL_FRect){b.x+s,b.y+s,b.w-2*s,37*s};
    u->layout.footer=(SDL_FRect){b.x+s,b.y+b.h-39*s,b.w-2*s,38*s};
    u->layout.search=(SDL_FRect){b.x+s,u->layout.footer.y-38*s,b.w-2*s,38*s};
    u->layout.body=(SDL_FRect){b.x+3*s,b.y+38*s,b.w-6*s,b.h-115*s};
    SDL_FRect head=u->layout.head,body=u->layout.body,foot=u->layout.search,composer=u->layout.footer;
    SDL_SetRenderDrawBlendMode(u->renderer,SDL_BLENDMODE_BLEND);
    if(!fill(u->renderer,(SDL_FRect){0,0,w,hh},(SDL_Color){0,2,1,61}))return false;
    /* A bounded soft shadow, without adding a blur renderer or texture cache. */
    for(int i=12;i>0;--i){float spread=i*s;SDL_FRect shadow={b.x-spread,b.y+6*s-spread,b.w+2*spread,b.h+2*spread};
        if(!rim(u->renderer,shadow,(SDL_Color){0,0,0,(Uint8)(4+(12-i))}))return false;}
    if(!fill(u->renderer,b,(SDL_Color){5,9,7,179})||!rim(u->renderer,b,(SDL_Color){154,123,61,255})||
       !rim(u->renderer,(SDL_FRect){b.x+s,b.y+s,b.w-2*s,b.h-2*s},(SDL_Color){9,12,9,255})||
       !rim(u->renderer,(SDL_FRect){b.x+3*s,b.y+3*s,b.w-6*s,b.h-6*s},(SDL_Color){174,181,169,107})||
       !fill(u->renderer,head,(SDL_Color){4,7,5,179})||!fill(u->renderer,body,(SDL_Color){0,2,1,93})||
       !fill(u->renderer,foot,(SDL_Color){4,7,5,179})||!fill(u->renderer,composer,(SDL_Color){4,7,5,179})||
       !fill(u->renderer,(SDL_FRect){head.x,head.y+head.h-s,head.w,s},(SDL_Color){141,113,56,255})||
       !fill(u->renderer,(SDL_FRect){foot.x,foot.y,foot.w,s},(SDL_Color){118,95,48,255})||
       !fill(u->renderer,(SDL_FRect){composer.x,composer.y,composer.w,s},(SDL_Color){118,95,48,255}))return false;
    int label_width,label_height,hint_width,hint_height;
    const char *input_hint="Not available yet";
    if(!sv_font_measure(u->font,"Message:",10,s,&label_width,&label_height,false)||
       !sv_font_measure(u->font,input_hint,8,s,&hint_width,&hint_height,false))return false;
    SDL_FRect message_label={composer.x+10*s,composer.y+6*s,label_width,27*s};
    float input_x=message_label.x+message_label.w+8*s,hint_space=narrow?0:hint_width+8*s;
    u->layout.message_input=(SDL_FRect){input_x,composer.y+6*s,SDL_max(1,composer.x+composer.w-10*s-hint_space-input_x),27*s};
    SDL_FRect input=u->layout.message_input;
    if(!history_label(u,"Message:",message_label,10,(SDL_Color){80,232,226,255},false)||
       !fill(u->renderer,input,(SDL_Color){0,0,0,87})||
       !fill(u->renderer,(SDL_FRect){input.x,input.y+input.h-s,input.w,s},(SDL_Color){141,113,56,255}))return false;
    if(!narrow&&!history_label(u,input_hint,(SDL_FRect){input.x+input.w+8*s,composer.y,hint_width,composer.h},8,(SDL_Color){112,118,111,255},false))return false;
    for(int y=0;y<37;++y)if(!fill(u->renderer,(SDL_FRect){head.x,head.y+y*s,head.w,s},
        (SDL_Color){141,112,55,(Uint8)(36*SDL_max(0,1-y/(37*.7f)))}))return false;
    u->layout.close=(SDL_FRect){b.x+b.w-39*s,b.y+s,38*s,37*s};
    const float mode_widths[]={124,124,124,190};
    float source_width=SDL_min(562*s,SDL_max(1,b.w-(narrow?172:300)*s));
    u->layout.source=(SDL_FRect){b.x+(b.w-source_width)/2,b.y+s,source_width,37*s};
    SDL_FRect source=u->layout.source;
    SDL_FRect title={b.x+13*s,head.y,SDL_max(0,source.x-b.x-23*s),head.h};
    if(!history_tracked_label(u,"MESSAGE HISTORY",title,12,(SDL_Color){228,196,83,255},false,.09f))return false;
    float mode_x=source.x;
    for(int i=0;i<SV_MESSAGES_KIND_COUNT;++i){
        u->layout.modes[i]=(SDL_FRect){mode_x,source.y,source.w*mode_widths[i]/562,source.h};
        if(!mode_tab(u,u->layout.modes[i],(SvMessageKind)i,(int)u->recall.kind==i,false))return false;
        mode_x+=u->layout.modes[i].w;
    }
    if(!fill(u->renderer,(SDL_FRect){mode_x-s,source.y,s,source.h},(SDL_Color){91,76,41,163}))return false;
    float mx,my,density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(u->renderer));SDL_GetMouseState(&mx,&my);
    bool close_hover=!u->layout.suspended&&hit(u->layout.close,mx*density,my*density);
    if(!fill(u->renderer,u->layout.close,close_hover?(SDL_Color){158,119,48,38}:(SDL_Color){0,0,0,36})||
       !fill(u->renderer,(SDL_FRect){u->layout.close.x,u->layout.close.y,s,u->layout.close.h},(SDL_Color){109,88,43,168}))return false;
    /* Draw the multiplication-shaped close icon as strokes, independent of a
     * Text font's optional U+00D7 glyph. Its whole header cell is clickable. */
    SDL_FRect c=u->layout.close;float cx=c.x+c.w/2,cy=c.y+c.h/2,d=4*s;
    SDL_Color close_colour=close_hover?(SDL_Color){241,207,93,255}:(SDL_Color){170,169,159,255};
    if(!SDL_SetRenderDrawColor(u->renderer,close_colour.r,close_colour.g,close_colour.b,255)||
       !SDL_RenderLine(u->renderer,cx-d,cy-d,cx+d,cy+d)||!SDL_RenderLine(u->renderer,cx-d,cy+d,cx+d,cy-d))return false;
    float px=(low?11:16)*s,pt=(low?8:12)*s,pb=(low?13:18)*s;
    SDL_FRect area={body.x+px,body.y+pt,SDL_max(1,body.w-2*px),SDL_max(1,body.h-pt-pb)};
    size_t lines=SDL_clamp((int)(area.h/(u->cell_height+3*s)),1,SV_HISTORY_PAGE_MAX);
    if(sv_recall_set_page_lines(&u->recall,h,lines)!=SV_OK)return false;
    uint64_t revision=sv_message_history_revision(h);
    if(u->recall.following)u->unread=0;
    else if(revision!=u->unread_revision)
        u->unread+=sv_recall_count_since(&u->recall,h,u->unread_revision);
    u->unread_revision=revision;
    u->layout.unread=u->unread;u->layout.latest=(SDL_FRect){0};
    if(u->unread||!u->recall.following){
        u->layout.latest=(SDL_FRect){b.x+(b.w-184*s)/2,body.y+body.h-37*s,184*s,27*s};}
    SvRecallRow rows[SV_HISTORY_PAGE_MAX];size_t count=sv_recall_rows(&u->recall,h,rows,u->recall.page_lines);
    size_t span=sv_recall_scroll_span(&u->recall);
    u->layout.scrollbar=(SDL_FRect){0};u->layout.scroll_thumb=(SDL_FRect){0};
    if(span){
        u->layout.scrollbar=(SDL_FRect){body.x+body.w-8*s,body.y+3*s,5*s,body.h-6*s};
        SDL_FRect track=u->layout.scrollbar;
        float thumb=SDL_max(20*s,track.h*u->recall.page_lines/u->recall.row_count);
        thumb=SDL_min(track.h,thumb);
        float fraction=1.f-(float)sv_recall_scroll_row(&u->recall)/span;
        u->layout.scroll_thumb=(SDL_FRect){track.x,track.y+fraction*(track.h-thumb),track.w,thumb};
        if(!fill(u->renderer,track,(SDL_Color){5,7,5,255})||!fill(u->renderer,u->layout.scroll_thumb,(SDL_Color){109,88,46,255}))return false;
        area.w-=6*s;
    }else u->scroll_drag=false;
    SDL_Rect clip={(int)area.x,(int)area.y,(int)area.w,(int)area.h};SDL_SetRenderClipRect(u->renderer,&clip);
    for(size_t i=0;i<count;++i){const MessageVisual *v=visual(u,rows[i].text,rows[i].highlighted,rows[i].initial_color,rows[i].occurrence.id,u->recall.horizontal);
        float y=area.y+(count-1-i)*(u->cell_height+3*s);
        size_t cols=SDL_max(1,(int)(area.w/u->cell_width));
        if(!glyph_line(u,v,0,SDL_min(v->count,cols),area.x,y)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
        if(rows[i].repetitions>1){char suffix[40];snprintf(suffix,sizeof(suffix)," (x%zu)",rows[i].repetitions);
            size_t counter_room=cols>strlen(suffix)?cols-strlen(suffix):0;
            float sx=area.x+SDL_min(SDL_min(v->count,(size_t)72),counter_room)*u->cell_width;
            MessageVisual counter={0};counter.count=strlen(suffix);
            for(size_t j=0;j<counter.count;++j){counter.glyph[j]=(unsigned char)suffix[j];counter.colour[j]=1;}
            if(!glyph_line(u,&counter,0,counter.count,sx,y)){SDL_SetRenderClipRect(u->renderer,NULL);return false;}}}
    if(!count&&!label(u,"No messages recorded",area.x,area.y,(SDL_Color){145,151,135,255})){SDL_SetRenderClipRect(u->renderer,NULL);return false;}
    SDL_SetRenderClipRect(u->renderer,NULL);
    if(u->layout.latest.w){char latest[48];
        if(u->unread)snprintf(latest,sizeof(latest),"%zu NEW MESSAGES",u->unread);else SDL_strlcpy(latest,"LATEST",sizeof(latest));
        if(!history_button(u,u->layout.latest,latest,true))return false;}
    float button_width=b.w<400*s?45*s:narrow?67*s:78*s;
    u->layout.find=(SDL_FRect){foot.x+10*s,foot.y+6*s,button_width,27*s};
    u->layout.mark=(SDL_FRect){u->layout.find.x+button_width+4*s,foot.y+6*s,button_width,27*s};
    u->layout.regex=(SDL_FRect){u->layout.mark.x+button_width+4*s,foot.y+6*s,button_width,27*s};
    SvRecallQuery selected=sv_messages_ui_editing(u)?u->recall.query:u->recall.mark[0]?u->applied:SV_RECALL_QUERY_NONE;
    if(!history_button(u,u->layout.find,b.w<400*s?"/":"/ Find",selected==SV_RECALL_FIND)||
       !history_button(u,u->layout.mark,b.w<400*s?"=":"= Mark",selected==SV_RECALL_MARK)||
       !history_button(u,u->layout.regex,b.w<400*s?"r":"r Regex",selected==SV_RECALL_REGEX))return false;
    u->layout.query=(SDL_FRect){u->layout.regex.x+button_width+8*s,foot.y+6*s,
        SDL_max(1,foot.x+foot.w-10*s-(u->layout.regex.x+button_width+8*s)),27*s};
    if(sv_messages_ui_editing(u)){
        if(!fill(u->renderer,u->layout.query,(SDL_Color){0,0,0,87})||
           !fill(u->renderer,(SDL_FRect){u->layout.query.x,u->layout.query.y+u->layout.query.h-s,u->layout.query.w,s},(SDL_Color){141,113,56,255}))return false;
        const char *prompt=u->goto_query?"Line: ":u->recall.query==SV_RECALL_MARK?"Mark: ":u->recall.query==SV_RECALL_REGEX?"Regex: ":"Find: ";
        MessageVisual prefix={0},draft={0};prefix.count=strlen(prompt);draft.count=u->editor.length;
        for(size_t i=0;i<prefix.count;++i){prefix.glyph[i]=(unsigned char)prompt[i];prefix.colour[i]=1;}
        for(size_t i=0;i<draft.count;++i){draft.glyph[i]=(unsigned char)u->editor.bytes[i];draft.colour[i]=1;}
        float tx=u->layout.query.x+6*s,ty=u->layout.query.y+(u->layout.query.h-u->cell_height)/2;
        size_t columns=SDL_max(2,(int)((u->layout.query.w-12*s)/u->cell_width));
        u->query_prefix=SDL_min(prefix.count,columns-1);
        size_t body_columns=SDL_max((size_t)1,columns-u->query_prefix);
        u->query_scroll=u->editor.cursor>=body_columns?u->editor.cursor-body_columns+1:0;
        size_t until=SDL_min(draft.count,u->query_scroll+body_columns);
        SDL_Rect query_clip={(int)(u->layout.query.x+2*s),(int)(u->layout.query.y+2*s),(int)(u->layout.query.w-4*s),(int)(u->layout.query.h-4*s)};
        if(!SDL_SetRenderClipRect(u->renderer,&query_clip))return false;
        size_t selected_from=SDL_min(u->editor.anchor,u->editor.cursor),selected_to=SDL_max(u->editor.anchor,u->editor.cursor);
        selected_from=SDL_max(selected_from,u->query_scroll);selected_to=SDL_min(selected_to,u->query_scroll+body_columns);
        bool ok=true;
        if(selected_to>selected_from)ok=fill(u->renderer,(SDL_FRect){tx+(u->query_prefix+selected_from-u->query_scroll)*u->cell_width,ty,(selected_to-selected_from)*u->cell_width,u->cell_height},(SDL_Color){44,48,35,255});
        ok=ok&&glyph_line(u,&prefix,0,u->query_prefix,tx,ty)&&glyph_line(u,&draft,u->query_scroll,until,tx+u->query_prefix*u->cell_width,ty);
        float caret_x=tx+(u->query_prefix+u->editor.cursor-u->query_scroll)*u->cell_width;
        ok=ok&&SDL_SetRenderDrawColor(u->renderer,225,208,147,255)&&SDL_RenderLine(u->renderer,caret_x,u->layout.query.y+3*s,caret_x,u->layout.query.y+24*s);
        SDL_SetRenderClipRect(u->renderer,NULL);if(!ok)return false;
        if(!u->layout.suspended)sv_cursor_text(u->renderer,u->layout.query);
    }else if(u->feedback[0]&&!u->recall.error[0]&&!u->recall.evicted&&!u->hint[0]){if(!query_feedback(u))return false;
    }else{char footer[180];snprintf(footer,sizeof(footer),"%zu/%zu  offset %zu  %s",u->recall.position,u->recall.count,u->recall.horizontal,
        *u->recall.error?u->recall.error:u->recall.evicted?"Older messages removed":*u->hint?u->hint:"PgUp/PgDn  Home/End  #  Esc");
        if(!history_label(u,footer,u->layout.query,narrow?9:10,*u->recall.error?(SDL_Color){225,106,95,255}:(SDL_Color){142,149,141,255},false))return false;}
    return true;
}
bool sv_messages_ui_draw(SvMessagesUi *u,SvApp *app,SDL_Renderer *r,SvFont *font,SvAppView v,SDL_FRect panel,SDL_FRect bar,float scale,bool obscured)
{
    if(!u||!app)return false;SvMessageHistory *h=sv_app_message_history(app);if(!h)return true;
    if(u->generation!=v.generation){sv_recall_close(&u->recall);u->goto_query=false;u->scroll_drag=false;u->generation=v.generation;u->target_text_revision=UINT64_MAX;}
    if(!prepare(u,app,r,font,scale))return false;
    u->layout.panel=panel;u->layout.suspended=suspended(v)||obscured;
    /* A covering primary may omit only the feed, retaining this history
     * owner. Retire its old pointer regions along with the panel rectangle. */
    if(panel.w<1||panel.h<1)memset(u->layout.filters,0,sizeof(u->layout.filters));
    if(u->layout.suspended){u->input_suspended=true;u->scroll_drag=false;}
    else if(u->input_suspended){if(u->recall.open)input_boundary(u);u->input_suspended=false;}
    panel_sync(u,h);
    if(!draw_panel(u,h))return false;
    u->layout.topline=(SDL_FRect){0};
    const char *direction_prompt=sv_hud_direction_topline(v.direction);
    bool prompt=v.paused||v.target_interaction.active||direction_prompt;
    if((!u->recall.open||prompt)&&(!v.map_interaction.overview||v.paused)&&(!suspended(v)||prompt)){
        u->layout.topline=bar;
        if(!SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND)||!fill(r,bar,(SDL_Color){4,7,6,184})||
           !fill(r,(SDL_FRect){bar.x,bar.y+bar.h-scale,bar.w,scale},(SDL_Color){153,126,66,158}))return false;
        if(v.message_input.active&&!suspended(v)) {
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
                revision=UINT64_MAX/4+v.direction.command;
            }else if(v.map_interaction.locate){
                const char *status=v.map_interaction.status;
                snprintf(locate_caption,sizeof(locate_caption),"%s%s%s",
                    status,*status?locate_separator:"",locate_help);
                source=locate_caption;
                revision=UINT64_MAX/8-v.map_interaction.revision;
            }
            const MessageVisual *caption=visual(u,source,false,1,revision,v.generation);
            SDL_Rect clip={(int)(bar.x+12*scale),(int)bar.y,(int)SDL_max(1,bar.w-24*scale),(int)bar.h};SDL_SetRenderClipRect(r,&clip);
            size_t cols=SDL_max(1,(int)((bar.w-24*scale)/u->panel_cell_width));
            bool ok=glyph_run(u,caption,0,SDL_min(caption->count,cols),bar.x+12*scale,bar.y+(bar.h-u->panel_cell_height)/2,u->panel_cell_width,u->panel_cell_height);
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
                long column=(long)((x-u->layout.query.x-6*u->scale)/u->cell_width)-(long)u->query_prefix;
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
        if(y<u->layout.panel.y+32*u->scale&&x<u->layout.filters[0].x){
            open_history(u,app,h,u->layout.panel_kind,v.generation);}

        return true;
    }
    if(e->type==SDL_EVENT_MOUSE_WHEEL){x=e->wheel.mouse_x*density;y=e->wheel.mouse_y*density;if(hit(u->layout.panel,x,y)){
        size_t count=sv_message_history_count(h,u->layout.panel_kind);int shift=(int)(e->wheel.y*3);
        u->layout.panel_age=SDL_clamp((long)u->layout.panel_age+shift,0,count?(long)count-1:0);u->panel_anchor=0;u->panel_revision=0;panel_sync(u,h);return true;}}
    return false;
}
