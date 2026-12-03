#ifndef SV_UI_ITEM_LISTS_H
#define SV_UI_ITEM_LISTS_H
#include "app.h"
#include "ui/font.h"

typedef enum {
    SV_ITEM_LIST_CLOSED, SV_ITEM_LIST_INVENTORY, SV_ITEM_LIST_EQUIPMENT,
    SV_ITEM_LIST_BROWSE, SV_ITEM_LIST_BAG
} SvItemListKind;

typedef struct { SvItemListKind kind; int focus, first, top_slot; } SvItemListPage;
typedef struct { SDL_FRect bounds; int slot; uint64_t revision; } SvItemListRow;
typedef struct {
    uint64_t generation, bag_generation;
    SvItemListPage page, parent;
    int bag;
    bool show_weights, show_newest, layout_valid, scroll_pending, repeated_text;
    SDL_FRect inventory, equipment, close, panel, body;
    SvItemListRow rows[24];
    unsigned row_count;
} SvItemLists;

typedef struct {
    uint64_t generation, item_revision, sequence;
    SvItemSelectPhase phase;
    SvItemSource current;
    int bag, first, focus;
    SDL_FRect sources[3], close, yes, no;
    SvItemListRow rows[24];
    unsigned row_count;
} SvNativeItemSelector;

void sv_item_lists_sync(SvItemLists *, SvApp *, SvAppView);
bool sv_item_lists_draw(SvItemLists *, SvApp *, SvAppView, SDL_Renderer *, SvFont *,
                        SDL_FRect shortcut, float scale, bool allow_open, bool suspended);
bool sv_item_lists_event(SvItemLists *, SvApp *, SvAppView, SDL_Renderer *,
                         const SDL_Event *, bool allow_open, bool suspended);
bool sv_item_selector_draw(SvNativeItemSelector *, SvApp *, SvAppView, SDL_Renderer *,
                           SvFont *, float scale);
bool sv_item_selector_pointer(SvNativeItemSelector *, SvApp *, SvAppView, SDL_Renderer *,
                              const SDL_Event *);
#endif
