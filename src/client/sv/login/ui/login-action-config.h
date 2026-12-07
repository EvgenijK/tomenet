#ifndef SV_LOGIN_ACTION_CONFIG_H
#define SV_LOGIN_ACTION_CONFIG_H

#include "ui/kit.h"

typedef struct {
    SvUiStyle submit, back;
    SDL_Color focus, glow, glow_hover;
    int size, tracking, focus_gap, glow_opacity, glow_hover_opacity, glow_height;
} SvLoginActionUi;

#endif
