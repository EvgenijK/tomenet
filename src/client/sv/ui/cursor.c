#include "ui/cursor.h"
#include "login/ui/scale.h"
#include <png.h>
#include "ui/cursors/images.h"

#define CURSOR_PROPERTY "sv.ui.nativeCursor"
SDL_COMPILE_TIME_ASSERT(cursor_styles, SDL_arraysize(cursor_styles)==SV_CURSOR_COUNT);
typedef struct {
    SDL_Cursor *frames[CURSOR_MAX_FRAMES];
    int size, attempted_size;
} SvCursorSet;
typedef struct {
    SvCursorSet sets[SV_CURSOR_COUNT];
    SvCursorKind selected, active;
    int size;
    bool waiting, was_waiting;
    Uint64 wait_since, busy_since;
} SvCursor;

static SvCursor *owner(SDL_Renderer *r)
{
    return r ? SDL_GetPointerProperty(SDL_GetRendererProperties(r),CURSOR_PROPERTY,NULL) : NULL;
}
static bool valid(SvCursorKind kind)
{return kind>=SV_CURSOR_NORMAL && kind<SV_CURSOR_COUNT;}
static void release(SvCursorSet *set)
{
    SDL_Cursor *active=SDL_GetCursor();
    for(unsigned i=0;i<CURSOR_MAX_FRAMES;++i){
        if(active && active==set->frames[i])SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(set->frames[i]);set->frames[i]=NULL;
    }
}
static void SDLCALL cleanup(void *unused,void *value)
{
    (void)unused;
    SvCursor *c=value;
    for(unsigned i=0;i<SV_CURSOR_COUNT;++i)release(&c->sets[i]);
    SDL_free(c);
}
void sv_cursor_open(SDL_Renderer *r)
{
    if(!r || owner(r))return;
    SvCursor *c=SDL_calloc(1,sizeof(*c));
    if(!c)return;
    /* SDL invokes cleanup on failure as well as at renderer destruction. */
    SDL_SetPointerPropertyWithCleanup(SDL_GetRendererProperties(r),CURSOR_PROPERTY,c,cleanup,NULL);
}
static SDL_Surface *surface(int size,SvCursorKind kind,unsigned frame)
{
    const SvCursorImage *images=cursor_styles[kind].images+frame*CURSOR_SOURCE_SIZES;
    unsigned index=0;
    while(index+1<CURSOR_SOURCE_SIZES && images[index].size<size)++index;
    png_image image={0};image.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&image,images[index].png,images[index].length))return NULL;
    image.format=PNG_FORMAT_RGBA;
    SDL_Surface *source=SDL_CreateSurface((int)image.width,(int)image.height,SDL_PIXELFORMAT_RGBA32);
    if(!source){png_image_free(&image);return NULL;}
    bool loaded=png_image_finish_read(&image,NULL,source->pixels,source->pitch,NULL)!=0;
    png_image_free(&image);
    if(!loaded){SDL_DestroySurface(source);return NULL;}
    if(source->w!=size){
        SDL_Surface *scaled=SDL_CreateSurface(size,size,SDL_PIXELFORMAT_RGBA32);
        SDL_SetSurfaceBlendMode(source,SDL_BLENDMODE_NONE);
        if(!scaled || !SDL_BlitSurfaceScaled(source,NULL,scaled,NULL,SDL_SCALEMODE_LINEAR)){
            SDL_DestroySurface(scaled);SDL_DestroySurface(source);return NULL;
        }
        SDL_DestroySurface(source);source=scaled;
    }
    return source;
}
static SDL_Cursor *pointer(SvCursor *c,SvCursorKind kind,unsigned frame)
{
    SvCursorSet *set=&c->sets[kind];
    if(set->attempted_size!=c->size){
        set->attempted_size=c->size;
        SvCursorSet next={0};
        const SvCursorStyle *style=&cursor_styles[kind];
        for(unsigned i=0;i<style->frames;++i){
            SDL_Surface *image=surface(c->size,kind,i);
            if(image){
                int hx=(int)SDL_roundf(c->size*style->hx/40.f);
                int hy=(int)SDL_roundf(c->size*style->hy/40.f);
                next.frames[i]=SDL_CreateColorCursor(image,hx,hy);
                SDL_DestroySurface(image);
            }
            if(!next.frames[i]){
                release(&next);
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"SV cursor %d unavailable: %s",kind,SDL_GetError());
                return set->frames[frame];
            }
        }
        release(set);SDL_memcpy(set->frames,next.frames,sizeof(set->frames));set->size=c->size;
    }
    return set->frames[frame];
}
void sv_cursor_begin(SDL_Renderer *r)
{
    sv_cursor_open(r);
    SvCursor *c=owner(r);if(!c)return;
    c->selected=SV_CURSOR_NORMAL;c->waiting=false;
    c->size=SDL_clamp((int)SDL_roundf(32*sv_login_display_scale(SDL_GetRenderWindow(r))),16,128);
    /* Prepare the disabled indicator before the first hover. Native cursor
     * creation can synchronously involve the display server; doing it on
     * entry made the first unavailable hover slower than subsequent ones. */
    (void)pointer(c,SV_CURSOR_UNAVAILABLE,0);
}
void sv_cursor_select(SDL_Renderer *r,SvCursorKind kind)
{SvCursor *c=owner(r);if(c && valid(kind))c->selected=kind;}
void sv_cursor_region(SDL_Renderer *r,SDL_FRect rect,SvCursorKind kind)
{
    SvCursor *c=owner(r);if(!c || !valid(kind) || rect.w<=0 || rect.h<=0)return;
    SDL_Window *window=SDL_GetRenderWindow(r);
    if(SDL_GetMouseFocus()!=window)return;
    float x,y,density=SDL_GetWindowPixelDensity(window);SDL_GetMouseState(&x,&y);
    x*=density;y*=density;
    if(x>=rect.x && x<rect.x+rect.w && y>=rect.y && y<rect.y+rect.h)c->selected=kind;
}
void sv_cursor_interactive(SDL_Renderer *r,SDL_FRect rect){sv_cursor_region(r,rect,SV_CURSOR_INTERACTIVE);}
void sv_cursor_text(SDL_Renderer *r,SDL_FRect rect){sv_cursor_region(r,rect,SV_CURSOR_TEXT);}
void sv_cursor_unavailable(SDL_Renderer *r,SDL_FRect rect){sv_cursor_region(r,rect,SV_CURSOR_UNAVAILABLE);}
void sv_cursor_wait(SDL_Renderer *r,bool waiting)
{SvCursor *c=owner(r);if(c)c->waiting=waiting;}
void sv_cursor_end(SDL_Renderer *r)
{
    SvCursor *c=owner(r);if(!c)return;
    Uint64 now=SDL_GetTicks();
    if(c->waiting && !c->was_waiting)c->wait_since=now;
    c->was_waiting=c->waiting;
    SvCursorKind kind=c->selected;
    if(c->waiting && (kind==SV_CURSOR_NORMAL || kind==SV_CURSOR_UNAVAILABLE))
        kind=now-c->wait_since>=200?SV_CURSOR_BUSY:SV_CURSOR_NORMAL;
    if(SDL_GetMouseFocus()!=SDL_GetRenderWindow(r))return;
    if(kind!=c->active){c->active=kind;if(kind==SV_CURSOR_BUSY)c->busy_since=now;}
    const SvCursorStyle *style=&cursor_styles[kind];
    unsigned frame=style->frames>1?(unsigned)((now-c->busy_since)/style->frame_ms%style->frames):0;
    SDL_Cursor *next=pointer(c,kind,frame);
    /* Decoration failure must not strand a busy/target pointer on an ordinary
     * scene. Fall back to the normal artwork, then the OS default. */
    if(!next && kind!=SV_CURSOR_NORMAL)next=pointer(c,SV_CURSOR_NORMAL,0);
    if(!next)next=SDL_GetDefaultCursor();
    if(SDL_GetCursor()!=next)SDL_SetCursor(next);
}
bool sv_cursor_draw_preview(SDL_Renderer *r,SvCursorKind kind,SDL_FRect rect)
{
    if(!r || !valid(kind) || rect.w<=0 || rect.h<=0)return false;
    const SvCursorStyle *style=&cursor_styles[kind];
    unsigned frame=style->frames>1?(unsigned)(SDL_GetTicks()/style->frame_ms%style->frames):0;
    SDL_Surface *image=surface(SDL_clamp((int)SDL_roundf(rect.w),16,256),kind,frame);
    if(!image)return false;
    SDL_Texture *texture=SDL_CreateTextureFromSurface(r,image);SDL_DestroySurface(image);
    bool ok=texture && SDL_RenderTexture(r,texture,NULL,&rect);
    SDL_DestroyTexture(texture);return ok;
}
