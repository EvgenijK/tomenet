#include "login/ui/login-shell.h"
#include "login/servers/endpoint.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <assert.h>
#include <png.h>
#include <stdio.h>
#include <string.h>
static Uint64 tick=1000;
static SDL_FRect dest;
static unsigned background_draws;
static bool verbose=true, defer_worker;
static SDL_ThreadID main_thread;
static unsigned main_decodes;
extern bool __real_SDL_GetAtomicInt(SDL_AtomicInt *);
int __wrap_SDL_GetAtomicInt(SDL_AtomicInt *a) {return defer_worker?0:__real_SDL_GetAtomicInt(a);}
extern int __real_png_image_finish_read(png_imagep,png_const_colorp,void *,png_int_32,void *);
int __wrap_png_image_finish_read(png_imagep p,png_const_colorp b,void *o,png_int_32 st,void *c)
{if(SDL_GetCurrentThreadID()==main_thread)++main_decodes;return __real_png_image_finish_read(p,b,o,st,c);}
Uint64 __wrap_SDL_GetTicks(void) {return tick;}
extern bool __real_SDL_RenderTexture(SDL_Renderer *,SDL_Texture *,const SDL_FRect *,const SDL_FRect *);
bool __wrap_SDL_RenderTexture(SDL_Renderer *r,SDL_Texture *t,const SDL_FRect *s,const SDL_FRect *d)
{
 float w,h;if(SDL_GetTextureSize(t,&w,&h)&&w>1000&&h>600) {dest=*d;++background_draws;}
 return __real_SDL_RenderTexture(r,t,s,d);
}
static double render(SDL_Renderer *r,SvEndpoint *e)
{
 background_draws=0;
 Uint64 start=SDL_GetTicksNS();
 assert(sv_login_shell_render(r,e,NULL));assert(SDL_RenderPresent(r));
 double ms=(SDL_GetTicksNS()-start)/1000000.;
 if(verbose)printf("MOTION tick=%llu render_ms=%.3f bg=%u dest=%.4f,%.4f,%.4f,%.4f\n",(unsigned long long)tick,ms,background_draws,dest.x,dest.y,dest.w,dest.h);
 return ms;
}
int main(void)
{
 assert(SDL_Init(SDL_INIT_VIDEO)&&TTF_Init());main_thread=SDL_GetCurrentThreadID();
 SDL_Window *w=SDL_CreateWindow("motion",1024,768,0);assert(w);
 SDL_Renderer *r=SDL_CreateRenderer(w,"software");assert(r);
 assert(sv_login_shell_open_options(r,"lib",(SvLoginShellOptions){.background_selected=true,.background=0}));
 SvEndpoint e={0};e.phase=SV_ENDPOINT_LIST;
 render(r,&e);verbose=false;for(int i=0;i<599;++i) {tick+=50;render(r,&e);}verbose=true;tick+=50;
 defer_worker=true;render(r,&e);assert(background_draws==1);
 defer_worker=false;tick+=1;
 unsigned decodes=main_decodes;
 double rotation=render(r,&e);assert(background_draws==2 && main_decodes==decodes);tick+=(Uint64)rotation+16;render(r,&e);
 /* A delayed frame must not advance a slow decorative flight by seconds. */
 SDL_FRect before=dest;tick+=3000;render(r,&e);
 float jump=SDL_fabsf(dest.x-before.x)+SDL_fabsf(dest.y-before.y);
 printf("MOTION_RESULT rotation_ms=%.3f delayed_frame_jump=%.4f\n",rotation,jump);
 /* Reset starts a new pending bitmap. Resize invalidates its old blur kernel. */
 assert(sv_login_shell_reset(r));
 verbose=false;for(int i=0;i<599;++i) {tick+=50;render(r,&e);}
 assert(SDL_SetWindowSize(w,1500,1100));tick+=1;render(r,&e);
 unsigned after_resize=main_decodes;
 verbose=true;tick+=50;render(r,&e);assert(background_draws==1);
 assert(main_decodes==after_resize);
 verbose=false;for(int i=0;i<35 && background_draws==1;++i) {tick+=16;render(r,&e);}
 assert(background_draws==2 && main_decodes==after_resize);
 printf("MOTION_RESIZE no_stale_main_decode=1 rotations_resumed=1\n");
 assert(sv_login_shell_reset(r));
 SDL_DestroyRenderer(r);SDL_DestroyWindow(w);TTF_Quit();SDL_Quit();
 return rotation>50||jump>1?1:0;
}
