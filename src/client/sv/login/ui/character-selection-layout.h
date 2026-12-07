#ifndef SV_CHARACTER_SELECTION_LAYOUT_H
#define SV_CHARACTER_SELECTION_LAYOUT_H

#include "login/ui/character-selection-config.h"
#include "login/ui/login-layout.h"

static inline SvCharacterLayout sv_character_selection_layout(const SvCharacterSelectionUi *ui,
    SvLoginRect panel, size_t first)
{
    bool compact_footer = panel.w < ui->wide_footer_width;
    float footer_height = compact_footer ? ui->compact_footer_height : ui->footer_height;
    SvCharacterLayout c = {
        .first = first, .slot_height = ui->slot_height, .row_gap = ui->row_gap,
        .row_gutter = ui->list_gutter,
        .footer = {panel.x,panel.y+panel.h-footer_height,panel.w,footer_height}
    };
    float left = panel.x + ui->inset;
    float right = panel.x + panel.w - ui->inset;
    float y = c.footer.y + ui->button_top;
    float height = ui->button_height;
    c.quit = (SvLoginRect){left,y,ui->back_width,height};
    c.ordinary = (SvLoginRect){left+ui->back_width+ui->button_gap,y,ui->create_width,height};
    c.exclusive = (SvLoginRect){c.ordinary.x+ui->create_width+ui->button_gap,y,ui->exclusive_width,height};
    c.enter = (SvLoginRect){right-ui->play_width,y,ui->play_width,height};
    if (compact_footer) {
        c.status = (SvLoginRect){left,y+height+ui->button_top,right-left,16};
    } else {
        float hint_x = c.enter.x - ui->button_gap - ui->hint_width;
        float status_x = c.exclusive.x + ui->exclusive_width + ui->button_gap;
        c.hint = (SvLoginRect){hint_x,y+(height-12)/2,ui->hint_width,14};
        c.status = (SvLoginRect){status_x,y+(height-14)/2,hint_x-status_x-12,16};
    }
    float list_y = panel.y + ui->list_top;
    c.list = (SvLoginRect){left,list_y,right-left,c.footer.y-list_y-ui->list_bottom};
    c.compact_rows = c.list.w < ui->compact_row_width;
    c.character_height = c.compact_rows ? ui->compact_row_height : ui->row_height;
    return c;
}

static inline float sv_character_row_height(SvCharacterLayout c, size_t slot)
{
    return slot < c.characters ? c.character_height : c.slot_height;
}

static inline SvCharacterLayout sv_character_content_layout(SvCharacterLayout c, size_t characters)
{
    c.characters = characters;
    c.rows = 0;
    float used = 0;
    float height = sv_character_row_height(c,c.first);
    while (used + height <= c.list.h) {
        used += height + c.row_gap;
        ++c.rows;
        height = sv_character_row_height(c,c.first+c.rows);
    }
    if (!c.rows) c.rows = 1;
    return c;
}

/* Character rows retain server order. first is a presentation scroll offset. */
static inline SvLoginRect sv_character_row(SvCharacterLayout c, size_t slot)
{
    size_t end = slot < c.characters ? slot : c.characters;
    size_t occupied = end > c.first ? end - c.first : 0;
    size_t placeholders = slot - c.first - occupied;
    float y = c.list.y + occupied*(c.character_height+c.row_gap) +
        placeholders*(c.slot_height+c.row_gap);
    return (SvLoginRect){c.list.x,y,c.list.w-c.row_gutter,sv_character_row_height(c,slot)};
}

#endif
