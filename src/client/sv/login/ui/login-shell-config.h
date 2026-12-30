#ifndef SV_LOGIN_SHELL_CONFIG_H
#define SV_LOGIN_SHELL_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int top, bottom, hero_gap, hero_height;
} SvLoginShellDensityUi;

typedef struct {
    int compact_width, short_height;
    int panel_width_offset, panel_min_width, panel_max_width;
    int compact_hero_base, compact_hero_max, compact_links_reserve;
    float compact_hero_width_ratio;
    int logo_breakpoint, logo_width_offset, logo_wide_width;
    SvLoginShellDensityUi regular, short_window;
} SvLoginShellLayoutUi;

typedef struct {
    SvUiPaint panel, badge;
    SDL_Color date;
    int max_width, outer_margin, panel_gap, inset, top, bottom;
    int badge_width, badge_height, badge_inset, meta_top, meta_size, date_gap;
    int body_top, event_gap, divider_gap, divider_inset, empty_inset, empty_top, status_gap;
    int text_size;
    float line_step;
} SvChronicleUi;

typedef struct {
    SvUiStyle label;
    int compact_size, compact_gap, size, gap, left, top;
    int label_gap, label_top, label_size, hover_shift;
} SvLoginLinksUi;

typedef struct {
    SvUiPaint frame;
    int inset_x, inset_y, padding;
} SvMotdFrameUi;

typedef struct {
    SvUiPaint panel, error, notice;
    SvUiStyle action;
    SDL_Color shade, status, preparation_text;
    int inset, title_top, title_size, body_top, body_bottom, body_size, body_step, preparation_size;
    int panel_margin, contact_top, contact_height, contact_status_top, contact_status_height;
    int cancel_width, cancel_height, cancel_top, retry_top, retry_height, action_size;
    int character_body_top, character_footer, character_hint_bottom;
    int notice_inset, notice_bottom, notice_height, notice_top, notice_size;
} SvLoginStateUi;

typedef struct {
    SvUiStyle style;
    int right, bottom, width, height, text_inset, text_size;
} SvLoginExitUi;

typedef struct {
    SvUiPaint panel;
    SDL_Color background;
    int panel_radius;
    SvLoginExitUi exit_button;
    SvLoginShellLayoutUi layout;
    SvChronicleUi chronicle;
    SvLoginLinksUi links;
    SvMotdFrameUi motd;
    SvLoginStateUi states;
} SvLoginShellUi;

#endif
