#ifndef SV_UI_CHARACTER_CREATION_CONFIG_H
#define SV_UI_CHARACTER_CREATION_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int name_size, header_size, gap;
    int base_width, adjustment_width, separator_width, current_width, buttons_width;
} SvCreationStatsDensityUi;

typedef struct {
    int compact_max_width, inset;
    SvCreationStatsDensityUi compact, regular;
} SvCreationStatsLayoutUi;

typedef struct {
    SDL_Color normal, selected;
} SvCreationNumberUi;

typedef struct {
    SDL_Color base, adjustment, negative_adjustment, recommendation, header_rule;
    SvCreationNumberUi current, minimum, maximum;
    int header_height, header_top, base_size, adjustment_size, current_size, recommendation_size, button_size;
} SvCreationStatTextUi;

typedef struct {
    SvUiPaint paint;
    SDL_Color positive;
    int width, height, gap, text_size, label_inset, value_width, text_top;
} SvCreationModifierUi;

typedef struct SvCreationLayoutUi {
    int max_width, outer_inset, inset, heading_height, summary_top;
    int compact_summary_width, summary_width, stage_gap, detail_gap, list_share;
    int footer_height, compact_footer_height, button_height, button_bottom;
    int back_width, continue_width, create_width;
    int name_width, name_height, random_width, random_gap, name_rules_top;
    int option_row_height, option_gap, card_min_height, stats_row_height;
    int stat_button_size, stat_button_gap;
    SvCreationStatsLayoutUi stats_table;
    int notice_width, notice_height, notice_inset, notice_button_width;
    int intro_size;
} SvCreationLayoutUi;

typedef struct {
    SvCreationLayoutUi layout;
    int panel_radius, option_radius, title_size, subtitle_size, stage_size;
    int note_size, hint_size, detail_inset, summary_inset, compact_summary_inset;
    SvUiPaint panel, heading, footer, summary, summary_stat, guidance, notice;
    SvUiPaint option_selected, card_selected, stat_selected;
    SvUiStyle option, card, stat_button, notice_back, notice_continue;
    SDL_Color ornament, muted, title, intro, error, disabled_label, card_copy, card_selected_copy;
    SDL_Color name_title, name_label, name_rules, name_hint, birth_hint;
    SDL_Color detail_rule, detail_title, detail_body;
    SDL_Color summary_corner, summary_end, summary_glow, summary_inner, summary_trim, summary_edge, summary_star;
    SDL_Color summary_label, summary_section, summary_rule, summary_row_rule, summary_stat_label;
    SDL_Color selected_mark, stat_rule, stat_mark, stat_header, stat_separator;
    SDL_Color notice_shade, notice_text;
    SvCreationStatTextUi stat_text;
    SvCreationModifierUi modifier;
    SDL_Color summary_name;
    int summary_name_size;
} SvCharacterCreationUi;

#endif
