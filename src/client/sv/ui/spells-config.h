#ifndef SV_SPELLS_UI_CONFIG_H
#define SV_SPELLS_UI_CONFIG_H
#include "ui/frame-config.h"
#include "ui/kit.h"
typedef enum {
    SV_SPELL_UI_SCHOOL, SV_SPELL_UI_MIMIC, SV_SPELL_UI_STANCE,
    SV_SPELL_UI_MELEE, SV_SPELL_UI_RANGED, SV_SPELL_UI_RUNE,
    SV_SPELL_UI_BREATH, SV_SPELL_UI_GHOST, SV_SPELL_UI_TRAP,
    SV_SPELL_UI_MYCORRHIZA, SV_SPELL_UI_COUNT
} SvSpellUiKind;
typedef struct {
    int width, height, row_height;
    float height_ratio, detail_ratio;
} SvSpellSurfaceUi;
typedef struct {
    int text_size, compact_text_size, small_size, compact_small_size;
    int title_size, compact_title_size;
    int compact_row_height, action_row_height, compact_action_row_height, action_gap;
    int compact_height, single_width, single_rows, group_gap;
    int compact_header_height, compact_hint_height, compact_prompt_height;
    int compact_inset, compact_table_height, compact_group_gap;
    SDL_Color mana;
} SvMimicLayoutUi;
typedef struct {
    int progress_inset, progress_top, progress_bottom, progress_gap;
    int chip_inset, badge_size, badge_gap, preview_gap, label_size, value_size;
    int pane_inset, skill_width, mark_gap, key_gap, table_text_size, compact_width;
    int warning_inset, warning_min_height;
    int mode_widths[7], compact_mode_widths[4], type_widths[3], compact_type_widths[3];
    int type_name_weight, type_info_weight, compact_type_name_weight, compact_type_info_weight;
    SDL_Color progress_background, chip_border, chip_text, chip_value, badge_border, badge_text;
    SDL_Color complete_border, complete_text, complete_value, complete_badge;
    SDL_Color active_border, active_badge;
    SDL_Color header_background, header_text, active_header_background, active_header_text;
    SDL_Color low_text, low_skill;
    SDL_Color list_start, list_end, active_start, active_end, selected_start, selected_end, rule;
} SvRuneLayoutUi;
typedef struct {
    SvSpellSurfaceUi surfaces[SV_SPELL_UI_COUNT];
    SvMimicLayoutUi mimic_layout;
    SvRuneLayoutUi rune_layout;
    SvUiHelpStyle ability_help;
    int margin, header_height, footer_height, table_height, inset, gap;
    int hint_height, mimic_power_min_width, mimic_action_columns;
    int text_size, title_size, prose_size, small_size, line_height;
    int close_width, key_width, button_width, button_height, prompt_height;
    int scrollbar_width, scrollbar_minimum, scroll_lines, compact_width;
    int inline_height, technique_detail_height, find_width, mimic_min_row_height;
    int rune_progress_height, rune_title_height, rune_warning_height;
    int rune_prose_size, rune_line_height, rune_mark_size, rune_mark_glow;
    float rune_skill_ratio, rune_mode_name_ratio, rune_type_name_ratio, rune_type_info_ratio;
    int source_row_height, source_text_size, source_line_height, source_icon_size, source_icon_gap;
    int immunity_width, immunity_height;
    int school_title_size, school_prose_size, school_line_height, school_inset, school_small_size;
    float book_ratio, mimic_ratio, compact_book_ratio, compact_detail_ratio, school_compact_height_ratio;
    SDL_Color rune_colors[6];
    SvDialogFrameUi frame;
    SvUiStyle row, selected, button, field;
    SDL_Color backdrop, background, pane, divider, title, text, muted, green, gold;
    SDL_Color scroll_track, scroll_thumb;
    SDL_Color active_start, active_end, selected_start, selected_end;
    SDL_Color book_start, book_end, detail_start, detail_end, button_top, button_bottom;
} SvSpellsUiConfig;
#endif
