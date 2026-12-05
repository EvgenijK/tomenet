#include "ui/map-renderer.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct SvMapRenderer {
    SDL_Renderer *renderer;
    SvFont *font;
    uint64_t generation;
    int width,height;
    SvResourceFilter filter;
    SDL_Texture *glyphs[257]; /* Numeric byte glyphs + unavailable graphics fallback. */
};
bool sv_map_geometry(SvMapGeometry *out,SDL_FRect area,float scale,int rows,int fw,int fh)
{
    if(!out || (rows!=22 && rows!=44) || fw<1 || fh<1 || !isfinite(scale) || scale<=0 ||
       !isfinite(area.x) || !isfinite(area.y) || !isfinite(area.w) || !isfinite(area.h) ||
       area.w<=0 || area.h<=0)return false;
    double left=ceil((double)area.x*scale),top=ceil((double)area.y*scale);
    double right=floor(((double)area.x+area.w)*scale),bottom=floor(((double)area.y+area.h)*scale);
    if(fabs(left)>1000000 || fabs(top)>1000000 || fabs(right)>1000000 || fabs(bottom)>1000000)return false;
    int width=(int)(right-left),height=(int)(bottom-top);
    int maxw=width/SV_MAP_COLUMNS,maxh=height/rows;
    if(maxw<1 || maxh<1)return false;
    double factor=fmin((double)maxw/fw,(double)maxh/fh);
    int cw=(int)floor(fw*factor+.5),ch=(int)floor(fh*factor+.5);
    if(cw<1)cw=1;
    if(ch<1)ch=1;
    if(cw>maxw)cw=maxw;
    if(ch>maxh)ch=maxh;
    if(cw>4096 || ch>4096)return false;
    *out=(SvMapGeometry){.bounds={(int)left+(width-cw*66)/2,(int)top+(height-ch*rows)/2,cw*66,ch*rows},
        .columns=66,.rows=rows,.cell_width=cw,.cell_height=ch,.output_scale=scale};
    return true;
}
static bool valid_geometry(const SvMapGeometry *g)
{
    return g && g->columns==66 && (g->rows==22 || g->rows==44) &&
        g->cell_width>0 && g->cell_width<=4096 && g->cell_height>0 && g->cell_height<=4096 &&
        g->bounds.x>=-1000000 && g->bounds.x<=1000000 &&
        g->bounds.y>=-1000000 && g->bounds.y<=1000000 &&
        g->bounds.w==g->columns*g->cell_width && g->bounds.h==g->rows*g->cell_height &&
        isfinite(g->output_scale) && g->output_scale>0;
}
bool sv_map_hit(const SvMapGeometry *g,float lx,float ly,int *x,int *y)
{
    if(!valid_geometry(g) || !isfinite(lx) || !isfinite(ly))return false;
    float left=g->bounds.x/g->output_scale,top=g->bounds.y/g->output_scale;
    float right=(g->bounds.x+g->bounds.w)/g->output_scale;
    float bottom=(g->bounds.y+g->bounds.h)/g->output_scale;
    if(lx<left || ly<top || lx>=right || ly>=bottom)return false;
    double px=(double)lx*g->output_scale-g->bounds.x,py=(double)ly*g->output_scale-g->bounds.y;
    /* The public input is float logical coordinates. Round-trip boundary values
     * can land just outside the pixel interval after multiplication. */
    px=fmax(0,fmin(px,g->bounds.w-0.000001));
    py=fmax(0,fmin(py,g->bounds.h-0.000001));
    if(x)*x=(int)(px/g->cell_width);
    if(y)*y=(int)(py/g->cell_height);
    return true;
}
SDL_FRect sv_map_cell_rect(const SvMapGeometry *g,int x,int y)
{
    if(!valid_geometry(g) || x<0 || x>=g->columns || y<0 || y>=g->rows)return (SDL_FRect){0};
    return (SDL_FRect){g->bounds.x+x*g->cell_width,g->bounds.y+y*g->cell_height,g->cell_width,g->cell_height};
}
SvMapRenderer *sv_map_renderer_create(void){return calloc(1,sizeof(SvMapRenderer));}
void sv_map_renderer_reset(SvMapRenderer *owner)
{
    if(!owner)return;
    for(unsigned i=0;i<257;++i)SDL_DestroyTexture(owner->glyphs[i]);
    memset(owner,0,sizeof(*owner));
}
void sv_map_renderer_destroy(SvMapRenderer *owner){sv_map_renderer_reset(owner);free(owner);}
static SDL_Color rgb(uint32_t v){return (SDL_Color){v>>16,v>>8,v,255};}
static bool fill(SDL_Renderer *r,const SDL_FRect *rect,SDL_Color color)
{return SDL_SetRenderDrawColor(r,color.r,color.g,color.b,color.a) && SDL_RenderFillRect(r,rect);}
static SDL_Surface *replacement(int width,int height)
{
    SDL_Surface *surface=SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32);
    if(!surface)return NULL;
    SDL_FillSurfaceRect(surface,NULL,SDL_MapSurfaceRGBA(surface,0,0,0,0));
    Uint32 ink=SDL_MapSurfaceRGBA(surface,255,255,255,255);
    SDL_Rect edges[4]={{0,0,width,1},{0,height-1,width,1},{0,0,1,height},{width-1,0,1,height}};
    SDL_FillSurfaceRects(surface,edges,4,ink);return surface;
}
static SDL_Texture *glyph(SvMapRenderer *owner,uint32_t id)
{
    unsigned slot=id>255?256:id;
    if(owner->glyphs[slot])return owner->glyphs[slot];
    SvFontMetrics metrics;
    if(!sv_font_metrics(owner->font,&metrics))return NULL;
    SDL_Surface *surface=NULL;
    const SDL_Color white={255,255,255,255};
    if(id>255 && !metrics.has_default) {
        /* Unavailable graphics identity is one visible cell, never a truncated
         * byte or a guessed Unicode mapping. */
        surface=replacement(owner->width,owner->height);
    } else {
        uint32_t numeric=id>255?metrics.default_id:id;
        surface=sv_font_render_glyph(owner->font,numeric,
            metrics.pcf?metrics.width:owner->width,metrics.pcf?metrics.height:owner->height,white,NULL);
        if(surface && metrics.pcf) {
            SvPreparedResource prepared={0};
            SvResourceResult result=sv_resource_prepare_coverage(surface,owner->width,owner->height,owner->filter,&prepared);
            SDL_DestroySurface(surface);surface=NULL;
            if(result==SV_RESOURCE_OK)surface=sv_resource_composite(&prepared,white,(SDL_Color){0,0,0,255});
            sv_resource_prepared_dispose(&prepared);
        }
    }
    if(!surface)return NULL;
    if(id>255) {
        bool visible=false;
        for(int y=0;y<surface->h && !visible;++y)for(int x=0;x<surface->w;++x) {
            Uint8 r,g,b,a;
            if(SDL_ReadSurfacePixel(surface,x,y,&r,&g,&b,&a) && a) {visible=true;break;}
        }
        if(!visible) {SDL_DestroySurface(surface);surface=replacement(owner->width,owner->height);}
        if(!surface)return NULL;
    }
    SDL_Texture *texture=SDL_CreateTextureFromSurface(owner->renderer,surface);
    SDL_DestroySurface(surface);
    if(texture)SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
    owner->glyphs[slot]=texture;return texture;
}
static bool visual(SvMapRenderer *owner,const SvMapVisual *v,const SDL_FRect *rect,SDL_Color color,
                   const SvMapRenderProvider *provider)
{
    if(!v->present)return true;
    if(v->solid)return fill(owner->renderer,rect,color);
    if(provider && provider->visual) {
        int result=provider->visual(provider->context,owner->renderer,v,rect,color);
        if(result)return result>0;
    }
    SDL_Texture *texture=glyph(owner,v->glyph);
    return texture && SDL_SetTextureColorMod(texture,color.r,color.g,color.b) &&
        SDL_RenderTexture(owner->renderer,texture,NULL,rect);
}
static SDL_Color colour(const SvMapRenderProvider *provider,const uint32_t *palette,
    unsigned char attr,int x,int y,bool terrain)
{
    if(provider && provider->colour)return provider->colour(provider->context,attr,x,y,terrain);
    return palette?rgb(palette[attr%16]):(SDL_Color){255,255,255,255};
}
bool sv_map_selection_draw(SDL_Renderer *renderer,const SvMapGeometry *g,int x,int y)
{
    SDL_FRect cell=sv_map_cell_rect(g,x,y);
    if(!renderer || cell.w<=0 || cell.h<=0)return false;
    int width=(int)cell.w,height=(int)cell.h,shortest=SDL_min(width,height);
    if(shortest<3)return true; /* No space for four corners and an open centre. */
    int thickness=(int)fminf(fmaxf(1,roundf(g->output_scale)),SDL_max(1,shortest/8));
    int outline=shortest>=9?SDL_max(1,thickness/2):0;
    int horizontal=SDL_max(thickness,(width-2*outline)/4);
    int vertical=SDL_max(thickness,(height-2*outline)/4);
    SDL_FRect strokes[8];
    for(int row=0;row<2;++row)for(int col=0;col<2;++col) {
        float left=cell.x+(col?width-outline-horizontal:outline);
        float top=cell.y+(row?height-outline-thickness:outline);
        int i=2*(row*2+col);
        strokes[i]=(SDL_FRect){left,top,horizontal,thickness};
        left=cell.x+(col?width-outline-thickness:outline);
        top=cell.y+(row?height-outline-vertical:outline);
        strokes[i+1]=(SDL_FRect){left,top,thickness,vertical};
    }
    /* The contrast under-stroke stays within this cell; sides and centre stay
     * open. Draw after game visuals so bright terrain cannot hide selection. */
    if(outline)for(int i=0;i<8;++i) {
        SDL_FRect shadow={strokes[i].x-outline,strokes[i].y-outline,
            strokes[i].w+2*outline,strokes[i].h+2*outline};
        if(!fill(renderer,&shadow,(SDL_Color){9,12,11,255}))return false;
    }
    for(int i=0;i<8;++i)if(!fill(renderer,&strokes[i],(SDL_Color){255,255,255,255}))return false;
    return true;
}
static bool indicator(SDL_Renderer *r,const SvMapGeometry *g,SvMapIndicator v)
{return !v.visible || sv_map_selection_draw(r,g,v.x,v.y);}
bool sv_map_renderer_draw(SvMapRenderer *owner,SDL_Renderer *renderer,const SvMap *map,const SvMapGeometry *g,
    SvFont *font,uint64_t generation,SvResourceFilter filter,const uint32_t palette[16],const SvMapRenderProvider *provider)
{
    if(!owner || !renderer || !map || !font || !valid_geometry(g) || sv_map_rows(map)!=g->rows)return false;
    if(owner->renderer!=renderer || owner->font!=font || owner->generation!=generation ||
       owner->width!=g->cell_width || owner->height!=g->cell_height || owner->filter!=filter) {
        sv_map_renderer_reset(owner);owner->renderer=renderer;owner->font=font;owner->generation=generation;
        owner->width=g->cell_width;owner->height=g->cell_height;owner->filter=filter;
    }
    float sx=1,sy=1;SDL_GetRenderScale(renderer,&sx,&sy);
    SDL_Rect oldclip;bool clipped=SDL_RenderClipEnabled(renderer);
    SDL_GetRenderClipRect(renderer,&oldclip);
    SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(renderer,&blend);
    Uint8 r,gc,b,a;SDL_GetRenderDrawColor(renderer,&r,&gc,&b,&a);
    bool ok=SDL_SetRenderScale(renderer,1,1) && SDL_SetRenderClipRect(renderer,&g->bounds) &&
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    for(int y=0;ok && y<g->rows;++y)for(int x=0;ok && x<g->columns;++x) {
        const SvMapCell *cell=sv_map_cell(map,x,y);SDL_FRect rect=sv_map_cell_rect(g,x,y);
        ok=fill(renderer,&rect,rgb(cell->background_rgb)) &&
            visual(owner,&cell->terrain,&rect,colour(provider,palette,cell->terrain.attribute,x,y,true),provider) &&
            visual(owner,&cell->foreground,&rect,colour(provider,palette,cell->foreground.attribute,x,y,false),provider);
    }
    if(provider && provider->direct)for(int y=0;ok && y<g->rows;++y)for(int x=0;ok && x<g->columns;++x) {
        SvMapCell direct={0};
        if(provider->direct(provider->context,x,y,&direct)) {
            SDL_FRect rect=sv_map_cell_rect(g,x,y);
            ok=fill(renderer,&rect,rgb(direct.background_rgb)) &&
                visual(owner,&direct.terrain,&rect,colour(provider,palette,direct.terrain.attribute,x,y,true),provider) &&
                visual(owner,&direct.foreground,&rect,colour(provider,palette,direct.foreground.attribute,x,y,false),provider);
        }
    }
    if(provider && provider->overlay)for(int y=0;ok && y<g->rows;++y)for(int x=0;ok && x<g->columns;++x) {
        SvMapVisual effect={0};
        if(provider->overlay(provider->context,x,y,&effect)) {
            SDL_FRect rect=sv_map_cell_rect(g,x,y);
            const SvMapCell *cell=sv_map_cell(map,x,y);
            SvMapCell displayed;
            if(provider->direct && provider->direct(provider->context,x,y,&displayed))cell=&displayed;
            if(effect.overlay_mode!=SV_MAP_OVER)ok=fill(renderer,&rect,rgb(cell->background_rgb));
            if(ok && effect.overlay_mode==SV_MAP_REPLACE_FOREGROUND)
                ok=visual(owner,&cell->terrain,&rect,colour(provider,palette,cell->terrain.attribute,x,y,true),provider);
            if(ok)ok=visual(owner,&effect,&rect,colour(provider,palette,effect.attribute,x,y,false),provider);
        }
    }
    /* Self state is retained for its future approved HTML visual; the rejected
     * historical A/B/C sketches do not become a new native self design. */
    SvMapIndicator target=sv_map_indicator(map,SV_MAP_TARGET);
    if(ok && !target.visible)ok=indicator(renderer,g,sv_map_indicator(map,SV_MAP_HOVER));
    if(ok)ok=indicator(renderer,g,target);
    SDL_SetRenderDrawColor(renderer,r,gc,b,a);SDL_SetRenderDrawBlendMode(renderer,blend);
    SDL_SetRenderScale(renderer,sx,sy);SDL_SetRenderClipRect(renderer,clipped?&oldclip:NULL);
    return ok;
}
