#ifndef SV_ITEM_INSCRIPTION_H
#define SV_ITEM_INSCRIPTION_H
#include "session/items.h"
#include "settings/startup-ins.h"

bool sv_item_inscription_matches(const char *pattern, const char *name);
/* A borrowed result. NULL means no command; an empty tag requests removal. */
const char *sv_item_inscription(const SvStartupIns *, const SvItem *, bool in_bag);
const char *sv_item_inscription_forced(const SvStartupIns *, const SvItem *,
    bool in_bag, bool *already_inscribed);
#endif
