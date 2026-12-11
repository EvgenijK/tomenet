#include "input/item-use.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"

static bool custom_use(const SvItem *item, unsigned int flag)
{
    return item->tval == TV_SPECIAL && item->sval == SV_CUSTOM_OBJECT &&
        ((unsigned int)item->xtra[2] & flag) != 0;
}

static bool quaffable(const SvItems *items, const SvItem *item, int slot)
{
    (void)items;
    (void)slot;
    return item->tval == TV_POTION || item->tval == TV_POTION2 ||
        (item->tval == TV_FOOD && (item->sval == SV_FOOD_PINT_OF_ALE ||
         item->sval == SV_FOOD_PINT_OF_WINE || item->sval == SV_FOOD_KHAZAD)) ||
        custom_use(item, 0x02u);
}

static bool readable(const SvItems *items, const SvItem *item, int slot)
{
    (void)items;
    (void)slot;
    return item->tval == TV_SCROLL || item->tval == TV_PARCHMENT ||
        custom_use(item, 0x04u);
}

static bool edible(const SvItems *items, const SvItem *item, int slot)
{
    (void)items;
    (void)slot;
    return item->tval == TV_FOOD || item->tval == TV_FIRESTONE ||
        (item->tval == TV_GAME && item->sval == SV_SNOWBALL) || custom_use(item, 0x01u);
}

static bool torch_light(const SvItem *light)
{
    return light->sval == SV_LITE_TORCH || light->sval == SV_LITE_TORCH_EVER;
}

static bool fuel(const SvItems *items, const SvItem *item, int slot)
{
    (void)slot;
    const SvItem *light = sv_items_find(items, INVEN_LITE);
    if (!light || item->artifact) return false;
    if (torch_light(light)) return item->tval == TV_LITE && item->sval == SV_LITE_TORCH;
    return (item->tval == TV_FLASK && item->sval == SV_FLASK_OIL) ||
        (item->tval == TV_LITE && item->sval == SV_LITE_LANTERN);
}

static bool have_container(const SvItems *items)
{
    for (int slot = 0; slot < SV_ITEM_PACK; ++slot)
        if (sv_items_bag_capacity(items, slot)) return true;
    return false;
}

static bool pack_slot(const SvItems *items, const SvItem *item, int slot)
{
    (void)items;
    (void)item;
    return slot < SV_ITEM_PACK;
}

void sv_item_use_policy(SvItemAction action, const SvItems *items, SvItemSelectPolicy *policy)
{
    const unsigned pack_and_bags = SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_BAG;
    const unsigned all = pack_and_bags | SV_ITEM_SOURCE_EQUIPMENT;

    switch (action) {
    case SV_ITEM_ACTION_ACTIVATE:
    case SV_ITEM_ACTION_USE_SELECTED:
        policy->sources = all;
        policy->tval = 0;
        policy->filter = NULL;
        policy->unprefer_bag = true;
        policy->check_charged = action == SV_ITEM_ACTION_USE_SELECTED;
        policy->command = action == SV_ITEM_ACTION_ACTIVATE ? 'A' : '/';
        policy->prompt = action == SV_ITEM_ACTION_ACTIVATE ? "Activate what?" : "Use which item?";
        policy->empty = "You don't have any items.";
        break;
    case SV_ITEM_ACTION_QUAFF:
        policy->sources = pack_and_bags;
        policy->unprefer_bag = false;
        policy->filter = quaffable;
        policy->prompt = "Quaff which potion?";
        policy->empty = "You don't have any potions.";
        break;
    case SV_ITEM_ACTION_READ:
        policy->sources = pack_and_bags;
        policy->filter = readable;
        policy->unprefer_bag = true;
        policy->prompt = "Read which scroll?";
        policy->empty = "You don't have any scrolls.";
        break;
    case SV_ITEM_ACTION_REFILL: {
        const SvItem *light = sv_items_find(items, INVEN_LITE);
        policy->unprefer_bag = true;
        policy->filter = fuel;
        if (!light) {
            policy->sources = 0;
            policy->empty = "You are not wielding a light source.";
        } else {
            policy->sources = pack_and_bags;
            policy->prompt = torch_light(light) ?
                "Refill with which torch?" : "Refill with which oil/lantern?";
        }
        break;
    }
    case SV_ITEM_ACTION_EAT:
        policy->sources = pack_and_bags;
        policy->unprefer_bag = false;
        policy->filter = edible;
        policy->prompt = "Eat what?";
        policy->empty = "You do not have anything edible.";
        break;
    case SV_ITEM_ACTION_AIM_WAND:
        policy->sources = all;
        policy->tval = TV_WAND;
        policy->check_charged = true;
        policy->unprefer_bag = true;
        policy->prompt = "Aim which wand?";
        policy->empty = "You don't have any wands.";
        break;
    case SV_ITEM_ACTION_USE_STAFF:
        policy->sources = all;
        policy->tval = TV_STAFF;
        policy->check_charged = true;
        policy->unprefer_bag = false;
        policy->prompt = "Use which staff?";
        policy->empty = "You don't have any staves.";
        break;
    case SV_ITEM_ACTION_ZAP_ROD:
        policy->sources = all;
        policy->tval = TV_ROD;
        policy->check_charged = true;
        policy->unprefer_bag = false;
        policy->prompt = "Zap which rod?";
        policy->empty = "You don't have any rods.";
        break;
    case SV_ITEM_ACTION_STACK:
        policy->sources = pack_and_bags;
        policy->unprefer_bag = true;
        policy->caps_alt = true;
        policy->prompt = "Forcibly stack what? Use Shift and the item letter to split.";
        break;
    case SV_ITEM_ACTION_STOW:
        policy->sources = have_container(items) ? SV_ITEM_SOURCE_INVENTORY : 0;
        policy->filter = pack_slot;
        policy->empty = policy->sources ? NULL : "You don't carry any containers.";
        policy->prompt = "Stow what?";
        break;
    case SV_ITEM_ACTION_UNSTOW:
        policy->sources = sv_items_bag_capacity(items, policy->bag) ? SV_ITEM_SOURCE_BAG : 0;
        policy->prompt = "Unstow what?";
        break;
    case SV_ITEM_ACTION_INSPECT:
        policy->sources = all;
        policy->unprefer_bag = true;
        policy->prompt = "Examine which item?";
        break;
    default:
        break;
    }
}

static SvItemActionStep send(SvItemPacket packet, int slot, int32_t amount)
{
    return (SvItemActionStep){.kind = SV_ITEM_STEP_SEND, .packet = packet,
        .slot = slot, .amount = amount};
}

static SvItemActionStep direction(SvItemPacket packet, int slot)
{
    return (SvItemActionStep){.kind = SV_ITEM_STEP_DIRECTION, .packet = packet, .slot = slot};
}

static SvItemActionStep activate(const SvItem *item, int slot)
{
    return item->uses_dir ? direction(SV_ITEM_PACKET_ACTIVATE_DIR, slot) :
        send(SV_ITEM_PACKET_ACTIVATE, slot, 0);
}

SvItemActionStep sv_item_use_dispatch(const SvItems *items, const SvItem *item,
    int slot, const int version[6], bool has_matching_skill)
{
    (void)version;
    bool bag = slot >= SV_ITEM_BAG_MULTIPLIER;
    if (!bag && slot >= SV_ITEM_EQUIPMENT) {
#ifdef WIELD_BOOKS
        if (item->tval == TV_BOOK && has_matching_skill)
            return (SvItemActionStep){.kind=SV_ITEM_STEP_SKILL,.slot=slot};
#endif
#ifdef WIELD_DEVICES
        switch (item->tval) {
        case TV_WAND: return direction(SV_ITEM_PACKET_AIM, slot);
        case TV_STAFF: return send(SV_ITEM_PACKET_USE, slot, 0);
        case TV_ROD: return item->uses_dir ? direction(SV_ITEM_PACKET_ZAP_DIR, slot) :
            send(SV_ITEM_PACKET_ZAP, slot, 0);
        }
#endif
        return activate(item, slot);
    }
    switch (item->tval) {
    case TV_POTION: case TV_POTION2: return send(SV_ITEM_PACKET_QUAFF, slot, 0);
    case TV_SCROLL: case TV_PARCHMENT: return send(SV_ITEM_PACKET_READ, slot, 0);
    case TV_WAND: return direction(SV_ITEM_PACKET_AIM, slot);
    case TV_STAFF: return send(SV_ITEM_PACKET_USE, slot, 0);
    case TV_ROD:
        return !bag && item->uses_dir ? direction(SV_ITEM_PACKET_ZAP_DIR, slot) :
            send(SV_ITEM_PACKET_ZAP, slot, 0);
    case TV_LITE: {
        const SvItem *light=sv_items_find(items,INVEN_LITE);
        return send(light && light->tval ? SV_ITEM_PACKET_FILL : SV_ITEM_PACKET_WIELD,slot,0);
    }
    case TV_FLASK:
        if (!bag && item->sval==SV_FLASK_OIL) return send(SV_ITEM_PACKET_FILL,slot,0);
        return (SvItemActionStep){.kind=SV_ITEM_STEP_FINISH,.slot=slot};
    case TV_FOOD: case TV_FIRESTONE: return send(SV_ITEM_PACKET_EAT,slot,0);
    case TV_SHOT: case TV_ARROW: case TV_BOLT:
    case TV_BOW: case TV_BOOMERANG: case TV_DIGGING: case TV_BLUNT:
    case TV_POLEARM: case TV_SWORD: case TV_AXE: case TV_MSTAFF:
    case TV_BOOTS: case TV_GLOVES: case TV_HELM: case TV_CROWN:
    case TV_SHIELD: case TV_CLOAK: case TV_SOFT_ARMOR: case TV_HARD_ARMOR:
    case TV_DRAG_ARMOR: case TV_AMULET: case TV_RING: case TV_TOOL: case TV_INSTRUMENT:
        return send(SV_ITEM_PACKET_WIELD,slot,0);
    case TV_SPIKE: return direction(SV_ITEM_PACKET_SPIKE,slot);
    case TV_TRAPKIT: return (SvItemActionStep){.kind=SV_ITEM_STEP_TRAP,.slot=slot};
    case TV_RUNE: case TV_CHEMICAL: case TV_BOTTLE:
        return send(SV_ITEM_PACKET_ACTIVATE,slot,0);
#ifdef ENABLE_SUBINVEN
    case TV_SUBINVEN: return (SvItemActionStep){.kind=SV_ITEM_STEP_BROWSE,.slot=slot};
#endif
    case TV_SPECIAL: return (SvItemActionStep){.kind=SV_ITEM_STEP_FINISH,.slot=slot};
    default:
        if (bag) return (SvItemActionStep){.kind=SV_ITEM_STEP_FINISH,.slot=slot};
        if (has_matching_skill) return (SvItemActionStep){.kind=SV_ITEM_STEP_SKILL,.slot=slot};
        return activate(item,slot);
    }
}

static int32_t guarded_default(const SvItem *item, int32_t fallback)
{
    int keep = sv_item_action_guard_count(item);
    return keep > 0 && keep < item->count ? item->count - keep : fallback;
}

static SvItemActionStep split(const SvItem *item, int slot)
{
    if (item->count < 2)
        return (SvItemActionStep){.kind = SV_ITEM_STEP_FINISH, .notice = "Nothing to split."};
    if (item->count == 2) return send(SV_ITEM_PACKET_SPLIT_STACK, slot, 1);
    int32_t maximum = item->count - 1;
    return (SvItemActionStep){.kind = SV_ITEM_STEP_AMOUNT, .packet = SV_ITEM_PACKET_SPLIT_STACK,
        .slot = slot, .amount = guarded_default(item, 1), .maximum = maximum,
        .notice = "Split off how many?"};
}

static SvItemActionStep transfer(SvItemAction action, const SvItem *item, int slot,
    bool verified, bool whole_stack)
{
    SvItemPacket packet = action == SV_ITEM_ACTION_STOW ?
        SV_ITEM_PACKET_SI_MOVE : SV_ITEM_PACKET_SI_REMOVE;
    if (item->count <= 1) return send(packet, slot, 1);
    if (sv_item_action_cheap_stack(item, whole_stack, verified))
        return send(packet, slot, item->count);
    return (SvItemActionStep){.kind = SV_ITEM_STEP_AMOUNT, .packet = packet,
        .slot = slot, .amount = guarded_default(item, item->count), .maximum = item->count,
        .notice = "How many?"};
}

SvItemActionStep sv_item_use_selected(SvItemAction action, const SvItems *items,
    const SvItem *item, int slot, bool alternate, bool verified, bool whole_stack,
    const int version[6])
{
    (void)version;
    switch (action) {
    case SV_ITEM_ACTION_ACTIVATE: return activate(item,slot);
    case SV_ITEM_ACTION_USE_SELECTED: return sv_item_use_dispatch(items,item,slot,version,false);
    case SV_ITEM_ACTION_QUAFF: return send(SV_ITEM_PACKET_QUAFF, slot, 0);
    case SV_ITEM_ACTION_READ: return send(SV_ITEM_PACKET_READ, slot, 0);
    case SV_ITEM_ACTION_REFILL:
        if (fuel(items, item, slot)) return send(SV_ITEM_PACKET_FILL, slot, 0);
        return (SvItemActionStep){.kind = SV_ITEM_STEP_FINISH,
            .notice = "Your light source changed."};
    case SV_ITEM_ACTION_EAT: return send(SV_ITEM_PACKET_EAT, slot, 0);
    case SV_ITEM_ACTION_AIM_WAND: return direction(SV_ITEM_PACKET_AIM, slot);
    case SV_ITEM_ACTION_USE_STAFF: return send(SV_ITEM_PACKET_USE, slot, 0);
    case SV_ITEM_ACTION_ZAP_ROD:
        return item->uses_dir ? direction(SV_ITEM_PACKET_ZAP_DIR, slot) :
            send(SV_ITEM_PACKET_ZAP, slot, 0);
    case SV_ITEM_ACTION_STACK:
        return alternate ? split(item, slot) : send(SV_ITEM_PACKET_FORCE_STACK, slot, 0);
    case SV_ITEM_ACTION_STOW:
    case SV_ITEM_ACTION_UNSTOW:
        return transfer(action, item, slot, verified, whole_stack);
    case SV_ITEM_ACTION_INSPECT: return send(SV_ITEM_PACKET_OBSERVE, slot, 0);
    default: return (SvItemActionStep){.kind = SV_ITEM_STEP_FINISH};
    }
}

SvItemActionStep sv_item_use_amount(SvItemAction action, int slot, int32_t amount,
    const int version[6])
{
    (void)version;
    if (amount <= 0) return (SvItemActionStep){.kind = SV_ITEM_STEP_FINISH};
    switch (action) {
    case SV_ITEM_ACTION_STACK: return send(SV_ITEM_PACKET_SPLIT_STACK, slot, amount);
    case SV_ITEM_ACTION_STOW: return send(SV_ITEM_PACKET_SI_MOVE, slot, amount);
    case SV_ITEM_ACTION_UNSTOW: return send(SV_ITEM_PACKET_SI_REMOVE, slot, amount);
    default: return (SvItemActionStep){.kind = SV_ITEM_STEP_FINISH};
    }
}
