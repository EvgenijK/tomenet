#ifndef SV_FRAME_CONFIG_H
#define SV_FRAME_CONFIG_H

#include <SDL3/SDL_pixels.h>

typedef struct {
    SDL_Color rims[3], body, rule, border;
    SDL_FColor header_top, header_bottom;
} SvDialogFrameUi;

#endif
