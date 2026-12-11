#ifndef SV_OVERVIEW_CONFIG_H
#define SV_OVERVIEW_CONFIG_H

#include "ui/kit.h"

typedef enum {
    SV_OVERVIEW_FOCUS_MAP, SV_OVERVIEW_FOCUS_LOCAL,
    SV_OVERVIEW_FOCUS_WORLD, SV_OVERVIEW_FOCUS_CLOSE
} SvOverviewFocus;

typedef struct {
    int inset, top, size;
} SvOverviewBandText;

typedef struct {
    SvOverviewBandText notice, status, help;
    int status_left, waiting_size, sector_size;
    int legend_size, legend_icon, legend_icon_gap, legend_column_gap;
    int legend_row_gap, legend_inset, legend_top, legend_bottom;
    SDL_Color waiting, legend;
} SvOverviewContentUi;

typedef struct {
    int outer_margin, local_width, world_width, map_inset;
    int header_height, title_inset, title_top, title_size, close_width;
    int mode_inset, mode_top_gap, mode_width, mode_height, mode_gap, content_gap;
    int button_inset, button_top, button_size;
    int notice_height, legend_height, sector_height, status_height, help_height, dim_opacity;
    SvOverviewFocus modes[2];
    SDL_Color rims[3];
    SDL_Color backdrop, border, header, title, band, notice, status, help_band, hint;
    SvUiStyle button, selected;
    SvOverviewContentUi content;
} SvOverviewUiConfig;

#endif
