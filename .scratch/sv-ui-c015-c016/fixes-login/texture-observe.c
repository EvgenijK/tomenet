#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <execinfo.h>
static unsigned failures,errors;
extern const char *__real_SDL_GetError(void);
extern void __real_SDL_DestroyTexture(SDL_Texture *);
void __wrap_SDL_DestroyTexture(SDL_Texture *t)
{
 bool was=strstr(__real_SDL_GetError(),"texture")!=NULL;
 __real_SDL_DestroyTexture(t);
 if(!was && strstr(__real_SDL_GetError(),"texture")) {
  fprintf(stderr,"TEXTURE_OBSERVE destroy=%p introduced error=%s caller=%p\n",(void *)t,__real_SDL_GetError(),__builtin_return_address(0));
  void *trace[12];int n=backtrace(trace,12);backtrace_symbols_fd(trace,n,2);
 }
}
extern bool __real_SDL_RenderTexture(SDL_Renderer *,SDL_Texture *,const SDL_FRect *,const SDL_FRect *);
bool __wrap_SDL_RenderTexture(SDL_Renderer *r,SDL_Texture *t,const SDL_FRect *s,const SDL_FRect *d)
{bool ok=__real_SDL_RenderTexture(r,t,s,d);if(!ok){++failures;fprintf(stderr,"TEXTURE_OBSERVE render FAILURE=%s caller=%p\n",__real_SDL_GetError(),__builtin_return_address(0));}return ok;}
extern bool __real_SDL_SetTextureAlphaMod(SDL_Texture *,Uint8);
bool __wrap_SDL_SetTextureAlphaMod(SDL_Texture *t,Uint8 a)
{bool ok=__real_SDL_SetTextureAlphaMod(t,a);if(!ok){++failures;fprintf(stderr,"TEXTURE_OBSERVE alpha FAILURE=%s\n",__real_SDL_GetError());}return ok;}
extern bool __real_SDL_SetTextureBlendMode(SDL_Texture *,SDL_BlendMode);
bool __wrap_SDL_SetTextureBlendMode(SDL_Texture *t,SDL_BlendMode b)
{bool ok=__real_SDL_SetTextureBlendMode(t,b);if(!ok){++failures;fprintf(stderr,"TEXTURE_OBSERVE blend FAILURE=%s\n",__real_SDL_GetError());}return ok;}
const char *__wrap_SDL_GetError(void)
{
 const char *e=__real_SDL_GetError();
 if(strstr(e,"texture") && !errors++)fprintf(stderr,"TEXTURE_OBSERVE first-query error=%s render_api_failures=%u\n",e,failures);
 return e;
}
extern bool __real_SDL_PollEvent(SDL_Event *);
bool __wrap_SDL_PollEvent(SDL_Event *e)
{
 bool okay=__real_SDL_PollEvent(e);
 if(okay&&e&&e->type==SDL_EVENT_KEY_DOWN&&e->key.key==SDLK_ESCAPE)
  fprintf(stderr,"TEXTURE_OBSERVE Escape polled render_api_failures=%u\n",failures);
 return okay;
}
