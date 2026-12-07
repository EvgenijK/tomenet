#ifndef SV_FRAME_CONFIG_H
#define SV_FRAME_CONFIG_H

#include "ui/kit.h"

typedef struct {
    SDL_Color rims[3], body, rule, border;
    SDL_FColor header_top, header_bottom;
} SvDialogFrameUi;

#endif
