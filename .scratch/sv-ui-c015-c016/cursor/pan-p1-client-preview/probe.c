/* Temporary native check of the actual preview cursor module and SDL lifetime. */
#include "ui/cursor.h"
#include <assert.h>
#include <stdio.h>

static void draw(SDL_Renderer *renderer)
{
    sv_cursor_begin(renderer);
    /* Preview intentionally overrides visual hit states in every scene. */
    sv_cursor_interactive(renderer,(SDL_FRect){0,0,640,480});
    sv_cursor_text(renderer,(SDL_FRect){0,0,640,480});
    sv_cursor_end(renderer);
    assert(SDL_RenderPresent(renderer));
}

int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window *window=SDL_CreateWindow("Invisible P1 A native check",640,480,0);
    assert(window);
    SDL_Renderer *renderer=SDL_CreateRenderer(window,"software");
    assert(renderer);
    SDL_WarpMouseInWindow(window,320,240);
    for(int i=0;i<10;++i){SDL_Event event;while(SDL_PollEvent(&event)){}SDL_Delay(10);}
    assert(SDL_GetMouseFocus()==window);
    sv_cursor_open(renderer);
    SDL_SetModState(SDL_KMOD_NONE);draw(renderer);
    SDL_Cursor *grab=SDL_GetCursor();assert(grab&&grab!=SDL_GetDefaultCursor());
    SDL_SetModState(SDL_KMOD_SHIFT);draw(renderer);
    SDL_Cursor *grabbing=SDL_GetCursor();
    assert(grabbing&&grabbing!=SDL_GetDefaultCursor()&&grabbing!=grab);
    SDL_SetModState(SDL_KMOD_NONE);draw(renderer);assert(SDL_GetCursor()==grab);
    SDL_SetModState(SDL_KMOD_SHIFT);draw(renderer);assert(SDL_GetCursor()==grabbing);
    SDL_DestroyRenderer(renderer);assert(SDL_GetCursor()==SDL_GetDefaultCursor());
    SDL_SetModState(SDL_KMOD_NONE);SDL_DestroyWindow(window);SDL_Quit();
    puts("PASS P1 A native grab/grabbing; Shift selection; preview hit override; renderer cleanup");
    return 0;
}
