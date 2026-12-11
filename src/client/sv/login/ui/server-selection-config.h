#ifndef SV_SERVER_SELECTION_CONFIG_H
#define SV_SERVER_SELECTION_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int hint_top, list_top, row_height;
} SvServerListDensity;

typedef struct {
    int width, height, inset, center_offset, address_top, address_height;
    int action_bottom, action_height, cancel_width, connect_width, text_inset;
    SDL_Color shade, selection, caret, error;
    SvUiPaint frame;
    SvUiStyle field, cancel, connect;
} SvServerDirectUi;

typedef struct {
    int panel_width_offset, panel_min_width, panel_max_width, panel_radius;
    int compact_max_height, list_inset, list_bottom, row_gap, group_height;
    int row_radius, badge_inset, address_inset, column_gap;
    int door_size, door_inset, door_radius;
    float door_icon_inset;
    int hint_inset, hint_line_gap, hint_radius;
    SvServerListDensity compact, regular;
    SvUiPaint panel, badge, selected;
    SvUiStyle hint_key, card, door;
    SDL_Color muted, hint_text, group_title, group_rule, door_selected;
    SDL_Color detail, ping_online, player_count, players;
    SvServerDirectUi direct;
} SvServerSelectionUi;

#endif
