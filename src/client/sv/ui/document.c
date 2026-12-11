#include "ui/document.h"
#include "input/menu-key.h"
#include "ui/cursor.h"
#include "ui/frame.h"
#include "ui/kit.h"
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

typedef struct {
    SDL_FRect text, footer;
    int cw, ch, rows, columns, visible;
    float step;
} DocumentLayout;

static DocumentLayout document_layout(SvAppView view, SDL_FRect frame, float content_top,
    float scale, const SvDocumentLayoutUi *ui, int footer_inset, int cw, int ch, float step)
{
    float inset=ui->inset*scale;
    float footer=frame.y+frame.h-ui->footer_height*scale;
    SDL_FRect text={frame.x+inset,content_top,SDL_max(0,frame.w-2*inset),
        SDL_max(0,footer-content_top-ui->body_bottom*scale)};
    int rows=SDL_clamp(view.document->total-view.document->first,0,view.document->page_size);
    float footer_pad=footer_inset*scale;
    return (DocumentLayout){.text=text,
        .footer={frame.x+footer_pad,footer,SDL_max(0,frame.w-2*footer_pad),ui->footer_height*scale},
        .cw=cw,.ch=ch,.rows=rows,.columns=(int)(text.w/cw),
        .visible=SDL_min(rows,(int)(text.h/step)),.step=step};
}

static SDL_FRect centered_panel(SDL_FRect safe, float width, float height)
{
    float w=SDL_min(safe.w,width),h=SDL_min(safe.h,height);
    return (SDL_FRect){safe.x+(safe.w-w)/2,safe.y+(safe.h-h)/2,w,h};
}

static SDL_FRect inset_top(SDL_FRect area,float top)
{
    return (SDL_FRect){area.x,area.y+top,area.w,area.h-top};
}

static bool rule(SDL_Renderer *renderer, SDL_Color colour, float x, float y, float end_x, float end_y)
{
    return SDL_SetRenderDrawColor(renderer,colour.r,colour.g,colour.b,colour.a)&&
        SDL_RenderLine(renderer,x,y,end_x,end_y);
}

static bool inspect_panel(SvDocumentViewport *viewport, SDL_Renderer *renderer, SvFont *font,
    SvDocumentCache *cache, SvAppView view, SDL_FRect safe, float scale, SvFontMetrics metrics,
    const SvServerDocumentsUi *config, const SvDialogFrameUi *frame)
{
    const SvDocument *document=view.document;
    const SvDocumentInspectUi *ui=&config->inspect;
    const SvDocumentLayoutUi *style=&ui->layout;
    float cell_scale=style->cell_scale_percent/100.f;
    int cw=SDL_max(1,(int)SDL_roundf(metrics.width*scale*cell_scale));
    int ch=SDL_max(1,(int)SDL_roundf(metrics.height*scale*cell_scale));
    float step=SDL_max(ch+style->line_gap*scale,style->minimum_line_height*scale);
    int frame_rows=SDL_min(document->total,document->rows-1);
    float header=style->header_height*scale, footer=style->footer_height*scale;
    float height=header+footer+SDL_max(ui->min_body_height*scale,ui->body_height_padding*scale+frame_rows*step);
    SDL_FRect box=centered_panel(safe,style->width*scale,height);
    float top=box.y+header;
    DocumentLayout layout=document_layout(view,box,top+ui->body_top*scale,scale,style,style->inset,cw,ch,step);
    if(box.h<=header+footer+scale || box.w<=header+(ui->title_inset+ui->title_gap)*scale ||
       box.w<=(ui->button_width+ui->button_right)*scale || layout.columns<1) return true;
    prepare_viewport(viewport,view,box,layout.rows,layout.visible);
    float bottom=layout.footer.y;
    SDL_FRect body={box.x+scale,top+scale,box.w-2*scale,bottom-top-scale};
    SDL_FRect cross={box.x+box.w-header,box.y+scale,header-scale,header-scale};
    float title_x=box.x+ui->title_inset*scale;
    SDL_FRect title={title_x,box.y,cross.x-title_x-ui->title_gap*scale,header};
    SDL_FRect cross_text={cross.x+ui->cross_text_x*scale,cross.y,
        cross.w-ui->cross_text_x*scale,cross.h};
    sv_cursor_interactive(renderer,cross);
    if(!sv_ui_dialog_frame(renderer,box,scale,header,frame)||
       !sv_ui_label_top(renderer,font,inset_top(title,style->title_top*scale),"OBJECT INFORMATION",
            ui->title_size,scale,style->title)||
       !sv_ui_label_top(renderer,font,inset_top(cross_text,ui->cross_text_y*scale),"×",
            ui->cross_size,scale,style->hint)||
       !rule(renderer,ui->cross_rule,cross.x,cross.y,cross.x,top)||
       !sv_ui_fill(renderer,body,ui->body))return false;
    for(float y=body.y+ui->stripe_start*scale;y<bottom;y+=ui->stripe_step*scale)
        if(!rule(renderer,ui->stripe,body.x,y,body.x+body.w,y))return false;
    if(!document->requested || (!document->lines[0].present && layout.rows))
        return sv_ui_label_top(renderer,font,layout.text,"Waiting for server",config->waiting_size,scale,style->hint);
    for(int row=0;row<layout.visible;++row) {
        int source=viewport->offset+row;
        bool name=!document->first&&!source;
        float y=layout.text.y+row*layout.step;
        if(!document->first&&!viewport->offset&&!name)y+=ui->name_gap*scale;
        if(!cells(renderer,font,&cache->lines[source],&document->lines[source],
            layout.text.x,y,view.document_input.column,layout.columns,layout.cw,layout.ch,true))return false;
        float separator=y+layout.ch+ui->name_rule_gap*scale;
        if(name&&!rule(renderer,ui->name_rule,layout.text.x,separator,layout.text.x+layout.text.w,separator))
            return false;
    }
    SDL_FRect button={box.x+box.w-(ui->button_right+ui->button_width)*scale,
        bottom+ui->button_top*scale,ui->button_width*scale,ui->button_height*scale};
    SDL_FRect button_text={button.x+ui->button_text_x*scale,bottom+ui->footer_text_top*scale,
        button.w-ui->button_text_x*scale,button.y+button.h-bottom-ui->footer_text_top*scale};
    SDL_FRect hint=inset_top(layout.footer,ui->footer_text_top*scale);
    hint.w=button.x-hint.x-ui->footer_text_gap*scale;
    sv_cursor_interactive(renderer,button);
    return rule(renderer,ui->footer_rule,box.x+scale,bottom,box.x+box.w-scale,bottom)&&
        sv_ui_box(renderer,button,ui->close.background,ui->close.border)&&
        sv_ui_label_top(renderer,font,button_text,"Close",config->hint_size,scale,ui->close.text)&&
        sv_ui_label_top(renderer,font,hint,"Any key or mouse button closes",config->hint_size,scale,style->hint);
}

static bool viewer_panel(SvDocumentViewport *viewport,SDL_Renderer *renderer,SvFont *font,
    SvDocumentCache *cache,SvAppView view,SDL_FRect safe,float scale,SvFontMetrics metrics,
    const SvServerDocumentsUi *config)
{
    const SvDocument *document=view.document;
    const SvDocumentViewerUi *ui=&config->viewer;
    const SvDocumentLayoutUi *style=&ui->layout;
    SDL_FRect box=centered_panel(safe,style->width*scale,ui->max_height*scale);
    float cell_scale=style->cell_scale_percent/100.f;
    int cw=SDL_max(1,(int)SDL_roundf(metrics.width*scale*cell_scale));
    int ch=SDL_max(1,(int)SDL_roundf(metrics.height*scale*cell_scale));
    float header=style->header_height*scale,body=box.y+header;
    float step=SDL_max(ch+style->line_gap*scale,style->minimum_line_height*scale);
    DocumentLayout layout=document_layout(view,box,body,scale,style,ui->footer_inset,cw,ch,step);
    if(box.h<=(style->header_height+style->footer_height)*scale || layout.columns<1) return true;
    if(!sv_ui_surface_with_rim(renderer,box,scale,ui->rim))return false;
    float x=layout.text.x, width=layout.text.w, rule_y=body-ui->rule_gap*scale;
    if(!rule(renderer,ui->rule,x,rule_y,x+width,rule_y))return false;
    float title_inset=ui->title_inset*scale;
    SDL_FRect title={box.x+title_inset,box.y,SDL_max(0,box.w-2*title_inset),header};
    int title_columns=(int)(title.w/cw);
    if(document->title.present) {
        if(title_columns>0&&!cells(renderer,font,&cache->title,&document->title,title.x,
            box.y+ui->server_title_top*scale,0,title_columns,layout.cw,layout.ch,true))return false;
    } else {
        if(!sv_ui_label_top(renderer,font,inset_top(title,style->title_top*scale),
            "Server information",ui->title_size,scale,style->title))return false;
    }
    prepare_viewport(viewport,view,box,layout.rows,layout.visible);
    if(!document->requested||(!document->lines[0].present&&
       (!document->title.present||document->total>0))) {
        if(!sv_ui_label_top(renderer,font,layout.text,"Waiting for server",
            config->waiting_size,scale,style->hint))return false;
    }
    for(int row=0;row<layout.visible;++row) {
        int source=viewport->offset+row;
        if(!cells(renderer,font,&cache->lines[source],&document->lines[source],x,body+row*layout.step,
            view.document_input.column,layout.columns,layout.cw,layout.ch,true))return false;
    }

    SvDocumentInputView input=view.document_input;
    bool dismiss_on_press=sv_document_dismiss_on_press(document);
    SDL_FRect footer_line=inset_top(layout.footer,ui->footer_line_gap*scale);
    if(!dismiss_on_press&&input.edit!=SV_DOCUMENT_EDIT_NONE) {
        const char *label=input.edit==SV_DOCUMENT_EDIT_GOTO?"Go to line":
            input.edit==SV_DOCUMENT_EDIT_REGEXP?"Regular expression":"Search text";
        if(!sv_ui_label_top(renderer,font,layout.footer,label,ui->editor_label_size,scale,style->title))return false;
        int fit=(int)(footer_line.w/cw)-1;
        if(fit<1||footer_line.h<ch)return true;
        size_t first=input.cursor>=(size_t)fit?input.cursor-(size_t)fit+1:0;
        SvDocumentLine draft={.present=true,.attr=TERM_L_WHITE};
        memcpy(draft.text,input.draft,sizeof(input.draft));
        float editor_x=footer_line.x,y=footer_line.y;
        size_t a=SDL_min(input.cursor,input.anchor),z=SDL_max(input.cursor,input.anchor);
        a=SDL_max(a,first);z=SDL_min(z,first+(size_t)fit);
        if(z>a) {
            SDL_FRect selected={editor_x+(a-first)*cw,y,(z-a)*cw,(float)ch};
            if(!sv_ui_fill(renderer,selected,ui->selection))return false;
        }
        float caret=editor_x+(input.cursor-first)*cw;
        return cells(renderer,font,&cache->draft,&draft,editor_x,y,(int)first,fit,cw,ch,false)&&
            rule(renderer,ui->caret,caret,y,caret,y+ch);
    }

    char position[80],bindings[128];
    long long start=(long long)document->first+viewport->offset;
    long long first=layout.visible?start+1:0,last=layout.visible?start+layout.visible:0;
    snprintf(position,sizeof(position),"%lld-%lld / %d   Column %d",
        first,SDL_max(first,last),document->total,input.column+1);
    if(dismiss_on_press) SDL_strlcpy(bindings,"Any key or mouse button closes",sizeof(bindings));
    else snprintf(bindings,sizeof(bindings),"Esc Close   Arrows / PgUp / PgDn   # Go to%s%s",
        input.search_available?"   s Search":"",input.regexp_available?"   r Regexp":"");
    return sv_ui_label_top(renderer,font,layout.footer,position,ui->position_size,scale,style->title)&&
        sv_ui_label_top(renderer,font,footer_line,bindings,config->hint_size,scale,style->hint);
}

bool sv_document_draw(SvDocumentViewport *viewport,SDL_Renderer *renderer,SvFont *font,
    uint64_t font_revision,SvAppView view,SDL_FRect safe,float scale,
    const SvServerDocumentsUi *config,const SvDialogFrameUi *frame)
{
    const SvDocument *document=view.document;
    viewport->bounds=(SDL_FRect){0};
    if(!document||safe.w<100||safe.h<100)return true;
    bool inspect=document->title.present&&sv_document_dismiss_on_press(document);
    /* SPECIAL_OTHER opens before the caption identifies the document.
     * The first item line supplies the total used to size the Inspect frame. */
    if(document->page_revision<=1&&!document->lines[0].present&&
       (!document->title.present||inspect)) {
        viewport->valid=false;
        return true;
    }
    SvDocumentCache *cache=document_cache(renderer,font,font_revision);
    if(!cache)return false;
    SvFontMetrics metrics;
    if(!sv_font_metrics(font,&metrics))return false;
    if(inspect)
        return inspect_panel(viewport,renderer,font,cache,view,safe,scale,metrics,config,frame);
    return viewer_panel(viewport,renderer,font,cache,view,safe,scale,metrics,config);
}

static int scroll_key(const SDL_KeyboardEvent *key)
{
    if(key->mod&(SDL_KMOD_CTRL|SDL_KMOD_SHIFT|SDL_KMOD_ALT|SDL_KMOD_GUI))return 0;
    switch(sv_menu_key(key->key)) {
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
