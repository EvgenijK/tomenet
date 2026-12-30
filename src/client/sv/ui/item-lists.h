#ifndef SV_UI_ITEM_LISTS_H
#define SV_UI_ITEM_LISTS_H
#include "app.h"
#include "ui/font.h"
#include "ui/hud-icons.h"
#include "ui/item-ui-config.h"
#include "ui/gameplay-dialogs-config.h"
#include "ui/hud-config.h"

typedef enum {
    SV_ITEM_LIST_CLOSED, SV_ITEM_LIST_INVENTORY, SV_ITEM_LIST_EQUIPMENT,
    SV_ITEM_LIST_BROWSE, SV_ITEM_LIST_BAG
} SvItemListKind;

typedef struct { SvItemListKind kind; int focus, first, top_slot; } SvItemListPage;
typedef struct { SDL_FRect bounds; int slot; uint64_t revision; } SvItemListRow;
typedef struct {
    bool open, keyboard_selected, stock;
    int slot, first, visible, count, selected;
    uint64_t revision, bag_generation, store_revision;
    SDL_FPoint anchor;
    SDL_FRect bounds;
    float row_height, inset;
    unsigned char choices[26];
} SvItemActionMenu;
typedef struct {
    uint64_t generation, bag_generation, browse_sequence;
    uint64_t store_list_sequence, store_visit;
    SvItemListPage page, parent;
    int bag;
    bool show_weights, show_newest, layout_valid, scroll_pending, repeated_text, store_focus;
    SDL_FRect inventory, equipment, game_menu, close, back, panel, body;
    SvItemActionMenu menu;
    SvItemListRow rows[SV_ITEM_TOTAL];
    unsigned row_count;
} SvItemLists;

typedef struct {
    uint64_t generation, item_revision, sequence;
    SvItemSelectPhase phase;
    SvItemSource current;
    int bag, first, focus;
    bool valid, quantity;
    SDL_FRect panel, sources[3], close, yes, no, inscription_mode;
    SDL_FRect spell_level, spell_name;
    SvItemListRow rows[24];
    unsigned row_count;
} SvNativeItemSelector;

void sv_item_lists_sync(SvItemLists *, SvApp *, SvAppView);
unsigned sv_item_list_slots(SvItemLists *, const SvItems *, int available[SV_ITEM_TOTAL]);
int sv_item_selector_rows(SvApp *, SvItemSelectorView, int *rows, int *base);
void sv_item_lists_open(SvItemLists *, SvItemListKind);
bool sv_item_lists_open_browse(SvItemLists *, const SvApp *);
bool sv_item_lists_open_bag(SvItemLists *, const SvApp *, int bag_slot);
bool sv_item_lists_open_action(SvItemLists *, SvApp *, SvAppView, SvItemListRow, SDL_FPoint);
bool sv_item_lists_menu_event(SvItemLists *, SvApp *, SvAppView, SDL_Renderer *,
                                     const SDL_Event *);
unsigned long sv_item_list_weight(const SvItem *);
void sv_item_list_weight_label(char *, size_t, unsigned long);
unsigned long sv_item_list_bag_info(const SvItems *, int bag, unsigned capacity, unsigned *used);
SvHudIcon sv_item_list_icon(const SvItem *);
SvHudIcon sv_equipment_slot_icon(int position, const SvItem *);
SDL_Color sv_item_list_container_colour(SvApp *, const SvItem *);
bool sv_item_list_name(SvApp *, SDL_Renderer *, SvFont *, const SvItem *, const char *,
                       SDL_FRect bounds, float points, float scale);
bool sv_item_lists_draw(SvItemLists *, SvApp *, SvAppView, SDL_Renderer *, SvFont *,
                        const SvHudShortcutLayout *, float scale, bool allow_open, bool suspended,
                        const SvItemListUi *, const SvHudShortcutsUi *);
bool sv_item_lists_event(SvItemLists *, SvApp *, SvAppView, SDL_Renderer *,
                         const SDL_Event *, bool allow_open, bool suspended);
typedef struct {
    const char *title, *accept;
    float width, height;
    bool quantity, danger;
} SvItemDialogSpec;

/* Draw the common quantity/confirmation frame and actions. The caller
 * supplies the body and uses the returned panel and control rectangles. */
bool sv_item_dialog_draw(SvNativeItemSelector *, SDL_Renderer *, SvFont *, float scale,
    int width, int height, const SvGameplayDialogsUi *, SvItemDialogSpec);
bool sv_item_editor_draw(SDL_Renderer *, SvFont *, SDL_FRect, const char *,
    size_t length, size_t cursor, size_t anchor, float scale, const SvGameplayDialogsUi *, SDL_Color);
bool sv_item_selector_draw(SvNativeItemSelector *, SvApp *, SvAppView, SDL_Renderer *,
                           SvFont *, float scale, const SvItemListUi *, const SvGameplayDialogsUi *);
bool sv_item_selector_pointer(SvNativeItemSelector *, SvApp *, SvAppView, SDL_Renderer *,
                              const SDL_Event *);
#endif
