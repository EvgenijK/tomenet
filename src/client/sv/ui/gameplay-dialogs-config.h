#ifndef SV_GAMEPLAY_DIALOGS_CONFIG_H
#define SV_GAMEPLAY_DIALOGS_CONFIG_H

#include "ui/frame-config.h"
#include "ui/kit.h"

typedef struct {
    int width, height, minimum_width, horizontal_margin;
    int header_height, footer_height, footer_top, close_width;
    int title_inset, title_gap;
} SvItemDialogLayoutUi;

typedef struct {
    int width, max_height, minimum_width, margin;
    int header_minimum, title_inset, title_gap, title_size, line_height, header_padding, close_width;
    int tabs_height, path_height, row_height, list_minimum, footer_height, gutter, scroll_width;
    SvUiStyle tab;
    SvUiPaint selected_tab, path;
    SDL_Color title, body, path_bottom, scroll_thumb;
} SvItemPickerUi;

typedef struct {
    int standard_width, amount_width, margin, standard_inset, amount_inset;
    int standard_header, amount_header, title_top, title_size, prompt_top, prompt_size, hint_size;
    int prompt_row_gap, hint_row_gap, hint_gap, feedback_gap;
    int editor_gap, editor_inset, editor_after, caret_inset;
    int button_width, amount_button_width, button_height, button_gap, button_bottom, footer_gap, read_only_footer_gap;
    SvUiStyle button, primary;
    SvUiPaint field;
    SDL_Color backdrop, flat_header, flat_rule, title, hint, selection, inactive_border;
} SvServerDialogUi;

typedef struct {
    SvDialogFrameUi frame;
    SvItemDialogLayoutUi quantity, inscription, name, confirm;
    SvItemPickerUi picker;
    SvServerDialogUi request;
    int vertical_margin, body_inset, title_size, body_size, hint_size, small_size, button_size, close_size;
    int button_width, button_height, button_gap, button_inset;
    int field_height, field_inset, selection_inset, caret_inset;
    int quantity_body_top, quantity_body_height, quantity_prompt_offset, quantity_field_top;
    int quantity_hint_gap, quantity_hint_height, name_field_top, name_hint_height;
    int inscription_label_top, inscription_label_height, inscription_field_top;
    int inscription_toggle_top, inscription_toggle_height, inscription_hint_top, inscription_hint_height;
    int confirm_top, confirm_line_height, confirm_hint_gap, confirm_hint_height, confirm_bottom;
    SvUiStyle action, danger, amount_button, close, toggle;
    SvUiPaint footer, field, amount_field;
    SDL_Color backdrop, title, hint, prompt, amount_prompt, quiet, inscription_body, inscription_hint, selection, caret;
    SDL_Color check_on, check_off, check_border, check_mark;
} SvGameplayDialogsUi;

#endif
