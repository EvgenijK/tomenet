#ifndef SV_NATIVE_INPUT_H
#define SV_NATIVE_INPUT_H
#include <SDL3/SDL.h>
#include "app.h"
typedef struct {
    uint64_t generation, since_ns, pause_sequence;
    uint64_t direction_sequence, direction_since_ns;
    bool direction_active, direction_targeting, unfocused;
    SDL_Keymod latch;
    /* Live host restricts GAME dispatch; request/map owners retain precedence. */
    bool map_entry_only, repeated_text;
    unsigned char paired_keypad_text;
    SDL_WindowID paired_window;
    uint64_t paired_map_epoch;
    uint64_t paired_target_epoch;
    SvInputContext paired_context;
    SvResult last_result;
} SvNativeInput;
/* Call immediately after session creation, before polling SDL input. Old events
 * retain SDL timestamps and cannot be rebound to the replacement session. */
void sv_native_input_begin(SvNativeInput *input, SvApp *app);
/* Retire queued key/pointer events when a direction owner changes. */
bool sv_native_input_sync_direction(SvNativeInput *input, SvAppView view);
/* The return value classifies the event, not semantic success. The owner reads
 * last_result and retains/retries an event on BACKPRESSURE/BUSY; no hidden retry
 * or second queue is created here. */
/* Called only after the PAUSE frame was successfully presented. */
void sv_native_input_pause(SvNativeInput *input, SvAppView view, uint64_t now_ns);
bool sv_native_input(SvNativeInput *input, SvApp *app, const SDL_Event *event);
#endif
