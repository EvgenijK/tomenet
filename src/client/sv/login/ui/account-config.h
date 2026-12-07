#ifndef SV_ACCOUNT_LOGIN_CONFIG_H
#define SV_ACCOUNT_LOGIN_CONFIG_H

#include "login/ui/login-action-config.h"

typedef struct {
    int max_width, side_inset, short_height, compact_top, regular_top;
    int field_height, field_gap, text_inset, label_gap;
    int reveal_width, reveal_inset, reveal_size;
    int submit_gap, action_height, back_width, footer_height, footer_inset;
    int guide_width, tips_top, guide_intro_top, status_top, status_height;
    int intro_top, intro_step, heading_height, heading_inset, title_size;
    int body_size, label_size, help_size;
    int panel_radius, field_radius, field_focus_gap;
    float back_top, tip_step, guide_height;
    SvUiPaint panel, heading, footer, field;
    SvLoginActionUi action;
    SDL_Color field_focus, selection, caret, label, error;
    SDL_Color reveal, reveal_hot, guide, guide_hot, ornament;
} SvAccountLoginUi;

#endif
