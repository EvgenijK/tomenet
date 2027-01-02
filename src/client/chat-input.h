#ifndef TOMENET_CHAT_INPUT_H
#define TOMENET_CHAT_INPUT_H

#include "../common/i18n.h"
#include <string.h>

/* Cursor and buffer limits are byte offsets. Only the viewport uses cells. */
static inline int chat_previous(const char *text, int at) {
	if (at > 0) {
		at--;
		while (at && ((unsigned char)text[at] & 0xc0) == 0x80) at--;
	}
	return at;
}

static inline int chat_next(const char *text, int at) {
	const char *p = text + at;
	utf8_next(&p);
	return p - text;
}

static inline int chat_word_char(const char *text, int at) {
	unsigned char ch = text[at];
	return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
	       (ch >= '0' && ch <= '9') || ch >= 0x80;
}

static inline int chat_word_left(const char *text, int at) {
	while (at && !chat_word_char(text, chat_previous(text, at))) at = chat_previous(text, at);
	while (at && chat_word_char(text, chat_previous(text, at))) at = chat_previous(text, at);
	return at;
}

static inline int chat_word_right(const char *text, int at) {
	while (text[at] && !chat_word_char(text, at)) at = chat_next(text, at);
	while (text[at] && chat_word_char(text, at)) at = chat_next(text, at);
	return at;
}

/* Return the first visible byte and the cursor's column within that slice. */
static inline int chat_view(const char *text, int at, int width, int *column) {
	int start = strlen(text);
	if (at > start) at = start;
	for (int i = 0; i < width && start; i++) start = chat_previous(text, start);
	if (start > at) start = at;
	*column = 0;
	for (int i = start; i < at; i = chat_next(text, i)) (*column)++;
	return start;
}

static inline void chat_delete(char *text, int *end, int from, int to) {
	memmove(text + from, text + to, *end - to + 1);
	*end -= to - from;
}

/* Only printable ASCII and Cyrillic are enabled for chat. */
static inline int chat_printable(unsigned cp, int unicode) {
	return (cp >= 32 && cp < 127) || (unicode && cp >= 0x400 && cp <= 0x4ff);
}

static inline int chat_prefix(const char *text, int max_bytes, int unicode) {
	const char *p = text;
	while (*p) {
		const char *start = p;
		unsigned cp = utf8_next(&p);
		if (p - text > max_bytes || !chat_printable(cp, unicode)) return start - text;
	}
	return p - text;
}

/* Truncation never consumes part of a character. Preserve the editable suffix. */
static inline int chat_insert(char *text, int limit, int *end, int *at, const char *input, int unicode) {
	int n = chat_prefix(input, limit - *end, unicode);
	memmove(text + *at + n, text + *at, *end - *at);
	memcpy(text + *at, input, n);
	*at += n;
	*end += n;
	text[*end] = 0;
	return n;
}

/* The legacy input queue uses signed bytes for both keys and text.
 * NAVI_KEY_LEFT (0x83), for example, is also the second byte of "у".
 * Navigation is only suppressed after a complete lead byte. */
enum chat_key_result { CHAT_COMMAND, CHAT_PENDING, CHAT_INSERTED, CHAT_FULL };

static inline enum chat_key_result chat_key_byte(unsigned char *lead, unsigned char key,
		char *text, int limit, int *end, int *at) {
	if (*lead) {
		char rune[] = {(char)*lead, (char)key, 0};
		*lead = 0;
		if ((key & 0xc0) == 0x80)
			return chat_insert(text, limit, end, at, rune, 1) ? CHAT_INSERTED : CHAT_FULL;
	}
	if (key >= 0xd0 && key <= 0xd3) {
		*lead = key;
		return CHAT_PENDING;
	}
	return CHAT_COMMAND;
}

/* Retain the full UTF-8 tail or discard only the item shortcut. The
 * overhead includes colour start/reset, extra colon and separator. */
static inline int chat_item_fits(const char *text, size_t capacity, int at, int shortcut,
		const char *item, const char *where) {
	const char *tail = text + at + shortcut;
	size_t extra = where ? strlen(where) + 1 : 2;
	if (strchr(where ? where : item, ':')) extra++;
	if (*tail) extra += 2 + (*tail == '\\');
	return strlen(text) - shortcut + strlen(item) + extra < capacity;
}

/* Clipboard text never injects a control code. Escape literal chat markers
 * before clipping and keep both bytes of an escaped pair together. */
static inline int chat_paste(char *out, int limit, const char *input, int global, int unicode) {
	int used = 0, pos = 0;
	if (*input == '/') global = 0;
	while (*input) {
		const char *start = input;
		unsigned cp = utf8_next(&input);
		if (cp == '\r' || cp == '\n') {
			if (!used || out[used - 1] == ' ') continue;
			cp = ' ';
			start = " ";
		}
		if (!chat_printable(cp, unicode)) continue;
		int n = cp < 128 ? 1 : (int)(input - start);
		int duplicate = cp == '{' || (cp == ':' && global && pos > 0 && pos <= NAME_LEN);
		if (used + n + duplicate > limit) break;
		if (duplicate) {
			out[used++] = cp;
			if (cp == ':') global = 0;
		}
		memcpy(out + used, start, n);
		used += n;
		pos++;
	}
	out[used] = 0;
	return used;
}

#endif
