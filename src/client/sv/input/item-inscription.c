#include "input/item-inscription.h"
#include "settings/item-inscription.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"

SvResult sv_item_inscription_send(SvProtocol *protocol, const SvStartupIns *ins,
    const SvItem *item, int slot, const char *text, SvItemInscriptionAction action,
    bool local_enabled, bool server_enabled, bool chemical_enabled)
{
    if (action == SV_INSCRIBE_MANUAL) return sv_protocol_inscribe(protocol, slot, text);
    if (action == SV_INSCRIBE_REMOVE) return sv_protocol_send_inscription(protocol, slot, "");
    if (!item) return SV_OK;

    bool already_inscribed = false;
    const char *tag = local_enabled ? sv_item_inscription_forced(ins, item,
        slot >= SV_ITEM_BAG_MULTIPLIER, &already_inscribed) : NULL;
    if (tag) return sv_protocol_send_inscription(protocol, slot, tag);
    if (already_inscribed || item->inscription_length) return SV_OK;
    if (server_enabled || (chemical_enabled && item->tval == TV_CHEMICAL))
        return sv_protocol_autoinscribe(protocol, slot);
    return SV_OK;
}

SvResult sv_item_inscription_batch(SvItemInscriptionBatch *batch, SvProtocol *protocol,
    const SvItems *items, const SvStartupIns *ins, bool local_enabled,
    bool server_enabled, bool chemical_enabled)
{
    while (batch->parent < SV_ITEM_TOTAL) {
        int parent = batch->parent;
        const SvItem *container = sv_items_find(items, parent);
        unsigned capacity = container && container->revision <= batch->revision ?
            sv_items_bag_capacity(items, parent) : 0;
        if (batch->child >= (int)capacity) {
            ++batch->parent;
            batch->child = -1;
            continue;
        }
        int slot = batch->child < 0 ? parent :
            (parent + 1) * SV_ITEM_BAG_MULTIPLIER + batch->child;
        const SvItem *item = sv_items_find(items, slot);
        /* Incoming updates may replace a slot while the output buffer drains. */
        if (item && item->revision <= batch->revision) {
            SvResult result = sv_item_inscription_send(protocol, ins, item, slot, NULL,
                SV_INSCRIBE_AUTO, local_enabled, server_enabled, chemical_enabled);
            if (result != SV_OK) return result;
        }
        ++batch->child;
    }
    batch->active = false;
    return SV_OK;
}
