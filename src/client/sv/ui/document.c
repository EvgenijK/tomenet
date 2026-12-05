#include "ui/document.h"
#include "ui/cursor.h"
#include "ui/hud.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    SvDocumentLine source;
    SDL_Texture *texture;
    int first, columns, cw, ch;
    bool valid;
} SvDocumentRaster;

typedef struct {
    SvFont *font;
    uint64_t font_revision;
    SvDocumentRaster title, lines[SV_DOCUMENT_ROWS], draft;
} SvDocumentCache;

static const char cache_property[] = "sv.document-raster-cache";

static void SDLCALL free_cache(void *userdata,void *value)
{
    (void)userdata;
    SDL_free(value); /* SDL owns the remaining textures when the renderer is destroyed. */
}

void sv_document_draw_reset(SDL_Renderer *renderer)
{
    SDL_PropertiesID properties=SDL_GetRendererProperties(renderer);
    SvDocumentCache *cache=SDL_GetPointerProperty(properties,cache_property,NULL);
    if(!cache)return;
    SDL_DestroyTexture(cache->title.texture);
    SDL_DestroyTexture(cache->draft.texture);
    for(size_t i=0;i<SDL_arraysize(cache->lines);++i)
        SDL_DestroyTexture(cache->lines[i].texture);
    SDL_ClearProperty(properties,cache_property);
}

static SvDocumentCache *document_cache(SDL_Renderer *renderer,SvFont *font,uint64_t revision)
{
    SDL_PropertiesID properties=SDL_GetRendererProperties(renderer);
    SvDocumentCache *cache=SDL_GetPointerProperty(properties,cache_property,NULL);
    if(cache&&(cache->font!=font||cache->font_revision!=revision)) {
        sv_document_draw_reset(renderer);
        cache=NULL;
    }
    if(!cache) {
        cache=SDL_calloc(1,sizeof(*cache));
        if(!cache||!SDL_SetPointerPropertyWithCleanup(properties,cache_property,cache,free_cache,NULL))
            return NULL;
        cache->font=font;
        cache->font_revision=revision;
    }
    return cache;
}

static SDL_Color document_colour(unsigned char attr)
{
    static const SDL_Color palette[16] = {
        {0,0,0,255},{240,240,232,255},{145,150,145,255},{230,144,65,255},
        {197,65,62,255},{69,160,89,255},{82,116,215,255},{159,119,75,255},
        {92,98,94,255},{245,245,245,255},{183,111,211,255},{235,209,92,255},
        {245,113,100,255},{135,223,131,255},{121,186,239,255},{207,174,120,255}
    };
    if (attr < 16) return palette[attr];
    switch (attr) {
    case TERM_POIS:case TERM_ACID:return palette[TERM_L_GREEN];
    case TERM_FIRE:case TERM_MULTI:return palette[TERM_L_RED];
    case TERM_ELEC:case TERM_COLD:return palette[TERM_L_BLUE];
    case TERM_LITE:return palette[TERM_YELLOW];
    case TERM_DARKNESS:return palette[TERM_L_DARK];
    default:return palette[TERM_L_WHITE];
    }
}

static int attribute(unsigned char code)
{
    static const char basic[] = "dwsorgbuDWvyRGBU";
    const char *found = strchr(basic, code);
    if (found) return (int)(found - basic);
    switch (code) {
    case 'p':return TERM_POIS;
    case 'f':return TERM_FIRE;
    case 'a':return TERM_ACID;
    case 'e':return TERM_ELEC;
    case 'c':return TERM_COLD;
    case 'L':return TERM_LITE;
    case 'm':return TERM_MULTI;
    case 'A':return TERM_DARKNESS;
    default:return -1;
    }
}

static bool caption(SDL_Renderer *renderer,SvFont *font,const char *label,float x,float y,
    float width,SDL_Color colour,float points,float scale)
{
    SDL_Surface *surface=sv_font_render_surface(font,label,points,scale,colour,false);
    if(!surface)return false;
    SDL_FRect source={0,0,SDL_min(width,(float)surface->w),(float)surface->h};
    SDL_FRect target={x,y,source.w,source.h};
    SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer,surface);
    SDL_DestroySurface(surface);
    bool ok=texture&&SDL_RenderTexture(renderer,texture,&source,&target);
    SDL_DestroyTexture(texture);
    return ok;
}

static bool cells(SDL_Renderer *renderer,SvFont *font,SvDocumentRaster *raster,const SvDocumentLine *line,
    float x,float y,int first,int columns,int cw,int ch,bool attributed)
{
    if(!line->present||!line->text[0])return true;
    SDL_FRect target={x,y,(float)(columns*cw),(float)ch};
    if(raster->valid&&raster->first==first&&raster->columns==columns&&
       raster->cw==cw&&raster->ch==ch&&raster->source.attr==line->attr&&
       !strcmp(raster->source.text,line->text))
        return !raster->texture||SDL_RenderTexture(renderer,raster->texture,NULL,&target);
    /* Scan from the start to carry colour state through the horizontal clip.
     * The offset follows legacy's source byte column. */
    unsigned char colour=line->attr,previous=colour,initial=colour;
    bool prefix=true;
    int count=0;
    SDL_Surface *row=SDL_CreateSurface(columns*cw,ch,SDL_PIXELFORMAT_RGBA32);
    if(!row)return false;
    bool ok=SDL_ClearSurface(row,0,0,0,0);
    for(int i=0;ok&&i<SV_DOCUMENT_TEXT_BYTES&&line->text[i]&&count<columns;++i) {
        unsigned char glyph=(unsigned char)line->text[i];
        int position=i;
        if(attributed&&glyph==255) {
            if(++i==SV_DOCUMENT_TEXT_BYTES||!(glyph=(unsigned char)line->text[i]))break;
            if(glyph==255)glyph='{';
            else if(glyph=='-'){previous=colour;colour=initial;continue;}
            else if(glyph=='.'){unsigned char swap=previous;previous=colour;colour=swap;continue;}
            else if(glyph=='%')continue;
            else {
                int next=attribute(glyph);
                if(next>=0) {
                    if(prefix)initial=(unsigned char)next;
                    previous=colour;colour=(unsigned char)next;continue;
                }
            }
        }
        prefix=false;
        if(position<first)continue;
        if(glyph!=' ') {
            SDL_Surface *shape=sv_font_render_glyph(font,glyph,cw,ch,document_colour(colour),NULL);
            SDL_Rect dest={count*cw,0,cw,ch};
            ok=shape&&SDL_BlitSurface(shape,NULL,row,&dest);
            SDL_DestroySurface(shape);
        }
        ++count;
    }
    SDL_Texture *texture=ok&&count?SDL_CreateTextureFromSurface(renderer,row):NULL;
    SDL_DestroySurface(row);
    if(!ok||(count&&!texture))return false;
    SDL_DestroyTexture(raster->texture);
    *raster=(SvDocumentRaster){.source=*line,.texture=texture,.first=first,.columns=columns,
        .cw=cw,.ch=ch,.valid=true};
    return !texture||SDL_RenderTexture(renderer,texture,NULL,&target);
}

static void prepare_viewport(SvDocumentViewport *viewport,SvAppView view,SDL_FRect bounds,
    int rows,int visible)
{
    const SvDocument *document=view.document;
    bool same=viewport->valid&&viewport->generation==view.generation&&
        viewport->sequence==view.temporary.document_sequence;
    if(!same) {
        *viewport=(SvDocumentViewport){.valid=true,.generation=view.generation,
            .sequence=view.temporary.document_sequence,.entered_ns=SDL_GetTicksNS()};
    }
    int limit=SDL_max(0,rows-visible);
    if(!same||viewport->page_revision!=document->page_revision||viewport->first!=document->first) {
        if(!same||viewport->preserve_for_page!=document->page_revision) {
            viewport->pinned_end=view.document_input.show_end;
            viewport->offset=0;
        }
        viewport->preserve_for_page=0;
    }
    viewport->offset=viewport->pinned_end?limit:SDL_min(viewport->offset,limit);
    viewport->limit=limit;
    viewport->bounds=bounds;
    viewport->page_revision=document->page_revision;
    viewport->first=document->first;
}

static bool inspect_panel(SvDocumentViewport *viewport, SDL_Renderer *renderer, SvFont *font,
    SvDocumentCache *cache, SvAppView view, SDL_FRect safe, float scale, SvFontMetrics metrics)
{
    const SvDocument *document = view.document;
    int rows = SDL_clamp(document->total-document->first,0,document->page_size);
    int cw = SDL_max(1,(int)SDL_roundf(metrics.width*scale*.9f));
    int ch = SDL_max(1,(int)SDL_roundf(metrics.height*scale*.9f));
    float step=SDL_max(ch+2*scale,18*scale),pad=20*scale;
    float w=SDL_min(safe.w,680*scale);
    int frame_rows=SDL_min(document->total,document->rows-1);
    float h=SDL_min(safe.h,77*scale+SDL_max(300*scale,46*scale+frame_rows*step));
    SDL_FRect frame={safe.x+(safe.w-w)/2,safe.y+(safe.h-h)/2,w,h};
    float left=frame.x+pad, width=frame.w-2*pad, top=frame.y+34*scale;
    float footer=frame.y+frame.h-43*scale, content=top+17*scale;
    int columns=(int)(width/cw);
    int visible=SDL_clamp((int)((footer-content-23*scale)/step),0,rows);
    prepare_viewport(viewport,view,frame,rows,visible);
    if(columns<1) return true;
    SDL_Color gold={229,195,84,255}, quiet={155,157,144,255};
    SDL_FRect body={frame.x+scale,top+scale,frame.w-2*scale,footer-top-scale};
    SDL_FRect cross={frame.x+w-34*scale,frame.y+scale,33*scale,33*scale};
    sv_cursor_interactive(renderer,cross);
    if(!sv_hud_modal_frame(renderer,frame,scale,34*scale)||
       !caption(renderer,font,"OBJECT INFORMATION",frame.x+11*scale,frame.y+10*scale,w-50*scale,gold,11,scale)||
       !caption(renderer,font,"×",cross.x+11*scale,cross.y+5*scale,cross.w,quiet,20,scale)||
       !SDL_SetRenderDrawColor(renderer,84,69,37,255)||
       !SDL_RenderLine(renderer,cross.x,cross.y,cross.x,top)||
       !SDL_SetRenderDrawColor(renderer,1,3,2,255)||!SDL_RenderFillRect(renderer,&body))return false;
    if(!SDL_SetRenderDrawColor(renderer,7,10,7,255))return false;
    for(float y=body.y+17*scale;y<footer;y+=18*scale)
        if(!SDL_RenderLine(renderer,body.x,y,body.x+body.w,y))return false;
    if(!document->requested || (!document->lines[0].present && rows))
        return caption(renderer,font,"Waiting for server",left,content,width,quiet,12,scale);
    for(int row=0;row<visible;++row) {
        int source=viewport->offset+row;
        bool name=!document->first&&!source;
        float y=content+row*step;
        if(!document->first&&!viewport->offset&&!name)y+=17*scale;
        if(!cells(renderer,font,&cache->lines[source],&document->lines[source],
            left,y,view.document_input.column,columns,cw,ch,true))return false;
        if(name&&(!SDL_SetRenderDrawColor(renderer,61,67,47,255)||
            !SDL_RenderLine(renderer,left,y+ch+7*scale,left+width,y+ch+7*scale)))return false;
    }
    float close=frame.x+frame.w-93*scale;
    SDL_FRect button={close,footer+7*scale,83*scale,28*scale};
    sv_cursor_interactive(renderer,button);
    return SDL_SetRenderDrawColor(renderer,78,66,40,255)&&
        SDL_RenderLine(renderer,frame.x+scale,footer,frame.x+frame.w-scale,footer)&&
        SDL_SetRenderDrawColor(renderer,17,19,14,255)&&SDL_RenderFillRect(renderer,&button)&&
        SDL_SetRenderDrawColor(renderer,101,83,45,255)&&SDL_RenderRect(renderer,&button)&&
        caption(renderer,font,"Close",close+24*scale,footer+13*scale,58*scale,quiet,11,scale)&&
        caption(renderer,font,"Any key or mouse button closes",left,footer+13*scale,close-left-8*scale,quiet,11,scale);
}

bool sv_document_draw(SvDocumentViewport *viewport,SDL_Renderer *renderer,SvFont *font,
    uint64_t font_revision,SvAppView view,
    SDL_FRect safe,float scale)
{
    const SvDocument *document=view.document;
    if(!document||safe.w<100||safe.h<100) {
        viewport->bounds=(SDL_FRect){0};
        return true;
    }
    bool inspect=document->title.present&&sv_document_dismiss_on_press(document);
    /* SPECIAL_OTHER opens before the caption identifies the document.
     * The first item line supplies the total used to size the Inspect frame. */
    if(document->page_revision<=1&&!document->lines[0].present&&
       (!document->title.present||inspect)) {
        viewport->valid=false;
        viewport->bounds=(SDL_FRect){0};
        return true;
    }
    SvDocumentCache *cache=document_cache(renderer,font,font_revision);
    if(!cache)return false;
    SvFontMetrics metrics;
    if(!sv_font_metrics(font,&metrics))return false;
    if(inspect)
        return inspect_panel(viewport,renderer,font,cache,view,safe,scale,metrics);
    float width=SDL_min(safe.w,1040*scale);
    float height=SDL_min(safe.h,760*scale),pad=18*scale;
    SDL_FRect box={safe.x+(safe.w-width)/2,safe.y+(safe.h-height)/2,width,height};
    if(!sv_hud_surface(renderer,box,scale))return false;
    int cw=SDL_max(1,(int)SDL_roundf(metrics.width*scale*.78f));
    int ch=SDL_max(1,(int)SDL_roundf(metrics.height*scale*.78f));
    int columns=(int)((width-2*pad)/cw);
    if(columns<1)return true;
    SDL_Color gold={223,189,99,255},muted={177,171,153,255};
    float x=box.x+pad,content_width=width-2*pad,body=box.y+55*scale,footer=box.y+box.h-54*scale;
    if(!SDL_SetRenderDrawColor(renderer,93,85,57,255)||
       !SDL_RenderLine(renderer,x,body-10*scale,box.x+width-pad,body-10*scale))return false;
    if(document->title.present) {
        if(!cells(renderer,font,&cache->title,&document->title,x,box.y+17*scale,0,columns,cw,ch,true))return false;
    } else if(!caption(renderer,font,"Server information",x,box.y+15*scale,content_width,gold,14,scale))return false;
    int rows=SDL_clamp(document->total-document->first,0,document->page_size);
    int visible=SDL_clamp((int)((footer-body-8*scale)/(ch+2*scale)),0,rows);
    prepare_viewport(viewport,view,box,rows,visible);
    if(!document->requested||(!document->lines[0].present&&
       (!document->title.present||document->total>0))) {
        if(!caption(renderer,font,"Waiting for server",x,body,content_width,muted,12,scale))return false;
    }
    for(int row=0;row<visible;++row) {
        int source=viewport->offset+row;
        if(!cells(renderer,font,&cache->lines[source],&document->lines[source],x,body+row*(ch+2*scale),
            view.document_input.column,columns,cw,ch,true))return false;
    }

    SvDocumentInputView input=view.document_input;
    bool dismiss_on_press=sv_document_dismiss_on_press(document);
    if(!dismiss_on_press&&input.edit!=SV_DOCUMENT_EDIT_NONE) {
        const char *label=input.edit==SV_DOCUMENT_EDIT_GOTO?"Go to line":
            input.edit==SV_DOCUMENT_EDIT_REGEXP?"Regular expression":"Search text";
        if(!caption(renderer,font,label,x,footer,content_width,gold,12,scale))return false;
        int fit=SDL_max(1,columns-1);
        size_t first=input.cursor>=(size_t)fit?input.cursor-(size_t)fit+1:0;
        SvDocumentLine draft={.present=true,.attr=TERM_L_WHITE};
        memcpy(draft.text,input.draft,sizeof(input.draft));
        float y=footer+21*scale;
        size_t a=SDL_min(input.cursor,input.anchor),z=SDL_max(input.cursor,input.anchor);
        a=SDL_max(a,first);z=SDL_min(z,first+(size_t)fit);
        if(z>a) {
            SDL_FRect selected={x+(a-first)*cw,y,(z-a)*cw,(float)ch};
            if(!SDL_SetRenderDrawColor(renderer,59,72,49,255)||!SDL_RenderFillRect(renderer,&selected))return false;
        }
        return cells(renderer,font,&cache->draft,&draft,x,y,(int)first,fit,cw,ch,false)&&
            SDL_SetRenderDrawColor(renderer,gold.r,gold.g,gold.b,gold.a)&&
            SDL_RenderLine(renderer,x+(input.cursor-first)*cw,y,x+(input.cursor-first)*cw,y+ch);
    }

    char position[80],bindings[128];
    long long start=(long long)document->first+viewport->offset;
    long long first=visible?start+1:0,last=visible?start+visible:0;
    snprintf(position,sizeof(position),"%lld-%lld / %d   Column %d",
        first,SDL_max(first,last),document->total,input.column+1);
    if(dismiss_on_press) SDL_strlcpy(bindings,"Any key or mouse button closes",sizeof(bindings));
    else snprintf(bindings,sizeof(bindings),"Esc Close   Arrows / PgUp / PgDn   # Go to%s%s",
        input.search_available?"   s Search":"",input.regexp_available?"   r Regexp":"");
    return caption(renderer,font,position,x,footer,content_width,gold,12,scale)&&
        caption(renderer,font,bindings,x,footer+21*scale,content_width,muted,11,scale);
}

static int scroll_key(const SDL_KeyboardEvent *key)
{
    if(key->mod&(SDL_KMOD_CTRL|SDL_KMOD_SHIFT|SDL_KMOD_ALT|SDL_KMOD_GUI))return 0;
    switch(key->key) {
    case SDLK_K:return key->mod&SDL_KMOD_CAPS?0:-1;
    case SDLK_J:return key->mod&SDL_KMOD_CAPS?0:1;
    case SDLK_UP:case SDLK_BACKSPACE:case SDLK_8:return -1;
    case SDLK_DOWN:case SDLK_RETURN:case SDLK_KP_ENTER:case SDLK_2:return 1;
    default:return 0;
    }
}

bool sv_document_scroll_event(SvDocumentViewport *viewport,SvApp *app,SvAppView view,
    SDL_Renderer *renderer,const SDL_Event *event,SvResult *result)
{
    const SvDocument *document=view.document;
    if(!document||view.paused||view.request.pending||view.document_input.edit!=SV_DOCUMENT_EDIT_NONE||
       !viewport->valid||!viewport->bounds.w||viewport->generation!=view.generation||
       viewport->sequence!=view.temporary.document_sequence||viewport->page_revision!=document->page_revision||
       viewport->first!=document->first||event->common.timestamp<viewport->entered_ns)return false;
    int last=SDL_max(0,document->total-document->page_size),delta=0;
    if(event->type==SDL_EVENT_MOUSE_WHEEL) {
        SDL_Window *window=SDL_GetRenderWindow(renderer);
        float density=SDL_GetWindowPixelDensity(window);
        SDL_FPoint point={event->wheel.mouse_x*density,event->wheel.mouse_y*density};
        if(!SDL_PointInRectFloat(&point,&viewport->bounds))return false;
        float wheel=event->wheel.y;
        if(event->wheel.direction==SDL_MOUSEWHEEL_FLIPPED)wheel=-wheel;
        delta=wheel>0?-3:wheel<0?3:0;
    }else if(event->type==SDL_EVENT_KEY_DOWN&&!sv_document_dismiss_on_press(document)) {
        delta=scroll_key(&event->key);
        /* Within the protocol's line range preserve existing keyboard paging.
         * At its limit, expose the portion of the page still below our frame. */
        if(!viewport->limit||(delta>0&&document->first<last)||
           (delta<0&&!viewport->offset))return false;
    }
    if(!delta)return false;
    int offset=SDL_clamp(viewport->offset+delta,0,viewport->limit);
    if(offset!=viewport->offset) {
        viewport->offset=offset;
        viewport->pinned_end=offset==viewport->limit;
    }else if(event->type==SDL_EVENT_MOUSE_WHEEL&&
             (delta>0?document->first<last:document->first>0)) {
        /* Beyond the loaded page, preserve the visible offset across the
         * ordinary server line request. Reversing never skips its overlap. */
        unsigned char key=delta>0?'j':'k';
        uint64_t next_page=document->page_revision+1;
        *result=sv_app_physical(app,view.generation,&key,1);
        if(*result==SV_OK)viewport->preserve_for_page=next_page;
    }
    return true;
}
