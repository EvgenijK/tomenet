#ifndef SV_NATIVE_SPELLS_H
#define SV_NATIVE_SPELLS_H
#include "app.h"
#include "input/spells.h"
#include "ui/spells-config.h"
typedef struct {
    uint64_t generation, revision, sequence;
    SvSpellFlow flow;
    SvSpellStage stage;
    int step, selected, focus, top, detail_scroll, detail_max;
    int action_columns, power_columns, power_rows;
    int row_count, row_ids[SV_SPELL_ROWS];
    int book_count, book_top, book_slot, book_selected, book_slots[SV_ITEM_TOTAL];
    uint64_t book_revision;
    int drag, scroll_lines, row_height;
    float scale, grab;
    bool valid, book_equipment, choosing_book;
    unsigned char companion_text;
    SDL_FRect panel, list, books, actions, detail, editor, help, track, thumb, detail_track, detail_thumb;
    SDL_FRect power_panes[3], action_bar;
    SvUiControl controls[SV_SPELL_ROWS+SV_ITEM_TOTAL+20];
    size_t control_count;
} SvNativeSpells;
bool sv_native_spells_draw(SvNativeSpells *,SvApp *,SvAppView,SDL_Renderer *,SvFont *,SvFont *,
    float scale,bool suspended,const SvSpellsUiConfig *);
bool sv_native_spells_event(SvNativeSpells *,SvApp *,SvAppView,SDL_Renderer *,const SDL_Event *,bool suspended);
void sv_native_spells_invalidate(SvNativeSpells *);
#endif
