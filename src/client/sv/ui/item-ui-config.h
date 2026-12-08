#ifndef SV_ITEM_UI_CONFIG_H
#define SV_ITEM_UI_CONFIG_H

#include "ui/frame-config.h"
#include "ui/kit.h"
#include "session/items.h"

typedef struct {
    int width, header_height, row_height, minimum_rows, title_size, dim_opacity;
} SvItemListDensity;

typedef struct {
    float width_ratio, silhouette_center;
    int silhouette_scale_limit, slot_size_limit, shortcut_size;
    SDL_FPoint positions[SV_ITEM_TOTAL - SV_ITEM_EQUIPMENT];
    SDL_FRect icon, shortcut;
    SvUiPaint panel;
    SvUiStyle slot;
    SDL_Color torso, head;
    bool use_item_color;
} SvEquipmentFigureUi;

typedef struct {
    int width, gap, text_size;
    SDL_Color text;
} SvInventoryCountUi;

typedef struct {
    int top, bottom, icon_inset, icon_size, name_inset, name_gap, value_width;
    int name_size, value_size;
} SvBagSummaryUi;

typedef struct {
    SvItemListDensity standard, compact;
    SvDialogFrameUi frame;
    int margin, minimum_width, footer_height, summary_height, title_gap;
    int icon_column, key_column, value_column, extra_value_column, name_inset;
    int icon_size, key_size, name_size, value_size, detail_size, header_button_size;
    int figure_width, figure_gap, figure_min_width, figure_min_height;
    int menu_width, menu_row_height, menu_inset, menu_margin, menu_offset;
    SDL_Color title, backdrop, grid, divider, accent, newest_border, warm;
    SDL_Color scroll_thumb;
    SvUiStyle row, header_button, menu_row, danger_row, body;
    SvUiPaint footer, summary;
    SvEquipmentFigureUi figure;
    SvInventoryCountUi inventory_count;
    SvBagSummaryUi bag_summary;
} SvItemListUi;

typedef struct {
    int header_width, long_header_width, header_inset, title_gap;
    int bag_width, bag_inset, bag_size, bag_icon_size;
    float header_ratio, long_header_ratio, bag_ratio;
} SvSidebarItemCountsUi;

typedef struct {
    int header_height, row_height, bag_header_height, minimum_rows, preferred_bag_rows;
    int title_inset, icon_column, key_column, weight_column, bag_indent, scroll_width;
    int title_size, count_size, row_key_size, row_name_size, row_weight_size;
    SDL_Color bags_body, grid, divider, indent, status, count_text, scroll_track, scroll_thumb;
    SvUiStyle header, row, bag_group;
    SvSidebarItemCountsUi counts;
} SvSidebarItemsUi;

#endif
