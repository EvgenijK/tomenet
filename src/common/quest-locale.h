#ifndef TOMENET_QUEST_LOCALE_H
#define TOMENET_QUEST_LOCALE_H

#include "i18n.h"
#include <string.h>

/* Text is matched on its original contents, not a row number. A server may
 * have customised the quest file or the help text independently. */
static inline const char *quest_lookup(const char *prefix, const char *english) {
	const char *key = locale_key_for(prefix, english);
	return key ? locale_event(LANG_RU, key) : NULL;
}

/* Undo init1.c's keyword highlighting for lookup. Keep the actual keyword
 * between brackets in the translation, so the existing command still works. */
static inline const char *quest_dialogue_text(const char *source, char highlight) {
	char raw[LOCALE_TEXT];
	if (!strncmp(source, "//", 2) || strlen(source) >= sizeof(raw)) return NULL;
	strcpy(raw, source);
	for (char *p = raw; *p; p++) {
		if ((unsigned char)*p != 255) continue;
		if (p[1] == highlight) p[0] = p[1] = '[';
		else if (p[1] == '-') p[0] = p[1] = ']';
		else return NULL;
		p++;
	}
	return quest_lookup("quest.text.", raw);
}

/* Only expand the display fields used in the distributed quests.
 * Do not pass translated text to the Lua evaluator or a format function. */
static inline const char *quest_expand(char *out, size_t bytes, const char *text,
	const char *name, const char *title, const char *race, const char *actor) {
	size_t used = 0;
	if (!text || !bytes || !strncmp(text, "//", 2)) return NULL;
	while (*text) {
		const char *field = text;
		size_t len = 1;
		if (text[0] == '$' && text[1] == '$') {
			switch (text[2]) {
			case 'c': /* Lua elder advice uses the class as the form of address. */
			case 'N': field = name; break;
			case 'T': field = title; break;
			case 'r': field = race; break;
			case 'Q': field = actor; break;
			default: return NULL;
			}
			if (!field) return NULL;
			len = strlen(field);
			text += 3;
		} else text++;
		if (len >= bytes - used) return NULL;
		memcpy(out + used, field, len);
		used += len;
	}
	out[used] = 0;
	return out;
}

/* Lua already chose this advice based on the player's actual condition.
 * The only variable in these messages is the lower-case class name. */
static inline const char *quest_advice(const char *text, const char *class_name) {
	char raw[LOCALE_TEXT];
	const char *ru = quest_lookup("quest.advice.", text);
	if (ru || !class_name || !*class_name) return ru;
	const char *start = strstr(text, class_name);
	if (!start || strlen(text) + 3 >= sizeof(raw)) return NULL;
	memcpy(raw, text, start - text);
	strcpy(raw + (start - text), "$$c");
	strcat(raw, start + strlen(class_name));
	return quest_lookup("quest.advice.", raw);
}

/* Wire help starts with the line attribute. Inline colours are specified by
 * the printable \{X notation in both .hlp and the catalogs. */
static inline const char *quest_help_line(char *out, size_t bytes, const char *wire) {
	char raw[LOCALE_TEXT];
	size_t n = 0;
	if ((unsigned char)*wire == 255 && wire[1]) wire += 2;
	while (*wire) {
		if (n + 2 >= sizeof(raw)) return NULL;
		if ((unsigned char)*wire == 255) {
			raw[n++] = '\\';
			raw[n++] = '{';
			wire++;
		} else raw[n++] = *wire++;
	}
	raw[n] = 0;
	const char *text = quest_lookup("help.line.", raw);
	if (!text || strlen(text) >= bytes) return NULL;
	n = 0;
	while (*text) {
		if (text[0] == '\\' && text[1] == '{') {
			if (!text[2] || !strchr("BwgsD", text[2])) return NULL;
			out[n++] = '\377';
			text += 2;
		} else out[n++] = *text++;
	}
	out[n] = 0;
	return utf8_cells(out) <= 79 ? out : NULL;
}

#endif
