#ifndef SV_ITEM_USE_H
#define SV_ITEM_USE_H

#include "input/item-action.h"

void sv_item_use_policy(SvItemAction, const SvItems *, SvItemSelectPolicy *);
SvItemActionStep sv_item_use_selected(SvItemAction, const SvItems *, const SvItem *,
    int slot, bool alternate, bool verified, bool whole_stack, const int version[6]);
SvItemActionStep sv_item_use_amount(SvItemAction, int slot, int32_t amount,
    const int version[6]);
/* Preserve the selected item's identity; skill lookup belongs to the app. */
SvItemActionStep sv_item_use_dispatch(const SvItems *, const SvItem *, int slot,
    const int version[6], bool has_matching_skill);

#endif
