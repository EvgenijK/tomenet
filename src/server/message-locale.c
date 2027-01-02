#define SERVER
#include "angband.h"
#include "../common/item-locale.h"

/* Compose before sending. The legacy formatter uses a shared buffer that
 * can be reused during ESP forwarding. */
void msg_composed(int Ind, const char *key, struct locale_args args, const char *legacy) {
	const char *pattern = locale_server_text(LANG_RU, key, NULL);
	char text[ITEM_DISPLAY_BYTES + LOCALE_TEXT], original[1024];

	/* Directed moderation notices may contain hostnames and private
	 * reasons. Even a missing translation must not forward those via ESP. */
	if (private_notice(key)) {
		if (!locale_expand(text, sizeof(text), pattern, args)) text[0] = 0;
		msg_direct(Ind, text, legacy);
		return;
	}
	if (!locale_expand(text, sizeof(text), pattern, args) || !locale_text_valid(text) ||
	    strlen(legacy) >= sizeof(original)) {
		msg_print(Ind, legacy);
		return;
	}
	strcpy(original, legacy);
	msg_translated(Ind, text, original);
}

/* Only the three built-in competitions have fixed descriptions.
 * Adventure modules can supply arbitrary titles and prose. */
static cptr event_prefix(const global_event_type *event) {
	switch (event->getype) {
	case GE_HIGHLANDER: return "msg.event.highlander";
	case GE_ARENA_MONSTER: return "msg.event.arena_monster";
	case GE_DUNGEON_KEEPER: return "msg.event.dungeon_keeper";
	default: return NULL;
	}
}

cptr event_title_ru(const global_event_type *event) {
	char key[LOCALE_KEY];
	cptr prefix = event_prefix(event);
	if (!prefix) return event->title;
	snprintf(key, sizeof(key), "%s.title", prefix);
	return locale_server_text(LANG_RU, key, event->title);
}

void event_description(int Ind, const global_event_type *event, int number, int row) {
	char key[LOCALE_KEY];
	cptr prefix = event_prefix(event);
	if (row < 0 || row >= 10) return;
	if (!prefix) {
		msg_print(Ind, event->description[row]);
		return;
	}
	snprintf(key, sizeof(key), "%s.%d", prefix, row);
	msg_composed(Ind, key, (struct locale_args){.number = number}, event->description[row]);
}

/* Only cast_rune_spell passes these component names. Never do this
 * lookup on player chat, free-form inscriptions or macro input. */
void spell_effect_notice(int Ind, cptr key, cptr rune, int value, cptr fallback) {
	char name[LOCALE_TEXT] = "", word[LOCALE_KEY];
	size_t used = 0;
	while (*rune) {
		size_t len = strcspn(rune, " ");
		if (!len || len >= sizeof(word)) goto original;
		memcpy(word, rune, len);
		word[len] = 0;
		const char *id = locale_key_for("spell.rune.", word);
		const char *part = id ? locale_event(LANG_RU, id) : NULL;
		if (!part) goto original;
		int n = snprintf(name + used, sizeof(name) - used, "%s%s", used ? " / " : "", part);
		if (n < 0 || (size_t)n >= sizeof(name) - used) goto original;
		used += n;
		rune += len;
		if (*rune) rune++;
	}
	msg_composed(Ind, key, (struct locale_args){.name = name, .number = value}, fallback);
	return;
original:
	msg_print(Ind, fallback);
}

/* Only inspect the object to protect user text. Never look up a hidden
 * artifact, type or property. Inventory mode 4 marks the exact offset,
 * equipment and shops (mode 3) only include the visible suffix itself. */
static int inscription(const object_type *obj, const char *visible, int *length) {
	*length = 0;
	if (item_custom_name(obj->tval, obj->sval) || obj->questor) return -1;
	const char *mark = strchr(visible, '\373');
	if (mark && mark[1]) {
		*length = (unsigned char)mark[1] - 1;
		if (strlen(mark + 2) < (size_t)*length) { *length = 0; return -1; }
		return mark - visible;
	}
	const char *user = obj->note ? strchr(quark_str(obj->note), '#') : NULL;
	if (!user || !*++user) return 0;
	const char *at = strstr(visible, user);
	if (!at || at == visible || strstr(at + 1, user)) return -1;
	*length = strlen(user);
	return at - visible;
}

const char *item_wire_name(char *out, size_t capacity, const object_type *obj, const char *visible) {
	int length;
	int note = inscription(obj, visible, &length);
	return item_encode(out, capacity, visible, note, length);
}

void display_item_ru(char *name, const object_type *obj, const char *visible) {
	int length;
	int note = inscription(obj, visible, &length);
	item_display_marked_ru(name, ITEM_DISPLAY_BYTES, visible, note, length, ITEM_DISPLAY_BYTES);
}

void msg_item(int Ind, const char *key, const object_type *obj, const char *visible, int amount, const char *legacy) {
	char name[ITEM_DISPLAY_BYTES];
	display_item_ru(name, obj, visible);
	msg_composed(Ind, key, (struct locale_args){.name = name, .number = amount}, legacy);
}

void msg_inventory(int Ind, const char *action, const object_type *obj, const char *visible, char slot, char subslot) {
	char name[ITEM_DISPLAY_BYTES], label[8], english[MSG_LEN];
	const char *key = locale_key_for("inventory.action.", action);
	const char *verb = key ? locale_event(LANG_RU, key) : NULL;

	if (subslot) snprintf(label, sizeof(label), "(%c)(%c)", slot, subslot);
	else snprintf(label, sizeof(label), "(%c)", slot);
	snprintf(english, sizeof(english), "%s %s %s.", action, visible, label);
	if (!verb) {
		msg_print(Ind, english);
		return;
	}
	display_item_ru(name, obj, visible);
	char item[ITEM_DISPLAY_BYTES + sizeof(label) + 1];
	snprintf(item, sizeof(item), "%s %s", name, label);
	msg_composed(Ind, "msg.inventory", (struct locale_args){.name = item, .extra = verb}, english);
}

void msg_place(int Ind, const char *key, const char *place) {
	const char *id = locale_key_for("place.", place);
	const char *name = id ? locale_event(LANG_RU, id) : NULL;
	char english[MSG_LEN];
	if (!strcmp(key, "msg.enter"))
		snprintf(english, sizeof(english), "\377%cYou enter %s..", COLOUR_DUNGEON, place);
	else
		snprintf(english, sizeof(english), "\374\377i***\377B You discovered the %s a new dungeon, '\377U%s\377B',",
		    !strcmp(key, "msg.stairs") ? "staircase to" : "location of", place);
	msg_composed(Ind, key, (struct locale_args){.name = name ? name : place}, english);
}
