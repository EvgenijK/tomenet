#ifndef SV_MESSAGES_UI_CONFIG_H
#define SV_MESSAGES_UI_CONFIG_H

#include "messages/history.h"
#include "ui/kit.h"

typedef struct {
    int widths[SV_MESSAGES_KIND_COUNT];
    int text_size, underline_height;
    SvUiStyle tab;
    SvUiPaint selected;
} SvMessageTabsUi;

typedef struct {
    int header_height, title_inset, title_gap, title_size;
    int tab_inset, tab_top, tab_height, tab_gap;
    int text_inset, text_top, text_bottom, text_size, row_gap;
    SvMessageTabsUi modes;
    SDL_Color header, header_glow, body, empty;
    int glow_height;
} SvMessageFeedUi;

typedef struct {
    int narrow_width, low_height, max_width, max_height;
    int margin, narrow_margin, low_margin;
    int header_height, title_inset, title_gap, title_size, title_tracking;
    int close_width, close_icon, mode_reserve, narrow_mode_reserve, mode_tracking;
    int search_height, composer_height, footer_inset, control_top, control_height;
    int button_width, narrow_button_width, compact_button_width, compact_width;
    int button_gap, field_gap, button_size, hint_size, narrow_hint_size;
    int field_inset, field_clip, caret_inset;
    int row_inset, row_top, row_bottom, low_row_inset, low_row_top, low_row_bottom;
    int text_size, row_gap, empty_size;
    int scroll_width, scroll_inset, scroll_gap, scroll_minimum;
    int latest_width, latest_height, latest_bottom;
    int shadow_size, shadow_offset, glow_percent;
    SvMessageTabsUi modes;
    SvUiPaint frame, band, field;
    SvUiStyle button, close;
    SDL_Color body, inset_border, inner_border, header_glow, selected_tab_end;
    SDL_Color backdrop, shadow, empty, hint, error;
    SDL_Color selection, caret, scroll_track, scroll_thumb;
} SvMessageHistoryUi;

typedef struct {
    int height, inset;
    SDL_Color background, border, caret;
} SvMessageToplineUi;

typedef struct {
    SvMessageFeedUi feed;
    SvMessageHistoryUi history;
    SvMessageToplineUi topline;
    SDL_Color feed_title, rule, accent;
} SvMessagesUiConfig;

#endif
