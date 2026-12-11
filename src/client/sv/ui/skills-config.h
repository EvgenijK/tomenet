#ifndef SV_SKILLS_UI_CONFIG_H
#define SV_SKILLS_UI_CONFIG_H
#include "ui/frame-config.h"
#include "ui/kit.h"

typedef struct {
    int header_height, minimum_body_height, list_inset, row_inset, row_gap, column_gap;
    int header_inset, footer_inset, name_line_height;
    int prompt_label_width, prompt_inset, prompt_field_height;
    float height_ratio, row_height;
    SvUiStyle row, selected, close;
    SDL_Color row_tint, selected_left, selected_right, inner_border, selected_inner;
    SDL_Color count, footer_background;
} SvAbilitiesUiConfig;

typedef struct {
    SvAbilitiesUiConfig abilities;
    SvUiHelpStyle ability_help;
    char prose_font[128], node_font[128];
    int width, height, abilities_width, abilities_height, margin;
    int header_height, footer_height, prompt_height, pages_height;
    int inset, gap, ability_row_height, indent, key_width;
    float row_height, prose_size, leaf_outline, leaf_halo, leaf_glow;
    int table_header_height, tree_top, node_size, node_text_size, node_text_offset_y, leaf_size;
    int limit_width, points_width, progress_height, mechanics_gap, mechanics_padding, reason_height;
    int value_width, modifier_width, close_width, toggle_width;
    int text_size, title_size, small_size, detail_title_size, close_size, line_height;
    int detail_inset, detail_heading_height, mechanics_height, train_width, train_height;
    int scrollbar_width, scrollbar_minimum, study_width, badge_size, scroll_lines;
    float width_ratio, height_ratio, tree_ratio, unrelated_opacity;
    SvDialogFrameUi frame;
    SvUiStyle row, selected, button, field, train;
    SDL_Color backdrop, background, tree_background, divider, title, text, muted;
    SDL_Color green, gold, maxed, unavailable, zero, scroll_track, scroll_thumb;
    SDL_Color tree_line, tree_trained, tree_route, selected_end, trained_background, route_background;
    SDL_Color progress_background, progress_fill, reason, train_bottom;
    SDL_Color leaf_background, leaf_trained_glow, leaf_route_glow;
} SvSkillsUiConfig;
#endif
