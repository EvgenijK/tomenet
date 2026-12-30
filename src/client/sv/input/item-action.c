#include "../../../common/defines.h"
#include "input/item-action.h"
#include "input/item-use.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

int sv_item_action_guard_count(const SvItem *item)
{
    const char *guard = item->name;
    while ((guard = strchr(guard, '!')) != NULL) {
        const char *end = guard + 1 + strcspn(guard + 1, " @#-");
        const char *letter = memchr(guard + 1, 'G', (size_t)(end - guard - 1));
        if (letter) {
            for (const char *number = letter + 1; number < end; ++number) {
                char *after;
                long keep = strtol(number, &after, 10);
                if (after != number) return keep > 0 && keep <= INT_MAX ? (int)keep : 0;
            }
            return 0;
        }
        ++guard;
    }
    return 0;
}

bool sv_item_action_cheap_stack(const SvItem *item, bool whole, bool verified)
{
    return whole && !verified && is_cheap_misc(item->tval);
}

static bool matching_tag(const SvItem *item, const char *tag)
{
    return item && strstr(item->name, tag);
}

static SvItemPacket swap_packet(const SvItems *items, const SvItem *item, int slot)
{
    const SvItem *wield = sv_items_find(items, INVEN_WIELD);
    const SvItem *arm = sv_items_find(items, INVEN_ARM);
    const char *tag = strstr(item->name, "@x");
    char key[4] = {0};
    if (tag) memcpy(key, tag, 3);
    if (slot < INVEN_PACK) {
        if (!tag) {
            tag = strchr(item->name, '@');
            if (tag && tag[1] >= '0' && tag[1] <= '9') memcpy(key, tag, 2);
        }
        if (*key && is_weapon(item->tval) && arm && is_weapon(arm->tval) &&
            matching_tag(arm, key) && !matching_tag(wield, key))
            return SV_ITEM_PACKET_WIELD2;
        const SvItem *right = sv_items_find(items, INVEN_RIGHT);
        const SvItem *left = sv_items_find(items, INVEN_LEFT);
        if (*key && item->tval == TV_RING && right && right->tval == TV_RING &&
            matching_tag(right, key) && !matching_tag(left, key))
            return SV_ITEM_PACKET_WIELD2;
        return SV_ITEM_PACKET_WIELD;
    }
    if (slot == INVEN_WIELD && tag && matching_tag(arm, key)) return SV_ITEM_PACKET_WIELD3;
    return SV_ITEM_PACKET_TAKE_OFF;
}

bool sv_item_action_version_after(const int version[6], const int threshold[6])
{
    for (unsigned i = 0; i < 6; ++i)
        if (version[i] != threshold[i]) return version[i] > threshold[i];
    return false;
}

bool sv_item_action_menu_allowed(SvItemAction action,const SvItem *item,int slot,bool alternate)
{
    int type=item->tval;
    if (alternate) return action==SV_ITEM_ACTION_STACK && item->count>1;
    if (action==SV_ITEM_ACTION_WIELD_SECONDARY)
        return type==TV_RING || is_melee_item(type);
    if (action==SV_ITEM_ACTION_SWAP) {
        if (slot>=SV_ITEM_BAG_MULTIPLIER) return false;
        if (slot>=SV_ITEM_EQUIPMENT && slot<SV_ITEM_TOTAL) return true;
    }
    if (action!=SV_ITEM_ACTION_WIELD && action!=SV_ITEM_ACTION_SWAP) return true;
    return is_weapon(type) || is_ammo(type) || is_armour(type) || type==TV_MSTAFF ||
        type==TV_DIGGING || type==TV_TOOL || type==TV_LITE || type==TV_INSTRUMENT ||
        type==TV_RING || type==TV_AMULET ||
        (type==TV_SPECIAL && item->sval==SV_CUSTOM_OBJECT && (item->xtra[2]&0x0300)) ||
#ifdef WIELD_BOOKS
        type==TV_BOOK ||
#endif
#ifdef WIELD_DEVICES
        is_magic_device(type) ||
#endif
        false;
}

SvItemAction sv_item_action_binding(unsigned char key, SvItemSource source)
{
    if (source) {
        switch (key) {
        case 'x': return SV_ITEM_ACTION_INSPECT;
        case '{': return SV_ITEM_ACTION_INSCRIBE;
        case '}': return SV_ITEM_ACTION_UNINSCRIBE;
        case 't': return source == SV_ITEM_SOURCE_EQUIPMENT ? SV_ITEM_ACTION_TAKE_OFF : SV_ITEM_ACTION_NONE;
        case 'd': return source != SV_ITEM_SOURCE_EQUIPMENT ? SV_ITEM_ACTION_DROP : SV_ITEM_ACTION_NONE;
        case 'k': case 4:
            return source != SV_ITEM_SOURCE_EQUIPMENT ? SV_ITEM_ACTION_DESTROY : SV_ITEM_ACTION_NONE;
        case 's':
            return source == SV_ITEM_SOURCE_INVENTORY ? SV_ITEM_ACTION_STOW :
                source == SV_ITEM_SOURCE_BAG ? SV_ITEM_ACTION_UNSTOW : SV_ITEM_ACTION_NONE;
        case 11: return source == SV_ITEM_SOURCE_INVENTORY ? SV_ITEM_ACTION_STACK : SV_ITEM_ACTION_NONE;
        case 'K': return source == SV_ITEM_SOURCE_BAG ? SV_ITEM_ACTION_STACK : SV_ITEM_ACTION_NONE;
        case 'H': return source == SV_ITEM_SOURCE_BAG ? SV_ITEM_ACTION_AUTOINSCRIBE : SV_ITEM_ACTION_NONE;
        case 'a': return source == SV_ITEM_SOURCE_BAG ? SV_ITEM_ACTION_ACTIVATE : SV_ITEM_ACTION_NONE;
        default: return SV_ITEM_ACTION_NONE;
        }
    }
    switch (key) {
    case 'd': return SV_ITEM_ACTION_DROP;
    case '$': return SV_ITEM_ACTION_DROP_GOLD;
    case 'k': return SV_ITEM_ACTION_DESTROY;
    case 'w': return SV_ITEM_ACTION_WIELD;
    case 'W': return SV_ITEM_ACTION_WIELD_SECONDARY;
    case 't': return SV_ITEM_ACTION_TAKE_OFF;
    case 'x': return SV_ITEM_ACTION_SWAP;
    case '{': return SV_ITEM_ACTION_INSCRIBE;
    case '}': return SV_ITEM_ACTION_UNINSCRIBE;
    case 'H': return SV_ITEM_ACTION_AUTOINSCRIBE;
    case 'q': return SV_ITEM_ACTION_QUAFF;
    case 'r': return SV_ITEM_ACTION_READ;
    case 'F': return SV_ITEM_ACTION_REFILL;
    case 'E': return SV_ITEM_ACTION_EAT;
    case 'a': return SV_ITEM_ACTION_AIM_WAND;
    case 'u': return SV_ITEM_ACTION_USE_STAFF;
    case 'z': return SV_ITEM_ACTION_ZAP_ROD;
    case 'K': return SV_ITEM_ACTION_STACK;
    case 'I': return SV_ITEM_ACTION_INSPECT;
    case 'A': return SV_ITEM_ACTION_ACTIVATE;
    case '/': return SV_ITEM_ACTION_USE_SELECTED;
    case 'v': return SV_ITEM_ACTION_THROW;
    default: return SV_ITEM_ACTION_NONE;
    }
}

void sv_item_action_policy(SvItemAction action, const SvItems *items, SvItemSelectPolicy *policy)
{
    switch (action) {
    case SV_ITEM_ACTION_THROW:
        policy->prompt="Throw what?";
        policy->sources=SV_ITEM_SOURCE_INVENTORY|SV_ITEM_SOURCE_EQUIPMENT|SV_ITEM_SOURCE_BAG;
        policy->inventory_first=policy->unprefer_bag=policy->name_search=true;
        policy->command='v';
        break;
    case SV_ITEM_ACTION_DROP: policy->prompt="Drop what?"; break;
    case SV_ITEM_ACTION_DESTROY: policy->prompt="Destroy what?"; break;
    case SV_ITEM_ACTION_WIELD: case SV_ITEM_ACTION_WIELD_SECONDARY:
        policy->prompt="Wear/Wield which item?";
        policy->sources=SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_BAG;
        break;
    case SV_ITEM_ACTION_TAKE_OFF:
        policy->prompt="Take off which item?";
        policy->sources=SV_ITEM_SOURCE_EQUIPMENT;
        break;
    case SV_ITEM_ACTION_SWAP:
        policy->prompt="Swap which item?";
        policy->inventory_first=policy->check_multi=true;
        break;
    case SV_ITEM_ACTION_INSCRIBE:
        policy->prompt="Inscribe what?";
        policy->special=true;
        break;
    case SV_ITEM_ACTION_UNINSCRIBE: policy->prompt="Uninscribe what?"; break;
    case SV_ITEM_ACTION_AUTOINSCRIBE: policy->prompt="Apply inscription to what?"; break;
    default: sv_item_use_policy(action,items,policy); break;
    }
}

SvItemActionStep sv_item_action_selected(SvItemAction action, const SvItems *items,
                                       const SvItem *item, int slot, bool alternate,
                                       bool verified, bool whole, const int version[6])
{
    SvItemActionStep step = {.kind=SV_ITEM_STEP_SEND,.slot=slot,.amount=1};
    switch (action) {
    case SV_ITEM_ACTION_THROW: step.kind=SV_ITEM_STEP_DIRECTION; break;
    case SV_ITEM_ACTION_WIELD: step.packet=SV_ITEM_PACKET_WIELD; break;
    case SV_ITEM_ACTION_WIELD_SECONDARY: step.packet=SV_ITEM_PACKET_WIELD2; break;
    case SV_ITEM_ACTION_SWAP: step.packet=swap_packet(items,item,slot); break;
    case SV_ITEM_ACTION_TAKE_OFF:
        step.packet=SV_ITEM_PACKET_TAKE_OFF;
        if (item->count > 1 && verified &&
            sv_item_action_version_after(version, (int[6]){4,4,7,0,0,0})) {
            step.packet=SV_ITEM_PACKET_TAKE_OFF_AMT;
            step.kind=SV_ITEM_STEP_AMOUNT;
            step.maximum=item->count;
        }
        break;
    case SV_ITEM_ACTION_DROP: case SV_ITEM_ACTION_DESTROY: {
        bool drop = action == SV_ITEM_ACTION_DROP;
        step.packet=drop?SV_ITEM_PACKET_DROP:SV_ITEM_PACKET_DESTROY;
        if (item->count <= 1) break;
        bool equipped = slot >= SV_ITEM_EQUIPMENT && slot < SV_ITEM_TOTAL;
        if (sv_item_action_cheap_stack(item, whole, verified) && (!drop || !equipped)) {
            step.amount=item->count;
        } else {
            step.kind=SV_ITEM_STEP_AMOUNT;
            step.maximum=item->count;
            int keep = drop ? sv_item_action_guard_count(item) : 0;
            if (drop) step.amount=keep < item->count ? item->count - keep : item->count;
        }
        break;
    }
    case SV_ITEM_ACTION_INSCRIBE: step.kind=SV_ITEM_STEP_TEXT; break;
    case SV_ITEM_ACTION_UNINSCRIBE: case SV_ITEM_ACTION_AUTOINSCRIBE: break;
    default: return sv_item_use_selected(action,items,item,slot,alternate,verified,whole,version);
    }
    return step;
}

SvItemActionStep sv_item_action_amount(SvItemAction action, int slot, int32_t amount,
                                      const int version[6])
{
    SvItemActionStep step = {.kind=SV_ITEM_STEP_SEND,.slot=slot,.amount=amount};
    switch (action) {
    case SV_ITEM_ACTION_DROP: step.packet=SV_ITEM_PACKET_DROP; break;
    case SV_ITEM_ACTION_DROP_GOLD:
        step.packet=SV_ITEM_PACKET_DROP_GOLD;
        if (!amount) step.kind=SV_ITEM_STEP_FINISH;
        break;
    case SV_ITEM_ACTION_DESTROY:
        step.packet=SV_ITEM_PACKET_DESTROY;
        if (!amount) step.kind=SV_ITEM_STEP_FINISH;
        break;
    case SV_ITEM_ACTION_TAKE_OFF: step.packet=SV_ITEM_PACKET_TAKE_OFF_AMT; break;
    default: return sv_item_use_amount(action,slot,amount,version);
    }
    return step;
}
