#ifndef SV_ENDPOINT_SCENE_H
#define SV_ENDPOINT_SCENE_H
#include "login/ui/view.h"
#include "ui/font.h"
/* Optional owner-thread observer after rendering and before submission. Private
 * fields must be masked before an observer may inspect the frame. */
typedef struct {
    void *context;
    bool (*before_present)(void *context, SDL_Renderer *renderer);
} SvEndpointFrameObserver;
void sv_endpoint_observe_frames(SvEndpointFrameObserver observer);
void sv_endpoint_note_builtin_ui(SDL_Renderer *renderer);
bool sv_endpoint_draw(SDL_Renderer *renderer, SvFont *font,
                      const SvEndpoint *endpoint, const SvEndpointView *input, SvEndpointRenderMetrics *metrics);
bool sv_endpoint_render(SDL_Renderer *renderer, SvFont *font,
                        const SvEndpoint *endpoint, const SvEndpointView *input, SvEndpointRenderMetrics *metrics);
#endif
