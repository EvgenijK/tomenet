#ifndef SV_FONT_EDITOR_CONFIG_H
#define SV_FONT_EDITOR_CONFIG_H

#include "ui/kit.h"

enum { SV_FONT_EDITOR_FORM_ROWS = 7 };

typedef struct {
    int inset, top, row_step, text_size;
    SvUiPaint frame, status, preview;
    SvUiStyle field;
    int preview_top, bottom_inset, definitions_gap, tile_gap, raw_row;
    int composition_gap, composition_bottom_inset, composition_heading_gap;
} SvFontEditorUi;

#endif
