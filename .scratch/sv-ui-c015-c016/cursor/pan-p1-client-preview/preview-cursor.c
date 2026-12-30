/* Scratch-only visual override of production ui/cursor.c. */
#include "ui/cursor.h"
#include "login/ui/scale.h"
#include <png.h>
#include "preview-images.h"

#define CURSOR_PROPERTY "sv.ui.nativeCursor"
/* Order matches ui/cursors/build.py. Later hit regions own overlapping pixels. */
enum { CURSOR_NORMAL, CURSOR_INTERACTIVE, CURSOR_TEXT, CURSOR_COUNT };
typedef struct {
    SDL_Cursor *pointers[CURSOR_COUNT];
    int size, attempted_size;
    unsigned selected;
} SvCursor;

static SvCursor *owner(SDL_Renderer *r)
{
    return r ? SDL_GetPointerProperty(SDL_GetRendererProperties(r),CURSOR_PROPERTY,NULL) : NULL;
}

static void release(SvCursor *c)
{
    SDL_Cursor *active=SDL_GetCursor();
    for(unsigned i=0;i<CURSOR_COUNT;++i){
        if(active && active==c->pointers[i])SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(c->pointers[i]);c->pointers[i]=NULL;
    }
}
static void SDLCALL cleanup(void *unused,void *value)
{
    (void)unused;
    SvCursor *c=value;release(c);SDL_free(c);
}
void sv_cursor_open(SDL_Renderer *r)
{
    if(!r || owner(r))return;
    SDL_SetWindowTitle(SDL_GetRenderWindow(r),"TomeNET SV - P1 A preview (hold Shift)");
    SDL_Log("P1 A cursor preview: grab by default; hold Shift for grabbing. No drag action is added.");
    SvCursor *c=SDL_calloc(1,sizeof(*c));
    if(!c)return;
    /* SDL invokes cleanup on failure as well as at renderer destruction. */
    SDL_SetPointerPropertyWithCleanup(SDL_GetRendererProperties(r),CURSOR_PROPERTY,c,cleanup,NULL);
}

static SDL_Cursor *create(int size,unsigned state)
{
    unsigned index=state;
    while(index+CURSOR_COUNT<SDL_arraysize(cursor_images) && cursor_images[index].size<size)index+=CURSOR_COUNT;
    png_image image={0};image.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&image,cursor_images[index].png,cursor_images[index].length))return NULL;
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
    int hx=(int)SDL_roundf(size*.5f);
    int hy=(int)SDL_roundf(size*.525f);
    SDL_Cursor *cursor=SDL_CreateColorCursor(source,hx,hy);
    SDL_DestroySurface(source);return cursor;
}
void sv_cursor_begin(SDL_Renderer *r)
{
    SvCursor *c=owner(r);if(!c)return;
    c->selected=CURSOR_NORMAL;
    int size=SDL_clamp((int)SDL_roundf(32*sv_login_display_scale(SDL_GetRenderWindow(r))),16,128);
    if(c->attempted_size==size)return;
    c->attempted_size=size;
    SDL_Cursor *pointers[CURSOR_COUNT]={0};
    for(unsigned i=0;i<CURSOR_COUNT;++i){
        pointers[i]=create(size,i);
        if(!pointers[i]){
            for(unsigned j=0;j<CURSOR_COUNT;++j)SDL_DestroyCursor(pointers[j]);
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"SV cursor unavailable: %s",SDL_GetError());return;
        }
    }
    release(c);SDL_memcpy(c->pointers,pointers,sizeof(pointers));c->size=size;
}
static void hit(SDL_Renderer *r,SDL_FRect rect,unsigned state)
{
    SvCursor *c=owner(r);if(!c || rect.w<=0 || rect.h<=0)return;
    SDL_Window *window=SDL_GetRenderWindow(r);
    if(SDL_GetMouseFocus()!=window)return;
    float x,y,density=SDL_GetWindowPixelDensity(window);SDL_GetMouseState(&x,&y);
    x*=density;y*=density;
    if(x>=rect.x && x<rect.x+rect.w && y>=rect.y && y<rect.y+rect.h)c->selected=state;
}
void sv_cursor_interactive(SDL_Renderer *r,SDL_FRect rect){hit(r,rect,CURSOR_INTERACTIVE);}
void sv_cursor_text(SDL_Renderer *r,SDL_FRect rect){hit(r,rect,CURSOR_TEXT);}
void sv_cursor_end(SDL_Renderer *r)
{
    SvCursor *c=owner(r);if(!c || SDL_GetMouseFocus()!=SDL_GetRenderWindow(r))return;
    /* Visual preview only. Modifier is observed; input is not consumed. */
    unsigned preview_state=(SDL_GetModState() & SDL_KMOD_SHIFT)?CURSOR_INTERACTIVE:CURSOR_NORMAL;
    SDL_Cursor *next=c->pointers[preview_state];
    if(next && SDL_GetCursor()!=next)SDL_SetCursor(next);
}
