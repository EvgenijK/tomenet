#ifndef SV_MAP_CONTROLS_CONFIG_H
#define SV_MAP_CONTROLS_CONFIG_H

#include "ui/kit.h"

typedef struct {
    int side_inset, bottom_inset, maximum_button_width, button_height, gap, text_size;
    SvUiStyle button;
} SvTargetUi;

typedef struct {
    int width, margin, inset, row_height, row_gap, text_size;
    int key_inset, key_width, label_inset, label_gap, status_inset, status_width;
    SDL_Color shortcut_text;
    SvUiPaint panel;
    SvUiStyle row, active_row;
} SvMapActivityMenuUi;

typedef struct {
    SvTargetUi target;
    SvMapActivityMenuUi activity;
} SvMapControlsUi;

#endif
