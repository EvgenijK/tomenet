#ifndef SV_INPUT_ITEM_INSCRIPTION_H
#define SV_INPUT_ITEM_INSCRIPTION_H
#include "protocol/protocol.h"
#include "settings/startup-ins.h"

typedef enum {
    SV_INSCRIBE_MANUAL, SV_INSCRIBE_REMOVE, SV_INSCRIBE_AUTO
} SvItemInscriptionAction;

typedef struct {
    uint64_t revision;
    int parent;
    int child;
    bool active;
} SvItemInscriptionBatch;

SvResult sv_item_inscription_send(SvProtocol *, const SvStartupIns *,
    const SvItem *, int slot, const char *, SvItemInscriptionAction,
    bool local_enabled, bool server_enabled, bool chemical_enabled);
SvResult sv_item_inscription_batch(SvItemInscriptionBatch *, SvProtocol *,
    const SvItems *, const SvStartupIns *, bool local_enabled, bool server_enabled,
    bool chemical_enabled);
#endif
