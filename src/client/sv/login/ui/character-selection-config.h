#ifndef SV_CHARACTER_SELECTION_CONFIG_H
#define SV_CHARACTER_SELECTION_CONFIG_H

#include "login/ui/login-action-config.h"

typedef struct {
    int inset, heading_height, section_top, shortcuts_top, ornament_width;
    int list_top, list_bottom, list_gutter, scroll_width;
    int compact_row_width, compact_row_height, row_height, slot_height, row_gap, row_radius;
    int name_inset, row_end_inset, column_gap, mode_width, location_width;
    int wide_footer_width, compact_footer_height, footer_height, button_height, button_top;
    int button_gap, back_width, create_width, exclusive_width, play_width, hint_width;
    int title_size, subtitle_size, section_size, row_name_size, row_text_size, location_size;
    int badge_size, mode_size, hint_size, slot_text_inset;
    int panel_radius, notice_width, notice_height;
    SvUiPaint panel, heading, footer, shortcut, slot, exclusive_slot, level_badge, disabled_action;
    SvUiStyle row;
    SvLoginActionUi action;
    SDL_Color ornament, section, shortcut_label, selected_center, selected_left, selected_right, selected_border;
    SDL_Color row_detail, mode_border, mode_text, location, selected_location;
    SDL_Color row_key, slot_diamond, slot_mark, level_ring, scroll, hint;
} SvCharacterSelectionUi;

#endif
