#include "ui/kit.h"
#include "ui/cursor.h"

int sv_ui_scroll_set(int value, int maximum)
{ return SDL_clamp(value,0,SDL_max(0,maximum)); }

SDL_FRect sv_ui_scroll_thumb(SDL_FRect track,int offset,int content,int viewport,float minimum)
{
    if(content<=viewport || track.h<=0)return (SDL_FRect){0};
    float height=SDL_min(track.h,SDL_max(minimum,track.h*viewport/content));
    float y=track.y+(track.h-height)*sv_ui_scroll_set(offset,content-viewport)/(content-viewport);
    return (SDL_FRect){track.x,y,track.w,height};
}
int sv_ui_scroll_drag(SDL_FRect track,SDL_FRect thumb,float pointer,float grab,int maximum)
{
    float travel=track.h-thumb.h;
    return travel>0?sv_ui_scroll_set((int)SDL_roundf((pointer-track.y-grab)*maximum/travel),maximum):0;
}

const SvUiControl *sv_ui_control_at(const SvUiControl *controls, size_t count, SDL_FPoint point)
{
    for (size_t i = 0; i < count; ++i) {
        SDL_FRect bounds = controls[i].bounds;
        if (controls[i].enabled && point.x >= bounds.x && point.x < bounds.x + bounds.w &&
            point.y >= bounds.y && point.y < bounds.y + bounds.h)
            return &controls[i];
    }
    return NULL;
}

bool sv_ui_control_enabled(const SvUiControl *controls, size_t count, int id)
{
    for (size_t i = 0; i < count; ++i) {
        if (controls[i].id == id) return controls[i].enabled;
    }
    return false;
}

int sv_ui_control_step(const SvUiControl *controls, size_t count, int focus, bool backwards)
{
    size_t index = 0;
    while (index < count && controls[index].id != focus) ++index;
    for (size_t i = 0; i < count; ++i) {
        if (backwards) index = index == 0 ? count - 1 : index - 1;
        else index = index + 1 < count ? index + 1 : 0;
        if (controls[index].enabled) return controls[index].id;
    }
    return focus;
}

static bool colour(SDL_Renderer *renderer, SDL_Color value)
{
    return SDL_SetRenderDrawColor(renderer, value.r, value.g, value.b, value.a);
}

bool sv_ui_fill(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color value)
{
    return colour(renderer, value) && SDL_RenderFillRect(renderer, &bounds);
}

bool sv_ui_outline(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color border)
{
    return colour(renderer, border) && SDL_RenderRect(renderer, &bounds);
}

bool sv_ui_box(SDL_Renderer *renderer, SDL_FRect bounds, SDL_Color background, SDL_Color border)
{
    return sv_ui_fill(renderer, bounds, background) &&
        sv_ui_outline(renderer, bounds, border);
}

bool sv_ui_gradient_horizontal(SDL_Renderer *r,SDL_FRect b,SDL_Color left,SDL_Color right)
{
    SDL_FColor a={left.r/255.f,left.g/255.f,left.b/255.f,left.a/255.f};
    SDL_FColor z={right.r/255.f,right.g/255.f,right.b/255.f,right.a/255.f};
    const SDL_Vertex vertices[]={{{b.x,b.y},a,{0}},{{b.x+b.w,b.y},z,{0}},
        {{b.x+b.w,b.y+b.h},z,{0}},{{b.x,b.y+b.h},a,{0}}};
    const int indices[]={0,1,2,0,2,3};
    return b.w<=0||b.h<=0||SDL_RenderGeometry(r,NULL,vertices,4,indices,6);
}
bool sv_ui_gradient_vertical(SDL_Renderer *r,SDL_FRect b,SDL_Color top,SDL_Color bottom)
{
    SDL_FColor a={top.r/255.f,top.g/255.f,top.b/255.f,top.a/255.f};
    SDL_FColor z={bottom.r/255.f,bottom.g/255.f,bottom.b/255.f,bottom.a/255.f};
    const SDL_Vertex vertices[]={{{b.x,b.y},a,{0}},{{b.x+b.w,b.y},a,{0}},
        {{b.x+b.w,b.y+b.h},z,{0}},{{b.x,b.y+b.h},z,{0}}};
    const int indices[]={0,1,2,0,2,3};
    return b.w<=0||b.h<=0||SDL_RenderGeometry(r,NULL,vertices,4,indices,6);
}

/* Small rounded marks are coverage-rasterized once per effective style/size.
 * The cached texture retains a fractional destination, so tree rows need not
 * snap their layout to output pixels. The renderer owns remaining textures. */
typedef struct {
    float diameter, outline, halo, glow;
    SDL_Color ink, background, shadow;
    bool filled;
} SvCircleKey;
typedef struct { SvCircleKey key; SDL_Texture *texture; int pixels; } SvCircleRaster;
typedef struct { SvCircleRaster rows[32]; unsigned next; } SvCircleCache;
static void SDLCALL circle_cache_free(void *unused,void *value)
{ (void)unused;SDL_free(value); }
void sv_ui_circle_reset(SDL_Renderer *r)
{
    SDL_PropertiesID props=SDL_GetRendererProperties(r);
    SvCircleCache *cache=SDL_GetPointerProperty(props,"sv.ui.circle-cache",NULL);
    if(!cache)return;
    for(size_t i=0;i<SDL_arraysize(cache->rows);++i)SDL_DestroyTexture(cache->rows[i].texture);
    SDL_ClearProperty(props,"sv.ui.circle-cache");
}
static void circle_over(float *red,float *green,float *blue,float *alpha,SDL_Color ink,float opacity)
{
    float a=ink.a/255.f*opacity,remaining=1-a;
    *red=ink.r/255.f*a+*red*remaining;*green=ink.g/255.f*a+*green*remaining;
    *blue=ink.b/255.f*a+*blue*remaining;*alpha=a+*alpha*remaining;
}
static SDL_Texture *circle_texture(SDL_Renderer *r,const SvCircleKey *key,int *pixels)
{
    float radius=key->diameter/2,outer=radius+key->halo;
    float sigma=key->glow/2,padding=key->halo+(sigma>0?3*sigma:0)+1;
    int size=(int)SDL_ceilf(key->diameter+2*padding);
    SDL_Surface *surface=SDL_CreateSurface(size,size,SDL_PIXELFORMAT_RGBA32);
    if(!surface)return NULL;
    const int samples=8;float center=size/2.f;
    for(int y=0;y<size;++y){
        unsigned char *p=(unsigned char *)surface->pixels+y*surface->pitch;
        for(int x=0;x<size;++x,p+=4){
            float red=0,green=0,blue=0,alpha=0;
            for(int sy=0;sy<samples;++sy)for(int sx=0;sx<samples;++sx){
                float dx=x+(sx+.5f)/samples-center,dy=y+(sy+.5f)/samples-center;
                float distance=SDL_sqrtf(dx*dx+dy*dy),a=0,cr=0,cg=0,cb=0;
                if(sigma>0){
                    float edge=SDL_max(0,distance-outer);
                    /* A blurred silhouette has about half coverage at its
                     * outside edge; full opacity produces a visible hard ring. */
                    circle_over(&cr,&cg,&cb,&a,key->shadow,.5f*SDL_expf(-edge*edge/(2*sigma*sigma)));
                }
                if(distance<outer)circle_over(&cr,&cg,&cb,&a,key->background,1);
                if(distance<radius){
                    SDL_Color ink=key->filled||distance>=radius-key->outline?key->ink:key->background;
                    circle_over(&cr,&cg,&cb,&a,ink,1);
                }
                red+=cr;green+=cg;blue+=cb;alpha+=a;
            }
            float count=samples*samples;
            p[0]=alpha>0?(Uint8)SDL_roundf(SDL_clamp(red/alpha,0,1)*255):0;
            p[1]=alpha>0?(Uint8)SDL_roundf(SDL_clamp(green/alpha,0,1)*255):0;
            p[2]=alpha>0?(Uint8)SDL_roundf(SDL_clamp(blue/alpha,0,1)*255):0;
            p[3]=(Uint8)SDL_roundf(SDL_clamp(alpha/count,0,1)*255);
        }
    }
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,surface);SDL_DestroySurface(surface);
    if(texture&&(!SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND)||
       !SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_LINEAR))){SDL_DestroyTexture(texture);return NULL;}
    *pixels=size;return texture;
}
static bool circle_same(const SvCircleKey *a,const SvCircleKey *b)
{
    return a->diameter==b->diameter&&a->outline==b->outline&&a->halo==b->halo&&a->glow==b->glow&&
        a->filled==b->filled&&!SDL_memcmp(&a->ink,&b->ink,sizeof(a->ink))&&
        !SDL_memcmp(&a->background,&b->background,sizeof(a->background))&&
        !SDL_memcmp(&a->shadow,&b->shadow,sizeof(a->shadow));
}
bool sv_ui_circle_draw(SDL_Renderer *r,SDL_FRect body,float outline,float halo,float glow,
    SDL_Color ink,SDL_Color background,SDL_Color shadow,bool filled)
{
    if(body.w<=0||body.h<=0)return true;
    float diameter=SDL_min(body.w,body.h);
    if(diameter>256||outline<0||halo<0||halo>96||glow<0||glow>96)return SDL_SetError("Invalid UI circle geometry");
    SvCircleKey key={0};key.diameter=diameter;key.outline=SDL_min(outline,diameter/2);
    key.halo=halo;key.glow=glow;key.ink=ink;key.background=background;key.shadow=shadow;key.filled=filled;
    SDL_PropertiesID props=SDL_GetRendererProperties(r);
    SvCircleCache *cache=SDL_GetPointerProperty(props,"sv.ui.circle-cache",NULL);
    if(!cache){
        cache=SDL_calloc(1,sizeof(*cache));if(!cache)return false;
        if(!SDL_SetPointerPropertyWithCleanup(props,"sv.ui.circle-cache",cache,circle_cache_free,NULL)){
            SDL_free(cache);return false;
        }
    }
    SvCircleRaster *raster=NULL;
    for(size_t i=0;i<SDL_arraysize(cache->rows);++i)
        if(cache->rows[i].texture&&circle_same(&cache->rows[i].key,&key)){raster=&cache->rows[i];break;}
    if(!raster){
        raster=&cache->rows[cache->next++%SDL_arraysize(cache->rows)];
        SDL_DestroyTexture(raster->texture);raster->texture=NULL;raster->key=key;
        raster->texture=circle_texture(r,&key,&raster->pixels);if(!raster->texture)return false;
    }
    SDL_FRect destination={body.x+body.w/2-raster->pixels/2.f,
        body.y+body.h/2-raster->pixels/2.f,raster->pixels,raster->pixels};
    return SDL_RenderTexture(r,raster->texture,NULL,&destination);
}

static bool label_draw(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value, bool centered, bool middle)
{
    if(!label||!*label||bounds.w<=0||bounds.h<=0)return true;
    SDL_Surface *surface = sv_font_render_surface(font, label, points, scale, value, false);
    if (!surface) return false;
    SDL_FRect source = {0, 0, SDL_min((float)surface->w, bounds.w),
        SDL_min((float)surface->h, bounds.h)};
    SDL_FRect dest = {bounds.x + (centered ? (bounds.w - source.w) / 2 : 0),
        bounds.y + (middle ? (bounds.h - source.h) / 2 : 0), source.w, source.h};
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    bool ok = texture && SDL_RenderTexture(renderer, texture, &source, &dest);
    SDL_DestroyTexture(texture);
    return ok;
}

bool sv_ui_label(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value, bool centered)
{
    return label_draw(renderer, font, bounds, label, points, scale, value, centered, true);
}

bool sv_ui_label_top(SDL_Renderer *renderer, SvFont *font, SDL_FRect bounds,
    const char *label, float points, float scale, SDL_Color value)
{
    if (bounds.w <= 0 || bounds.h <= 0) return true;
    return label_draw(renderer, font, bounds, label, points, scale, value, false, false);
}

bool sv_ui_label_right(SDL_Renderer *r,SvFont *font,SDL_FRect box,const char *label,
    float points,float scale,SDL_Color ink)
{
    if(!label||!*label||box.w<=0||box.h<=0)return true;
    int width,height;
    if(!sv_font_measure(font,label,points,scale,&width,&height,false))return false;
    float skip=SDL_max(0,box.w-width);box.x+=skip;box.w-=skip;
    return sv_ui_label(r,font,box,label,points,scale,ink,false);
}

const SvUiPaint *sv_ui_control_paint(const SvUiStyle *style, bool enabled, bool hover, bool keyboard_focus)
{
    if (!enabled) return &style->disabled;
    if (keyboard_focus) return &style->keyboard_focus;
    if (hover) return &style->hover;
    return &style->normal;
}

bool sv_ui_control_draw(SDL_Renderer *renderer, SvUiControl control, const SvUiStyle *style,
    bool hover, bool keyboard_focus, SDL_Color *text)
{
    const SvUiPaint *paint = sv_ui_control_paint(style, control.enabled, hover, keyboard_focus);
    if (control.enabled) sv_cursor_interactive(renderer, control.bounds);
    *text = paint->text;
    return sv_ui_box(renderer, control.bounds, paint->background, paint->border);
}
