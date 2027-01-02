#ifndef TOMENET_TRAP_LOCALE_H
#define TOMENET_TRAP_LOCALE_H

#include "../common/i18n.h"

/* Use only the label selected by the visibility check. Different trap
 * types can share a name and unidentified traps must stay anonymous. */
static inline const char *trap_display_ru(const char *visible) {
	const char *key = locale_key_for("trap.name.", visible);
	const char *text = key ? locale_event(LANG_RU, key) : NULL;
	return text ? text : visible;
}

#endif
