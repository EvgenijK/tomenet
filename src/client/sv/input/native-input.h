#ifndef SV_NATIVE_INPUT_H
#define SV_NATIVE_INPUT_H
#include <SDL3/SDL.h>
#include "app.h"
typedef struct {
    uint64_t generation, epoch, pause_sequence;
    uint64_t direction_sequence;
    bool direction_active, direction_targeting, unfocused;
    SDL_Keymod latch;
    /* Live host restricts GAME dispatch; request/map owners retain precedence. */
    bool map_entry_only, repeated_text;
    unsigned char paired_keypad_text;
    SDL_WindowID paired_window;
    SvResult last_result;
} SvNativeInput;
/* Call after retiring the previous session's SDL input and before polling. */
void sv_native_input_begin(SvNativeInput *input, SvApp *app);
/* Reset transient input and invalidate a retained gesture from another owner. */
void sv_native_input_boundary(SvNativeInput *input);
/* Retire queued keyboard input at a change originating outside the key event. */
void sv_native_input_discard(SvNativeInput *input);
bool sv_native_input_sync_direction(SvNativeInput *input, SvAppView view);
/* Companion text must be retired before local UI shortcuts can claim it. */
bool sv_native_input_consume_companion(SvNativeInput *,const SDL_Event *);
/* The return value classifies the event, not semantic success. The owner reads
 * last_result and retains/retries an event on BACKPRESSURE/BUSY; no hidden retry
 * or second queue is created here. */
/* Called only after the PAUSE frame was successfully presented. */
void sv_native_input_pause(SvNativeInput *input, SvAppView view);
bool sv_native_document_press(SvAppView view, const SDL_Event *event);
bool sv_native_input(SvNativeInput *input, SvApp *app, const SDL_Event *event);
#endif
