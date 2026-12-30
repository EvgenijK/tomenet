#ifndef SV_UI_CURSOR_H
#define SV_UI_CURSOR_H
#include <SDL3/SDL.h>

typedef enum {
    SV_CURSOR_NORMAL, SV_CURSOR_INTERACTIVE, SV_CURSOR_TEXT, SV_CURSOR_TARGET,
    SV_CURSOR_GRAB, SV_CURSOR_GRABBING,
    SV_CURSOR_RESIZE_EW, SV_CURSOR_RESIZE_NS,
    SV_CURSOR_RESIZE_NWSE, SV_CURSOR_RESIZE_NESW,
    SV_CURSOR_UNAVAILABLE, SV_CURSOR_BUSY, SV_CURSOR_COUNT
} SvCursorKind;

/* Native pointers belong to the renderer's lifetime, including live handoff.
 * Optional decoration: failure leaves the system pointer available. */
void sv_cursor_open(SDL_Renderer *renderer);
/* One begin/end pair per complete scene. Hit regions use output pixels and
 * the same geometry/enabled conditions as the control's click handler. */
void sv_cursor_begin(SDL_Renderer *renderer);
void sv_cursor_interactive(SDL_Renderer *renderer, SDL_FRect pixels);
void sv_cursor_text(SDL_Renderer *renderer, SDL_FRect pixels);
void sv_cursor_unavailable(SDL_Renderer *renderer, SDL_FRect pixels);
/* A selected shape describes an existing input owner; it adds no action.
 * The preview uses these same native pointers for currently unused states. */
void sv_cursor_region(SDL_Renderer *, SDL_FRect pixels, SvCursorKind);
void sv_cursor_select(SDL_Renderer *, SvCursorKind);
/* Blocking wait only. A 200ms delay avoids transient cursor flashes. Enabled
 * controls (e.g. Back) keep their own pointer while they remain usable. */
void sv_cursor_wait(SDL_Renderer *, bool waiting);
void sv_cursor_end(SDL_Renderer *renderer);
/* Asset preview, without changing the native pointer. For the cursor gallery. */
bool sv_cursor_draw_preview(SDL_Renderer *, SvCursorKind, SDL_FRect pixels);
#endif
