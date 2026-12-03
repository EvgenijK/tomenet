#ifndef SV_ITEM_INSCRIPTION_H
#define SV_ITEM_INSCRIPTION_H
#include "session/items.h"
#include "settings/startup-ins.h"

/* A borrowed result. NULL means no command; an empty tag requests removal. */
const char *sv_item_inscription(const SvStartupIns *, const SvItem *, bool in_bag);
#endif
