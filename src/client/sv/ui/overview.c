#include "ui/overview.h"
#include "ui/frame.h"
#include "input/map-interaction.h"
#include "login/ui/scale.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    SDL_Renderer *renderer;
    SvFont *font;
    SvResourceFilter filter;
    int glyph_width,glyph_height;
    SDL_Texture *glyphs[257];
} SvOverviewGlyphs;
typedef struct { unsigned char glyph,attribute;const char *label; } SvOverviewKey;
static const SvOverviewKey world_key[]={
    {'@',1,"You"},{'T',11,"Town"},{'>',1,"Dungeon"},{'<',1,"Tower"},
    {'.',7,"Waste"},{'.',5,"Grass"},{'*',5,"Woods"},{'#',5,"Thick woods"},
    {'%',10,"Swamp"},{'~',14,"Lake/river"},{',',15,"Coast"},{'%',6,"Ocean"},
    {'^',8,"Mountain"},{'^',4,"Volcano"},{'.',11,"Desert"},{'.',1,"Icy waste"}
};
struct SvOverviewUi {
    const SvOverviewUiConfig *config;
    SvOverviewLayout layout;
    uint64_t generation,epoch,entered_ns;
    SvOverviewFocus focus;
    int hover_x,hover_y;
    bool hover,open,suspended,viewport,layout_valid;
    uint64_t hint_until;
    SvOverviewGlyphs map_glyphs,key_glyphs;
    SDL_FRect key_items[16];
};
static SDL_Color rgb(uint32_t v){return (SDL_Color){v>>16,v>>8,v,255};}
static SDL_Color effect_colour(const SvMapEffects *effects,unsigned char attr,int x,int y,SvEffectScope scope)
{SvMapColour c=sv_map_effects_colour(effects,attr,x,y,scope);return (SDL_Color){c.r,c.g,c.b,255};}
SvOverviewInformation sv_overview_information(const SvOverviewView *v,const SvHud *hud)
{
    SvOverviewInformation info={0};
    if(v&&hud&&v->generation==hud->generation&&v->open&&v->ready&&v->world&&
        v->marker.available&&sv_hud_has(hud,SV_HUD_DEPTH)){
        info.current_sector_available=true;info.sector_known=hud->depth.x!=127;
        info.x=hud->depth.x;info.y=hud->depth.y;info.sector_colour=hud->depth.sector_colour;
        info.full_key=v->rows==SV_OVERVIEW_BIG_ROWS;
    }
    return info;
}
static bool fill(SDL_Renderer *r,SDL_FRect b,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderFillRect(r,&b);}
static bool rim(SDL_Renderer *r,SDL_FRect b,SDL_Color c)
{return SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a)&&SDL_RenderRect(r,&b);}
static bool text(SDL_Renderer *r,SvFont *font,float x,float y,float points,float scale,const char *value,SDL_Color c)
{
    if(!value||!*value)return true;
    SDL_Surface *s=sv_font_render_surface(font,value,points,scale,c,false);if(!s)return false;
    SDL_Texture *t=SDL_CreateTextureFromSurface(r,s);SDL_FRect b={x,y,s->w,s->h};SDL_DestroySurface(s);
    bool ok=t&&SDL_RenderTexture(r,t,NULL,&b);SDL_DestroyTexture(t);return ok;
}
static bool clipped_text(SDL_Renderer *r,SvFont *font,SDL_FRect area,float x,float y,
    float points,float scale,const char *value,SDL_Color colour)
{
    SDL_Rect old,clip={(int)area.x,(int)area.y,(int)area.w,(int)area.h};
    bool clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&old);
    if(clipped){SDL_Rect intersection;if(!SDL_GetRectIntersection(&old,&clip,&intersection))return true;clip=intersection;}
    bool ok=SDL_SetRenderClipRect(r,&clip)&&text(r,font,x,y,points,scale,value,colour);
    return SDL_SetRenderClipRect(r,clipped?&old:NULL)&&ok;
}
static bool centered_text(SDL_Renderer *r,SvFont *font,SDL_FRect area,float points,
    float scale,const char *value,SDL_Color colour)
{
    if(!value||!*value)return true;
    int width,height;if(!sv_font_measure(font,value,points,scale,&width,&height,false))return false;
    return clipped_text(r,font,area,area.x+(area.w-width)/2,area.y+(area.h-height)/2,
        points,scale,value,colour);
}
static SDL_FRect inset_band(SDL_FRect band, int inset, float scale)
{
    band.x += inset * scale;
    band.w -= 2 * inset * scale;
    return band;
}
SvOverviewUi *sv_overview_ui_create(const SvOverviewUiConfig *config)
{
    if (!config) return NULL;
    SvOverviewUi *ui = calloc(1, sizeof(*ui));
    if (ui) ui->config = config;
    return ui;
}
void sv_overview_ui_reset(SvOverviewUi *ui)
{if(ui){for(unsigned i=0;i<257;++i){SDL_DestroyTexture(ui->map_glyphs.glyphs[i]);
    SDL_DestroyTexture(ui->key_glyphs.glyphs[i]);}
    *ui=(SvOverviewUi){.config=ui->config};}}
void sv_overview_ui_destroy(SvOverviewUi *ui){if(ui){sv_overview_ui_reset(ui);free(ui);}}
void sv_overview_ui_invalidate_layout(SvOverviewUi *ui)
{
    ui->layout_valid=false;
    ui->hover=false;
}
const SvOverviewLayout *sv_overview_ui_layout(const SvOverviewUi *ui){return ui?&ui->layout:NULL;}
static bool inside(SDL_FRect b,float x,float y){return x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h;}
static bool input_suspended(const SvAppView *view)
{
    return view->paused || view->request.pending || view->quantity_active || view->quantity_completed ||
        view->temporary.store_open || view->temporary.document_open || view->temporary.sell_pending;
}

enum { OVERVIEW_CONTROL_COUNT = 4 };

static void overview_controls(const SvOverviewUi *ui, bool pending, bool suspended,
    SvUiControl controls[OVERVIEW_CONTROL_COUNT])
{
    /* The map is a keyboard focus stop. Its cell hits are handled separately. */
    controls[0] = (SvUiControl){.id=SV_OVERVIEW_FOCUS_MAP, .enabled=!suspended};
    for (size_t i = 0; i < SDL_arraysize(ui->config->modes); ++i) {
        SvOverviewFocus id = ui->config->modes[i];
        SDL_FRect bounds = id == SV_OVERVIEW_FOCUS_LOCAL ? ui->layout.local : ui->layout.world;
        controls[i+1] = (SvUiControl){.id=id, .bounds=bounds, .enabled=!suspended&&!pending};
    }
    controls[OVERVIEW_CONTROL_COUNT-1] = (SvUiControl){
        .id=SV_OVERVIEW_FOCUS_CLOSE, .bounds=ui->layout.close, .enabled=!suspended
    };
}

static void action(SvOverviewUi *ui,SvApp *app,uint64_t generation,SvMapAction kind,int x,int y)
{
    SvResult result=sv_app_map_action(app,generation,kind,x,y);
    ui->hint_until=result==SV_BUSY?SDL_GetTicks()+1200:0;
}

static void activate_control(SvOverviewUi *ui, SvApp *app, uint64_t generation, int id)
{
    SvMapAction kind = id == SV_OVERVIEW_FOCUS_LOCAL ? SV_MAP_OPEN_LOCAL :
        id == SV_OVERVIEW_FOCUS_WORLD ? SV_MAP_OPEN_WORLD : SV_MAP_CLOSE;
    action(ui, app, generation, kind, 0, 0);
}
static bool pointer_cell(const SvOverviewView *map,int x,int y)
{
    /* World replies include side padding and a one-cell frame. Match the
     * bounded selector's sector area, retaining unknown cells inside it. */
    return !map->world||(x>=8&&x<=71&&y>=1&&(unsigned)y+1<map->rows);
}
static SDL_FRect cell_rect(const SvOverviewLayout *l,int x,int y)
{return (SDL_FRect){l->cells.x+x*l->cell_width,l->cells.y+y*l->cell_height,l->cell_width,l->cell_height};}
static bool glyph(SvOverviewGlyphs *ui,SDL_Renderer *r,SvFont *font,SvGraphics *graphics,
    const SvMapVisual *visual,SDL_FRect rect,SDL_Color colour,SvResourceFilter filter)
{
    if(!visual->present)return true;if(visual->solid)return fill(r,rect,colour);
    int drawn=sv_graphics_draw(graphics,r,visual->glyph,&rect,colour,(SDL_Color){0,0,0,255});
    if(drawn)return drawn>0;
    int width=SDL_max(1,(int)ceilf(rect.w)),height=SDL_max(1,(int)ceilf(rect.h));
    if(ui->renderer!=r||ui->font!=font||ui->glyph_width!=width||ui->glyph_height!=height||ui->filter!=filter){
        for(unsigned i=0;i<257;++i){SDL_DestroyTexture(ui->glyphs[i]);ui->glyphs[i]=NULL;}
        ui->renderer=r;ui->font=font;ui->glyph_width=width;ui->glyph_height=height;ui->filter=filter;
    }
    unsigned slot=visual->glyph>255?256:visual->glyph;
    if(!ui->glyphs[slot]){
        SvFontMetrics m;if(!sv_font_metrics(font,&m))return false;
        if(slot==256&&!m.has_default)return rim(r,rect,colour);
        uint32_t id=slot==256?m.default_id:slot;
        SDL_Surface *s=sv_font_render_glyph(font,id,m.pcf?m.width:width,m.pcf?m.height:height,
            (SDL_Color){255,255,255,255},NULL);if(!s)return false;
        if(m.pcf){SvPreparedResource prepared={0};
            SvResourceResult result=sv_resource_prepare_coverage(s,width,height,filter,&prepared);
            SDL_DestroySurface(s);s=result==SV_RESOURCE_OK?sv_resource_composite(&prepared,
                (SDL_Color){255,255,255,255},(SDL_Color){0,0,0,255}):NULL;
            sv_resource_prepared_dispose(&prepared);if(!s)return false;
        }
        ui->glyphs[slot]=SDL_CreateTextureFromSurface(r,s);SDL_DestroySurface(s);
        if(!ui->glyphs[slot])return false;SDL_SetTextureBlendMode(ui->glyphs[slot],SDL_BLENDMODE_BLEND);
    }
    return SDL_SetTextureColorMod(ui->glyphs[slot],colour.r,colour.g,colour.b)&&
        SDL_RenderTexture(r,ui->glyphs[slot],NULL,&rect);
}
static bool button(const SvOverviewUi *ui, SDL_Renderer *r, SvFont *font, SvUiControl control,
    unsigned mode, float scale, bool hover)
{
    bool close = control.id == SV_OVERVIEW_FOCUS_CLOSE;
    bool local = control.id == SV_OVERVIEW_FOCUS_LOCAL;
    const char *label = close ? "x" : local ? "Local" : "World";
    bool selected = !close && (local ? mode == 0 : mode == 1);
    bool focused = (int)ui->focus == control.id;
    SDL_FRect b = control.bounds;
    const SvOverviewUiConfig *c = ui->config;
    SvUiStyle paint = selected ? c->selected : c->button;
    /* A focused overview control keeps its border while pointer hover can
     * still change the fill. The chosen map mode is independent of both. */
    if (hover) paint.keyboard_focus.background = paint.hover.background;
    if (focused) paint.disabled.border = paint.keyboard_focus.border;
    SDL_Color ink;
    return sv_ui_control_draw(r,control,&paint,hover,focused,&ink)&&
        clipped_text(r,font,b,b.x+c->button_inset*scale,b.y+c->button_top*scale,c->button_size,scale,label,ink);
}
static bool geometry(SvOverviewUi *ui,int width,int height,float s,const SvOverviewView *v,
    SvFont *font,SvFont *map_font,SvOverviewInformation info,bool has_notice,int columns)
{
    const SvOverviewUiConfig *c = ui->config;
    const SvOverviewContentUi *content = &c->content;
    float width_required = SDL_max(2*c->map_inset+1,
        c->mode_inset+2*c->mode_width+c->mode_gap+1);
    width_required = SDL_max(width_required, c->title_inset+c->close_width+1);
    width_required = SDL_max(width_required, SDL_max(2*content->notice.inset, 2*content->help.inset)+1);
    width_required = SDL_max(width_required, content->status_left+content->status.inset+1);
    s = SDL_min(s, width/(2*c->outer_margin+width_required));
    SvFontMetrics m={.width=8,.height=12};sv_font_metrics(map_font,&m);
    float margin=c->outer_margin*s,w=SDL_min((v&&v->world?c->world_width:c->local_width)*s,width-2*margin);
    unsigned rows=v&&v->rows?v->rows:24;
    float aspect=(float)m.width/SDL_max(1,m.height),key_height=c->legend_height*s;
    float line_height=0,key_y=0,key_inset=content->legend_inset*s,key_x=key_inset;
    if(info.full_key){
        int text_width,text_height;
        if(!sv_font_measure(font,"Thick woods",content->legend_size,s,&text_width,&text_height,false))return false;
        line_height=SDL_max(text_height,content->legend_icon*s)+content->legend_row_gap*s;
        for(unsigned i=0;i<SDL_arraysize(world_key);++i){
            if(!sv_font_measure(font,world_key[i].label,content->legend_size,s,&text_width,&text_height,false))return false;
            float item_width=content->legend_icon*s*aspect+content->legend_icon_gap*s+
                text_width+content->legend_column_gap*s;
            if(key_x>key_inset&&key_x+item_width>w-key_inset){key_x=key_inset;key_y+=line_height;}
            ui->key_items[i]=(SDL_FRect){key_x,key_y,item_width,line_height};key_x+=item_width;
        }
        key_height=key_y+line_height+(content->legend_top+content->legend_bottom)*s;
    }
    float current_height=info.current_sector_available?c->sector_height*s:0;
    float notice_height=has_notice?c->notice_height*s:0;
    float content_top=(c->header_height+c->mode_top_gap+c->mode_height+c->content_gap)*s;
    float reserved=key_height+current_height, fixed=content_top+notice_height+(c->status_height+c->help_height)*s;
    float inset=c->map_inset*s, grid_w=SDL_max(1,w-2*inset);
    float body=SDL_min(grid_w*rows/(columns*aspect)+reserved+2*inset,height-2*margin-fixed);
    body=SDL_max(reserved+2*inset+1,body);
    float h=body+fixed,x=(width-w)/2,y=(height-h)/2;
    SvOverviewLayout l={.window={x,y,w,h},.body={x,y+content_top+notice_height,w,body},
        .notice={x,y+content_top,w,notice_height},.columns=columns,.rows=rows,.scale=s};
    l.status=(SDL_FRect){x,l.body.y+body,w,c->status_height*s};
    l.help=(SDL_FRect){x,l.status.y+l.status.h,w,c->help_height*s};
    float map_height=SDL_max(1,body-reserved-2*inset);
    l.cell_width=SDL_min(grid_w/columns,map_height*aspect/rows);l.cell_height=l.cell_width/aspect;
    l.cells=(SDL_FRect){x+(w-l.cell_width*columns)/2,l.body.y+inset+(map_height-l.cell_height*rows)/2,
        l.cell_width*columns,l.cell_height*rows};
    l.key=(SDL_FRect){x,l.body.y+map_height+2*inset,w,key_height};
    l.current_sector=(SDL_FRect){x,l.key.y+key_height,w,current_height};
    if(info.full_key)for(unsigned i=0;i<SDL_arraysize(world_key);++i){
        ui->key_items[i].x+=l.key.x;ui->key_items[i].y+=l.key.y+content->legend_top*s;
    }
    l.close=(SDL_FRect){x+w-c->close_width*s,y,c->close_width*s,c->header_height*s};
    SDL_FRect first={x+c->mode_inset*s,y+(c->header_height+c->mode_top_gap)*s,c->mode_width*s,c->mode_height*s};
    SDL_FRect second=first;
    second.x+=(c->mode_width+c->mode_gap)*s;
    l.local=c->modes[0]==SV_OVERVIEW_FOCUS_LOCAL?first:second;
    l.world=c->modes[0]==SV_OVERVIEW_FOCUS_WORLD?first:second;
    ui->layout=l;
    return true;
}
bool sv_overview_ui_draw(SvOverviewUi *ui,SvApp *app,SDL_Renderer *r,SvFont *font,
    SvFont *map_font,SvGraphics *graphics,SvAppView view,float scale,SvResourceFilter filter)
{
    if(!ui||!app||!r)return false;
    SvMapInteractionView interaction=view.map_interaction;
    if(!interaction.overview){ui->open=false;ui->hover=false;ui->suspended=false;ui->layout_valid=false;return true;}
    if(!ui->open||ui->generation!=view.generation||ui->epoch!=interaction.epoch){
        ui->focus=SV_OVERVIEW_FOCUS_MAP;ui->hover=false;ui->hint_until=0;ui->entered_ns=SDL_GetTicksNS();
        ui->generation=view.generation;ui->epoch=interaction.epoch;ui->open=true;
    }
    const SvOverview *map=sv_app_overview(app);const SvOverviewView *v=sv_overview_view(map);
    bool suspended=input_suspended(&view);
    if(ui->suspended&&!suspended)ui->entered_ns=SDL_GetTicksNS();
    ui->suspended=suspended;
    ui->viewport=!interaction.pending && interaction.mode==0 && (!v || !v->open);
    SvOverviewView local={0};
    if(ui->viewport){
        SvMapIndicator self=sv_map_indicator(sv_app_map(app),SV_MAP_SELF);
        local=(SvOverviewView){.generation=view.generation,.open=true,.ready=true,
            .rows=(unsigned)sv_map_rows(sv_app_map(app)),
            .marker={.available=self.visible,.x=self.x,.y=self.y,.glyph='@',.attribute=1}};
        v=&local;
    }
    SvOverviewView presentation=v?*v:(SvOverviewView){0};
    if(!v||!v->open)presentation.world=interaction.mode==1;
    int width,height;if(!SDL_GetRenderOutputSize(r,&width,&height))return false;
    SvOverviewInformation info=sv_overview_information(v,&view.hud);
    if(!geometry(ui,width,height,scale,&presentation,font,map_font,info,view.notice[0]!=0,ui->viewport?SV_MAP_COLUMNS:SV_OVERVIEW_COLUMNS))return false;
    SvOverviewLayout *l=&ui->layout;const SvMapEffects *effects=sv_app_map_effects(app);
    const SvOverviewUiConfig *c=ui->config;
    const SvOverviewContentUi *content=&c->content;
    scale=l->scale;
    SDL_FRect header={l->window.x,l->window.y,l->window.w,c->header_height*scale};
    SDL_BlendMode old;SDL_GetRenderDrawBlendMode(r,&old);SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    SvUiControl controls[OVERVIEW_CONTROL_COUNT];
    overview_controls(ui, interaction.pending, suspended, controls);
    SDL_Window *window = SDL_GetRenderWindow(r);
    const SvUiControl *hovered = NULL;
    if (SDL_GetMouseFocus() == window) {
        SDL_FPoint point;
        SDL_GetMouseState(&point.x, &point.y);
        float density = SDL_GetWindowPixelDensity(window);
        point.x *= density;
        point.y *= density;
        hovered = sv_ui_control_at(controls, SDL_arraysize(controls), point);
    }
    bool ok=sv_ui_fill(r,(SDL_FRect){0,0,width,height},c->backdrop)&&
        sv_ui_surface_with_rim(r,l->window,scale,c->rims)&&
        sv_ui_outline(r,l->window,c->border)&&sv_ui_fill(r,header,c->header)&&
        clipped_text(r,font,(SDL_FRect){header.x,header.y,header.w-l->close.w,header.h},
            header.x+c->title_inset*scale,header.y+c->title_top*scale,c->title_size,scale,
            presentation.world?"WILDERNESS MAP":"LOCAL MINI-MAP",c->title);
    for (size_t i = 1; ok && i < SDL_arraysize(controls); ++i)
        ok = button(ui, r, font, controls[i], interaction.mode, scale, hovered == &controls[i]);
    ok = ok && fill(r,l->body,(SDL_Color){0,0,0,255});
    /* Session/local feedback belongs to this surface while it is open. Reserve
     * its own band so a notice cannot overlap the title, controls or map. */
    if(ok&&view.notice[0]){
        SDL_FRect band=l->notice;
        SDL_FRect area=inset_band(band,content->notice.inset,scale);
        ok=sv_ui_fill(r,band,c->band)&&
            clipped_text(r,font,area,area.x,band.y+content->notice.top*scale,content->notice.size,scale,
                view.notice,c->notice);
    }
    SDL_Rect oldclip;bool clipped=SDL_RenderClipEnabled(r);SDL_GetRenderClipRect(r,&oldclip);
    SDL_Rect clip={(int)l->body.x,(int)l->body.y,(int)l->body.w,(int)l->body.h};SDL_SetRenderClipRect(r,&clip);
    if(ok&&v&&v->ready){
        for(int y=0;ok&&y<l->rows;++y)for(int x=0;ok&&x<l->columns;++x){const SvMapCell *cell=ui->viewport?sv_map_cell(sv_app_map(app),x,y):sv_overview_cell(map,x,y);
            if(!cell)continue;SDL_FRect b=cell_rect(l,x,y);
            SvMapColour tc=sv_map_effects_colour(sv_app_map_effects(app),cell->terrain.attribute,x,y,SV_EFFECT_AUXILIARY);
            SvMapColour fc=sv_map_effects_colour(sv_app_map_effects(app),cell->foreground.attribute,x,y,SV_EFFECT_AUXILIARY);
            ok=fill(r,b,rgb(cell->background_rgb))&&glyph(&ui->map_glyphs,r,map_font,graphics,&cell->terrain,b,(SDL_Color){tc.r,tc.g,tc.b,255},filter)&&
                glyph(&ui->map_glyphs,r,map_font,graphics,&cell->foreground,b,(SDL_Color){fc.r,fc.g,fc.b,255},filter);
        }
        if(ok&&v->marker.available&&v->marker.x>=0&&v->marker.x<l->columns&&v->marker.y>=0&&v->marker.y<l->rows){
            SDL_FRect b=cell_rect(l,v->marker.x,v->marker.y);
            bool blink=(SDL_GetTicks()/100)%6<3;l->marker_blink=blink;
            SvMapVisual player={.glyph=blink?'@':v->marker.glyph,.attribute=blink?1:v->marker.attribute,.present=true};
            ok=glyph(&ui->map_glyphs,r,map_font,graphics,&player,b,
                effect_colour(effects,player.attribute,v->marker.x,v->marker.y,SV_EFFECT_AUXILIARY),filter);
        }
        if(ok&&ui->hover)ok=rim(r,cell_rect(l,ui->hover_x,ui->hover_y),(SDL_Color){102,238,232,230});
        if(ok&&ui->focus==SV_OVERVIEW_FOCUS_MAP)ok=rim(r,l->cells,(SDL_Color){224,189,84,190});
        if(ok&&interaction.selecting){SDL_FRect b=cell_rect(l,interaction.selection_x,interaction.selection_y);
            ok=rim(r,b,(SDL_Color){255,219,89,255});b.x+=scale;b.y+=scale;b.w-=2*scale;b.h-=2*scale;
            if(b.w>0&&b.h>0)ok=ok&&rim(r,b,(SDL_Color){255,219,89,255});}
        if(ok&&info.full_key){
            SvFontMetrics metrics={.width=8,.height=12};sv_font_metrics(map_font,&metrics);
            float gh=content->legend_icon*scale,gw=gh*metrics.width/SDL_max(1,metrics.height);
            for(unsigned i=0;ok&&i<SDL_arraysize(world_key);++i){
                SDL_FRect item=ui->key_items[i],g={item.x,item.y+(item.h-gh)/2,gw,gh};
                SvMapVisual visual={.glyph=world_key[i].glyph,.attribute=world_key[i].attribute,.present=true};
                int tw,th;ok=sv_font_measure(font,world_key[i].label,content->legend_size,scale,&tw,&th,false)&&
                    glyph(&ui->key_glyphs,r,map_font,graphics,&visual,g,
                        effect_colour(effects,visual.attribute,0,0,SV_EFFECT_AUXILIARY),filter)&&
                    text(r,font,item.x+gw+content->legend_icon_gap*scale,item.y+(item.h-th)/2,content->legend_size,scale,
                        world_key[i].label,effect_colour(effects,1,0,0,SV_EFFECT_AUXILIARY));
            }
        }else if(ok)ok=centered_text(r,font,l->key,content->legend_size,scale,
            interaction.selecting?"@ player    [ ] selected sector":v->marker.available?"@ player":"",
            content->legend);
        if(ok&&info.current_sector_available){char current[80];
            if(info.sector_known)SDL_snprintf(current,sizeof(current),"Your Sector (%d, %d)",info.x,info.y);
            else SDL_strlcpy(current,"Your Sector (??, ?" "?)",sizeof(current));
            ok=centered_text(r,font,l->current_sector,content->sector_size,scale,current,
                effect_colour(effects,info.sector_colour,0,0,SV_EFFECT_AUXILIARY));
        }
    }else if(ok){
        const char *message=v&&v->receiving?"Loading mini-map data...":"Waiting for mini-map data...";
        int width,height;
        ok=sv_font_measure(font,message,content->waiting_size,scale,&width,&height,false);
        if(ok)ok=text(r,font,l->body.x+(l->body.w-width)/2,l->body.y+(l->body.h-l->key.h-height)/2,
            content->waiting_size,scale,message,content->waiting);
    }
    SDL_SetRenderClipRect(r,clipped?&oldclip:NULL);
    float status_y=l->status.y;char status[256],distance[32]="";
    if(ui->hint_until>SDL_GetTicks())SDL_strlcpy(status,"Map request busy - try again",sizeof(status));
    else if(interaction.selecting){
        if(info.sector_known)SDL_snprintf(status,sizeof(status),"Selector %d, %d   Offset %+d, %+d   Dist ",
            interaction.world_x,interaction.world_y,interaction.offset_x,interaction.offset_y);
        else SDL_snprintf(status,sizeof(status),"Offset %+d, %+d   Dist ",
            interaction.offset_x,interaction.offset_y);
        SDL_snprintf(distance,sizeof(distance),"%d",interaction.distance);
    }
    else if(ui->hover&&info.sector_known)
        /* Hover uses the same marker-relative world coordinates as selector;
         * wire cell indices include padding and run north-to-south. */
        SDL_snprintf(status,sizeof(status),"Sector %d, %d",
            info.x+ui->hover_x-v->marker.x,info.y-ui->hover_y+v->marker.y);
    else if(ui->hover&&v&&v->ready&&!v->world)
        SDL_snprintf(status,sizeof(status),"Map cell %d, %d",ui->hover_x,ui->hover_y);
    else SDL_strlcpy(status,ui->viewport?"Current viewport":interaction.pending?"Map transition pending...":v&&v->ready?"Complete server map":"Receiving server map",sizeof(status));
    SDL_FRect status_area=inset_band(l->status,content->status.inset,scale);
    float status_x=l->window.x+content->status_left*scale;
    status_y+=content->status.top*scale;
    ok=ok&&sv_ui_fill(r,l->status,c->band)&&
        clipped_text(r,font,status_area,status_x,status_y,content->status.size,scale,status,
            distance[0]?effect_colour(effects,1,0,0,SV_EFFECT_AUXILIARY):c->status);
    if(ok&&distance[0]){int width,height;ok=sv_font_measure(font,status,content->status.size,scale,&width,&height,false);
        if(ok)ok=clipped_text(r,font,status_area,status_x+width,status_y,content->status.size,scale,
            distance,effect_colour(effects,interaction.distance_attribute,0,0,SV_EFFECT_AUXILIARY));}
    bool selector_eligible=!ui->viewport && (interaction.mode==1||!view.hud.depth.town);
    char help[160];SDL_snprintf(help,sizeof(help),"%s%s%sM / Esc close",
        presentation.world?"Directions pan | ":"",selector_eligible?"s selector | ":"",
        ui->viewport?"":"5 / Space / r player | ");
    ok=ok&&sv_ui_fill(r,l->help,c->help_band)&&
        centered_text(r,font,inset_band(l->help,content->help.inset,scale),
            content->help.size,scale,help,c->hint)&&
        sv_ui_outline(r,l->window,c->border);
    SDL_SetRenderDrawBlendMode(r,old);
    ui->layout_valid=ok;
    return ok;
}
bool sv_overview_ui_event(SvOverviewUi *ui,SvApp *app,SDL_Renderer *r,const SDL_Event *event)
{
    if(!ui||!ui->open)return false;SvAppView v=sv_app_view(app);
    if(!v.map_interaction.overview||v.generation!=ui->generation||v.map_interaction.epoch!=ui->epoch)return false;
    if(input_suspended(&v)){ui->suspended=true;return false;}
    if(ui->suspended){ui->entered_ns=SDL_GetTicksNS();ui->suspended=false;ui->hover=false;}
    bool pointer=event->type==SDL_EVENT_MOUSE_MOTION||event->type==SDL_EVENT_MOUSE_BUTTON_DOWN||event->type==SDL_EVENT_MOUSE_BUTTON_UP||event->type==SDL_EVENT_MOUSE_WHEEL;
    if((pointer||event->type==SDL_EVENT_KEY_DOWN)&&event->common.timestamp&&event->common.timestamp<ui->entered_ns)return true;
    if(event->type==SDL_EVENT_WINDOW_MOUSE_LEAVE||event->type==SDL_EVENT_WINDOW_FOCUS_LOST){ui->hover=false;return false;}
    if(event->type==SDL_EVENT_KEY_DOWN&&event->key.repeat&&
       (event->key.key==SDLK_TAB||event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER))return true;
    SvUiControl controls[OVERVIEW_CONTROL_COUNT];
    overview_controls(ui, v.map_interaction.pending, false, controls);
    if(event->type==SDL_EVENT_KEY_DOWN&&event->key.key==SDLK_TAB){
        ui->focus=sv_ui_control_step(controls, SDL_arraysize(controls), ui->focus,
            (event->key.mod&SDL_KMOD_SHIFT)!=0);
        return true;
    }
    if(event->type==SDL_EVENT_KEY_DOWN&&(event->key.key==SDLK_RETURN||event->key.key==SDLK_KP_ENTER)&&ui->focus!=SV_OVERVIEW_FOCUS_MAP){
        if (sv_ui_control_enabled(controls, SDL_arraysize(controls), ui->focus))
            activate_control(ui, app, v.generation, ui->focus);
        return true;
    }
    if(!pointer)return false;
    if(!ui->layout_valid)return true;
    if(event->type==SDL_EVENT_MOUSE_WHEEL)return true;
    float density=SDL_GetWindowPixelDensity(SDL_GetRenderWindow(r));
    float x=(event->type==SDL_EVENT_MOUSE_MOTION?event->motion.x:event->button.x)*density;
    float y=(event->type==SDL_EVENT_MOUSE_MOTION?event->motion.y:event->button.y)*density;
    const SvOverviewView *map=sv_overview_view(sv_app_overview(app));
    ui->hover=event->type==SDL_EVENT_MOUSE_MOTION&&(ui->viewport||(map&&map->ready))&&inside(ui->layout.cells,x,y);
    if(ui->hover){
        ui->hover_x=(x-ui->layout.cells.x)/ui->layout.cell_width;
        ui->hover_y=(y-ui->layout.cells.y)/ui->layout.cell_height;
        ui->hover=ui->viewport||pointer_cell(map,ui->hover_x,ui->hover_y);
    }
    if(event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&!inside(ui->layout.window,x,y)){
        action(ui,app,v.generation,SV_MAP_CLOSE,0,0);return true;
    }
    if(event->type==SDL_EVENT_MOUSE_BUTTON_DOWN&&event->button.button==SDL_BUTTON_LEFT){
        const SvUiControl *control=sv_ui_control_at(controls,SDL_arraysize(controls),(SDL_FPoint){x,y});
        if(control){
            ui->focus=control->id;
            activate_control(ui,app,v.generation,control->id);
        }
        else if(!ui->viewport&&map&&map->ready&&inside(ui->layout.cells,x,y)){
            int sx=(x-ui->layout.cells.x)/ui->layout.cell_width;
            int sy=(y-ui->layout.cells.y)/ui->layout.cell_height;
            if(pointer_cell(map,sx,sy)){
                ui->focus=SV_OVERVIEW_FOCUS_MAP;action(ui,app,v.generation,SV_MAP_SELECT_CELL,sx,sy);
            }
        }
    }return true;
}
