#ifndef SV_DOCUMENT_CONFIG_H
#define SV_DOCUMENT_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int width, inset, header_height, title_top, footer_height, body_bottom;
    int cell_scale_percent, line_gap, minimum_line_height;
    SDL_Color title, hint;
} SvDocumentLayoutUi;

typedef struct {
    SvDocumentLayoutUi layout;
    int max_height, title_size, title_inset, server_title_top, rule_gap, footer_inset, footer_line_gap;
    int position_size, editor_label_size;
    SDL_Color rim[3], rule, selection, caret;
} SvDocumentViewerUi;

typedef struct {
    SvDocumentLayoutUi layout;
    int min_body_height, body_height_padding, body_top, name_gap, name_rule_gap;
    int title_inset, title_gap, title_size, stripe_start, stripe_step;
    int cross_text_x, cross_text_y, cross_size;
    int button_width, button_height, button_right, button_top;
    int button_text_x, footer_text_top, footer_text_gap;
    SvUiPaint close;
    SDL_Color body, stripe, name_rule, cross_rule, footer_rule;
} SvDocumentInspectUi;

typedef struct {
    int safe_margin, waiting_size, hint_size;
    SDL_Color backdrop;
    SvDocumentViewerUi viewer;
    SvDocumentInspectUi inspect;
} SvServerDocumentsUi;

#endif
