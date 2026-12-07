#ifndef SV_STORE_CONFIG_H
#define SV_STORE_CONFIG_H

#include "ui/frame-config.h"

typedef struct {
    int width, margin, height, header_height;
    int left_margin, right_margin, top;
    int text_inset, text_right_inset;
    int title_top, title_size, details_top, details_size, hint_top, hint_size;
    SvDialogFrameUi frame;
    SDL_Color backdrop, title_text, details_text, hint_text;
} SvStoreUi;

#endif
