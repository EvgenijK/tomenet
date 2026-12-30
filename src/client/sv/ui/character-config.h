#ifndef SV_CHARACTER_CONFIG_H
#define SV_CHARACTER_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int header_height, title_size, title_top, tab_size, body_size, underline_inset;
    SvUiStyle selected_tab;
} SvCharacterDensityUi;

typedef struct {
    int margin, maximum_width, minimum_height;
    float width_share, height_share, resists_height;
    int tab_width, compact_below, compact_minimum, title_reserve, close_width, dump_width;
    int summary_width, resists_width, widget_end, title_inset;
} SvCharacterLayoutUi;

typedef struct {
    float padding, top, row_step, section_gap, combat_gap, columns_ratio;
    int column_gap, detail_minimum, location_height, bottom, label_gap, value_gap;
    SDL_Color label, name, section, rule, divider, column_divider, row_rule, unavailable, location_missing;
} SvCharacterBodyUi;

typedef struct {
    float padding, row_gap, group_gap;
    int label_extra, cell_minimum, cell_gap, footer_height, icon_width, icon_height, icon_top;
    SDL_Color heading, label, column_label, unknown, background, rule, divider, icon, legend_text;
} SvCharacterResistsUi;

typedef struct {
    SvCharacterLayoutUi layout;
    SvCharacterDensityUi primary, widget;
    SvCharacterBodyUi body;
    SvCharacterResistsUi resists;
    SvUiStyle tab, widget_title, close, dump;
    SvUiPaint header, notice;
    SDL_Color backdrop, rims[3], header_glow, body_fill;
    int notice_width, notice_height, notice_gap, notice_inset, notice_top, notice_size;
} SvCharacterUi;

#endif
