#ifndef SV_GALLERY_CONFIG_H
#define SV_GALLERY_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int width, height, min_width, min_height;
} SvGalleryWindow;

typedef struct {
    SvGalleryWindow window;
    int margin, nav_top, nav_height, nav_max_width, tools_gap, columns_gap, columns_height, header_gap;
    int row_height, footer_height, scrollbar_width, filter_width, filter_height, badge_width;
    SvUiPaint frame, stripe, source, selected;
    SvUiStyle tab, filter;
    SDL_Color row_background, fallback_text;
} SvKitGalleryUi;

typedef struct {
    SvGalleryWindow window;
    int inset, top, column_gap, row_gap, footer_height, label_inset, label_top;
    int previews_inset, previews_top, preview_label_top;
    SvUiPaint frame, pinned;
    SvUiStyle card;
    SDL_Color title, sample_text, status;
} SvCursorGalleryUi;

#endif
