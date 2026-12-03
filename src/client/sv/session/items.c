#include "session/items.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    int slot;
    uint64_t revision;
    bool fresh;
} Newest;

struct SvItems {
    uint64_t revision;
    bool bags_supported, floor_reported;
    int primary;
    Newest secondary, effective;
    SvItem slots[SV_ITEM_TOTAL];
    SvItem contents[SV_ITEM_SLOT_COUNT][SV_ITEM_SLOT_COUNT];
    uint32_t bag_updates[SV_ITEM_SLOT_COUNT];
    uint64_t bag_generation[SV_ITEM_SLOT_COUNT];
    SvFloorItem floor;
};

SvItems *sv_items_create(void)
{
    SvItems *items = calloc(1, sizeof(*items));
    if (items) items->primary = items->secondary.slot = items->effective.slot = -1;
    return items;
}

void sv_items_destroy(SvItems *items)
{ free(items); }

void sv_items_enable_bags(SvItems *items, bool enabled)
{ if (items) items->bags_supported = enabled; }

bool sv_items_bags_supported(const SvItems *items)
{ return items && items->bags_supported; }

unsigned sv_items_bag_capacity(const SvItems *items, int container)
{
    if (!sv_items_bags_supported(items) || container < 0 || container >= SV_ITEM_SLOT_COUNT)
        return 0;
    const SvItem *bag = &items->slots[container];
    if (bag->tval != TV_SUBINVEN || bag->bpval <= 0) return 0;
    return bag->bpval > SV_ITEM_SLOT_COUNT ? SV_ITEM_SLOT_COUNT : (unsigned)bag->bpval;
}

uint64_t sv_items_bag_generation(const SvItems *items, int container)
{
    return sv_items_bag_capacity(items, container) ? items->bag_generation[container] : 0;
}

static bool bag_slot(int slot, int *container, int *position)
{
    if (slot < SV_ITEM_BAG_MULTIPLIER) return false;
    *container = slot / SV_ITEM_BAG_MULTIPLIER - 1;
    *position = slot % SV_ITEM_BAG_MULTIPLIER;
    return *container < SV_ITEM_SLOT_COUNT && *position < SV_ITEM_SLOT_COUNT;
}

const SvItem *sv_items_slot(const SvItems *items, int slot)
{
    if (!items || slot < 0) return NULL;
    if (slot < SV_ITEM_TOTAL) return &items->slots[slot];
    int container, position;
    if (!bag_slot(slot, &container, &position) ||
        (unsigned)position >= sv_items_bag_capacity(items, container)) return NULL;
    return &items->contents[container][position];
}

const SvItem *sv_items_find(const SvItems *items, int slot)
{
    const SvItem *row = sv_items_slot(items, slot);
    return row && row->tval && !row->unavailable ? row : NULL;
}

uint64_t sv_items_revision(const SvItems *items)
{ return items ? items->revision : 0; }

static int live_newest(const SvItems *items, Newest marker)
{
    const SvItem *item = sv_items_find(items, marker.slot);
    return item && marker.revision == item->revision ? marker.slot : -1;
}

int sv_items_newest(const SvItems *items)
{ return items ? live_newest(items, items->effective) : -1; }

int sv_items_second_newest(const SvItems *items)
{ return items ? live_newest(items, items->secondary) : -1; }

SvNewestItems sv_items_newest_state(const SvItems *items)
{
    return items ? (SvNewestItems){items->primary, items->secondary.slot, sv_items_newest(items)} :
        (SvNewestItems){-1, -1, -1};
}

SvFloorItem sv_items_floor(const SvItems *items)
{ return items ? items->floor : (SvFloorItem){0}; }

static Newest newest(const SvItems *items, int slot, bool fresh)
{
    int container, position;
    if ((slot < 0 || slot >= SV_ITEM_TOTAL) &&
        (!items->bags_supported || !bag_slot(slot, &container, &position))) slot = -1;
    const SvItem *item = sv_items_find(items, slot);
    return (Newest){.slot = slot, .revision = item ? item->revision : 0, .fresh = fresh};
}

static void apply_newest(SvItems *items, const SvItemUpdate *update)
{
    Newest incoming = newest(items, update->slot, true);
    if (update->kind == SV_ITEM_NEWEST) {
        items->primary = incoming.slot;
        items->effective = incoming.slot == -1 ? items->secondary : incoming;
        return;
    }
    items->secondary = incoming;
    if (incoming.slot == -1) return;
    const SvItem *previous = sv_items_find(items, sv_items_newest(items));
    const SvItem *candidate = sv_items_find(items, incoming.slot);
    if (items->effective.slot == -1 || (previous && candidate && previous->tval == candidate->tval))
        items->effective = incoming;
}

SvResult sv_items_assign_newest(SvItems *items, int slot)
{
    if (!items || slot < 0 || slot >= SV_ITEM_TOTAL || !sv_items_find(items, slot))
        return SV_INVALID;
    if (items->revision == UINT64_MAX) return SV_EVENT_OVERFLOW;
    ++items->revision;
    items->primary = slot;
    items->effective = newest(items, slot, false);
    return SV_OK;
}

static void update_marker(Newest *marker, int slot, const SvItem *previous, const SvItem *item)
{
    if (marker->slot != slot) return;
    bool same_kind = previous->tval == item->tval &&
        (previous->sval == item->sval || previous->sval == 255) &&
        (previous->artifact == item->artifact || !previous->artifact);
    /* A server marker can precede the update that actually places this item.
     * Later replacements cannot inherit it merely by reusing the same slot. */
    if (marker->fresh || (same_kind && marker->revision == previous->revision))
        marker->revision = item->tval && !item->unavailable ? item->revision : 0;
    else marker->revision = 0;
    marker->fresh = false;
}

static void replace_slot(SvItems *items, int slot, SvItem *target, SvItem incoming)
{
    incoming.revision = items->revision;
    update_marker(&items->secondary, slot, target, &incoming);
    update_marker(&items->effective, slot, target, &incoming);
    *target = incoming;
}

static void update_bag(SvItems *items, int container, const SvItem *previous)
{
    const SvItem *parent = &items->slots[container];
    unsigned capacity = sv_items_bag_capacity(items, container);
    bool changed = previous->tval != TV_SUBINVEN || previous->sval != parent->sval;
    if (changed || !capacity) items->bag_generation[container] = items->revision;
    uint32_t arrived = items->bag_updates[container];
    for (unsigned child = 0; child < SV_ITEM_SLOT_COUNT; ++child) {
        int slot = (container + 1) * SV_ITEM_BAG_MULTIPLIER + (int)child;
        SvItem *row = &items->contents[container][child];
        bool present = child < capacity;
        SvItem next = present && (!changed || (arrived & (UINT32_C(1) << child))) ? *row : (SvItem){0};
        if (row->available || next.available) replace_slot(items, slot, row, next);
    }
    items->bag_updates[container] = 0;
}

static void apply_equipment_label(SvItems *items, int slot)
{
    static const char *names[] = {
        "(weapon)", "(weapon / shield)", "(shooter)", "(ring)", "(ring)",
        "(amulet)", "(light source)", "(body armour)", "(cloak)", "(hat)",
        "(gloves)", "(boots)", "(quiver)", "(tool)"
    };
    SvItem *row = &items->slots[slot];
    if (strcmp(row->raw_name, "(nothing)")) return;
    int position = slot - SV_ITEM_EQUIPMENT;
    bool shield_only = position == 1 && items->slots[SV_ITEM_EQUIPMENT].unavailable;
    strcpy(row->name, shield_only ? "(shield)" : names[position]);
}

static SvResult apply_slot(SvItems *items, const SvItemUpdate *update)
{
    int slot = update->slot;
    SvItem incoming = update->item;
    if (!incoming.tval) {
        /* Empty equipment keeps the source placeholder and presentation label. */
        incoming = (SvItem){.available = true, .attr = incoming.attr,
            .unavailable = incoming.unavailable};
        if (slot >= SV_ITEM_EQUIPMENT && slot < SV_ITEM_TOTAL) {
            memcpy(incoming.raw_name, update->item.raw_name, sizeof(incoming.raw_name));
            memcpy(incoming.name, update->item.name, sizeof(incoming.name));
        }
    }
    if (slot >= 0 && slot < SV_ITEM_TOTAL) {
        SvItem previous = items->slots[slot];
        replace_slot(items, slot, &items->slots[slot], incoming);
        if (slot < SV_ITEM_SLOT_COUNT) update_bag(items, slot, &previous);
        else {
            apply_equipment_label(items, slot);
            if (slot == SV_ITEM_EQUIPMENT) apply_equipment_label(items, slot + 1);
        }
        return SV_OK;
    }
    int container, position;
    if (!bag_slot(slot, &container, &position)) return SV_INVALID;
    if (!items->bags_supported) return SV_OK;
    /* Content can precede the parent when the server slides the pack.
     * Keep it in ingress order while capacity gates public lookup. */
    replace_slot(items, slot, &items->contents[container][position], incoming);
    items->bag_updates[container] |= UINT32_C(1) << position;
    return SV_OK;
}

SvResult sv_items_apply(SvItems *items, const SvItemUpdate *update)
{
    if (!items || !update) return SV_INVALID;
    if (update->kind == SV_ITEM_AUTOINSCRIBE) return SV_OK;
    if (items->revision == UINT64_MAX) return SV_EVENT_OVERFLOW;
    ++items->revision;
    switch (update->kind) {
    case SV_ITEM_SLOT: return apply_slot(items, update);
    case SV_ITEM_NEWEST: case SV_ITEM_NEWEST_SECONDARY:
        apply_newest(items, update);
        return SV_OK;
    case SV_ITEM_FLOOR_TYPE:
        items->floor.type_available = true;
        items->floor.tval = update->floor.tval;
        items->floor.revision = items->revision;
        /* Pickup can send the next item's description before a zero tval.
         * A separate batch with only a type cannot refresh that description. */
        if (!items->floor_reported) items->floor.current = false;
        items->floor_reported = false;
        return SV_OK;
    case SV_ITEM_FLOOR_DESCRIPTION: {
        SvFloorItem floor = update->floor;
        floor.type_available = items->floor.type_available;
        floor.tval = items->floor.tval;
        floor.available = true;
        floor.current = floor.name[0] != 0;
        floor.revision = items->revision;
        items->floor = floor;
        items->floor_reported = floor.current;
        return SV_OK;
    }
    default: return SV_INVALID;
    }
}

void sv_items_boundary(SvItems *items)
{
    items->floor_reported = false;
    items->effective.fresh = items->secondary.fresh = false;
    memset(items->bag_updates, 0, sizeof(items->bag_updates));
}

void sv_items_leave_floor(SvItems *items)
{
    if (!items->floor.current && !items->floor.type_available) return;
    if (items->revision == UINT64_MAX) return;
    items->floor.current = items->floor.type_available = false;
    items->floor_reported = false;
    items->floor.revision = ++items->revision;
}
