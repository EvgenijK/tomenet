#ifndef TOMENET_ITEM_LOCALE_H
#define TOMENET_ITEM_LOCALE_H

#include <stddef.h>
#include "i18n.h"

/* Seals and wrapped gifts have ordinary visible names. The remaining
 * TV_SPECIAL subtypes can hold custom text rather than object names. */
#ifdef TV_SPECIAL
static inline int item_custom_name(int tval, int sval) {
	return tval == TV_SPECIAL && sval != SV_SEAL &&
		(sval < SV_GIFT_WRAPPING_START || sval > SV_GIFT_WRAPPING_END);
}
#endif

/* Render the visible wire name into a separate buffer. A positive offset
 * protects an embedded #-inscription. Negative protects the entire name.
 * Returns occupied cells, ignoring colour codes. */
#define ITEM_DISPLAY_BYTES 512
/* Offsets refer to the canonical visible name. Do not retain catalog
 * pointers: the client can install a new translation while a slot is open. */
struct item_caption {
	int count, prefix, tail, note, note_len;
	char base[LOCALE_KEY], left[LOCALE_KEY], right[LOCALE_KEY], flavor[LOCALE_KEY];
	char spell[LOCALE_KEY], suffix[LOCALE_KEY], ego[LOCALE_KEY];
};
const char *item_encode(char *out, size_t capacity, const char *visible, int note, int note_len);
int item_decode(struct item_caption *caption, char *wire, size_t name_capacity);
int item_display_caption(char *out, size_t capacity, const char *visible, const struct item_caption *caption, int protected_at, int cells);
int item_display_name(char *out, size_t capacity, const char *visible, int protected_at, int cells);
/* Server rendering is per recipient and never changes the global language. */
int item_display_marked_ru(char *out, size_t capacity, const char *visible, int note, int note_len, int cells);
int item_display_ru(char *out, size_t capacity, const char *visible, int protected_at, int cells);
int item_clip(char *text, int cells);

#endif
