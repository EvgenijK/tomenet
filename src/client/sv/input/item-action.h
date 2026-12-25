#ifndef SV_ITEM_ACTION_H
#define SV_ITEM_ACTION_H

#include "input/item-selector.h"
#include "protocol/protocol.h"

typedef enum {
    SV_ITEM_ACTION_NONE, SV_ITEM_ACTION_DROP, SV_ITEM_ACTION_DROP_GOLD,
    SV_ITEM_ACTION_DESTROY, SV_ITEM_ACTION_WIELD, SV_ITEM_ACTION_WIELD_SECONDARY,
    SV_ITEM_ACTION_TAKE_OFF, SV_ITEM_ACTION_SWAP, SV_ITEM_ACTION_INSCRIBE,
    SV_ITEM_ACTION_UNINSCRIBE, SV_ITEM_ACTION_AUTOINSCRIBE,
    SV_ITEM_ACTION_QUAFF, SV_ITEM_ACTION_READ, SV_ITEM_ACTION_REFILL,
    SV_ITEM_ACTION_EAT, SV_ITEM_ACTION_AIM_WAND, SV_ITEM_ACTION_USE_STAFF,
    SV_ITEM_ACTION_ZAP_ROD, SV_ITEM_ACTION_STACK, SV_ITEM_ACTION_STOW,
    SV_ITEM_ACTION_UNSTOW, SV_ITEM_ACTION_INSPECT,
    SV_ITEM_ACTION_ACTIVATE, SV_ITEM_ACTION_USE_SELECTED,
    SV_ITEM_ACTION_THROW,
    SV_ITEM_ACTION_LAST = SV_ITEM_ACTION_THROW
} SvItemAction;

typedef enum {
    SV_ITEM_STEP_FINISH, SV_ITEM_STEP_SELECT, SV_ITEM_STEP_AMOUNT, SV_ITEM_STEP_CONFIRM,
    SV_ITEM_STEP_DIRECTION, SV_ITEM_STEP_TEXT, SV_ITEM_STEP_SEND,
    SV_ITEM_STEP_SKILL, SV_ITEM_STEP_TRAP, SV_ITEM_STEP_BROWSE
} SvItemActionStepKind;

typedef struct {
    SvItemActionStepKind kind;
    SvItemPacket packet;
    int slot;
    int32_t amount, maximum;
    const char *notice;
} SvItemActionStep;

void sv_item_action_policy(SvItemAction, const SvItems *, SvItemSelectPolicy *);
SvItemActionStep sv_item_action_selected(SvItemAction, const SvItems *, const SvItem *,
    int slot, bool alternate, bool verified, bool whole_stack, const int version[6]);
SvItemActionStep sv_item_action_amount(SvItemAction, int slot, int32_t amount,
    const int version[6]);
int sv_item_action_guard_count(const SvItem *);
bool sv_item_action_cheap_stack(const SvItem *, bool whole, bool verified);
bool sv_item_action_version_after(const int version[6], const int threshold[6]);
bool sv_item_action_menu_allowed(SvItemAction, const SvItem *, int slot, bool alternate);
/* Source zero means the resolved gameplay keymap command. */
SvItemAction sv_item_action_binding(unsigned char key, SvItemSource source);
#endif
