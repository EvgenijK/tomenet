#ifndef SV_UI_SIDEBAR_ITEMS_H
#define SV_UI_SIDEBAR_ITEMS_H
#include "app.h"
#include "ui/font.h"

typedef struct {
    SDL_FRect panel, messages, inventory, equipment, bags, character;
} SvSidebarLayout;

typedef struct {
    bool show_weights, equip_set_colour, equip_text_colour;
} SvSidebarItemStyle;

typedef enum {
    SV_SIDEBAR_NONE, SV_SIDEBAR_INVENTORY, SV_SIDEBAR_EQUIPMENT,
    SV_SIDEBAR_BROWSE, SV_SIDEBAR_BAG, SV_SIDEBAR_ITEM_ACTION
} SvSidebarItemTarget;

typedef struct {
    SvSidebarItemTarget target;
    uint64_t generation, revision, bag_generation;
    int slot;
} SvSidebarItemHit;

typedef struct {
    SDL_FRect bounds, header, body;
    float first, maximum;
    unsigned row_count;
    struct {
        SDL_FRect bounds;
        uint64_t revision;
        int slot;
    } rows[SV_ITEM_PACK];
} SvSidebarItemWidget;

typedef struct {
    int y, slot;
    unsigned capacity, used;
} SvSidebarBagRow;

typedef struct {
    SDL_FRect bounds, header, body, content;
    float first, maximum, scale;
    int height, preferred_height, containers, row_count;
    bool supported;
    SvSidebarBagRow rows[SV_ITEM_PACK * (1 + SV_ITEM_SLOT_COUNT)];
} SvSidebarBags;

typedef struct {
    SvSidebarItemWidget inventory, equipment;
    SvSidebarBags bags;
    uint64_t generation, item_revision;
    bool model_valid, valid, equipment_received;
    int occupied;
} SvSidebarItems;

/* All rectangles are in renderer pixels. Pass an empty panel in small mode. */
SvSidebarLayout sv_sidebar_layout(SDL_FRect panel, float scale, bool messages,
    bool inventory, bool equipment, int bags_height, bool character);
/* Preferred logical height, or zero when bags are unsupported. */
int sv_sidebar_bags_height(SvSidebarItems *, const SvItems *, uint64_t generation);
bool sv_sidebar_items_draw(SvSidebarItems *, SDL_Renderer *, SvFont *, SvApp *, SvAppView,
    const SvSidebarLayout *, float scale, SvSidebarItemStyle, bool interactive);
/* Only active rows from the last presented frame can hit. */
SvSidebarItemHit sv_sidebar_items_hit(const SvSidebarItems *, const SvItems *, float x, float y);
/* Positive wheel lines move up. Scrolled rows cannot be selected until redrawn. */
bool sv_sidebar_items_scroll(SvSidebarItems *, float x, float y, float lines);
void sv_sidebar_items_invalidate(SvSidebarItems *);
#endif
