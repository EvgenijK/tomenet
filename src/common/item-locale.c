#include "item-locale.h"
#include "i18n.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Keep both the UTF-8 code point and the two-byte TomeNET colour token
 * intact. An escaped colour marker occupies one cell. */
static int copy_cells(char *out, size_t capacity, const char *text, int limit) {
	const char *p = text;
	int cells = 0;

	if (!capacity) return 0;
	while (*p && cells < limit) {
		const char *next = p;
		int width = 1;
		if ((unsigned char)*next == 255) {
			if (!next[1]) break;
			width = (unsigned char)next[1] == 255;
			next += 2;
		} else utf8_next(&next);
		if ((size_t)(next - text) >= capacity) break;
		p = next;
		cells += width;
	}
	if (out != text) memmove(out, text, p - text);
	out[p - text] = 0;
	return cells;
}

int item_clip(char *text, int cells) {
	return copy_cells(text, strlen(text) + 1, text, cells);
}

static const char *translated(const char *prefix, const char *english) {
	const char *key = locale_key_for(prefix, english);
	return key ? locale_event(LANG_RU, key) : NULL;
}

/* Undo only the inflections actually used by object_desc(). Resolve the
 * complete phrase, e.g. "Pairs of Soft Leather Boots", never a substring. */
static const char *base_name(const char *name, int count) {
	const char *v = locale_key_for("item.base.", name);
	char stem[LOCALE_TEXT];
	const char *of;
	size_t n;

	if (v || count == 1) return v;
	if (!strcmp(name, "Lembais")) return locale_key_for("item.base.", "Lembas");
	of = strstr(name, " of ");
	if (!of) of = strstr(name, " for ");
	if (!of) of = strstr(name, " - ");
	if (!of) of = strstr(name, ", ");
	n = of ? (size_t)(of - name) : strlen(name);
	if (n < 2 || name[n - 1] != 's') return NULL;
	memcpy(stem, name, n - 1);
	strcpy(stem + n - 1, name + n);
	v = locale_key_for("item.base.", stem);
	if (v || n < 3 || name[n - 2] != 'e') return v;
	strcpy(stem + n - 2, name + n);
	v = locale_key_for("item.base.", stem);
	if (v) return v;
	if (n >= 4 && !strncmp(name + n - 4, "ices", 4)) {
		strcpy(stem + n - 4, "ex");
		strcat(stem, name + n);
		return locale_key_for("item.base.", stem);
	}
	if (n >= 4 && !strncmp(name + n - 4, "ides", 4)) {
		strcpy(stem + n - 4, "is");
		strcat(stem, name + n);
		return locale_key_for("item.base.", stem);
	}
	if (name[n - 3] != 'v') return NULL;
	strcpy(stem + n - 3, "ff");
	strcat(stem, name + n);
	return locale_key_for("item.base.", stem);
}

struct item_words {
	const char *base;
	const char *prefix[2];
	const char *flavor;
	const char *spell;
	const char *suffix;
	const char *ego;
	const char *quoted;
	char amount[LOCALE_TEXT];
};

/* Parse visible fragments only. Even for a fully identified object the
 * client must not assume anything about a hidden subtype or a random name. */
static int match_base(char *name, int count, struct item_words *words) {
	char *p;

	words->base = base_name(name, count);
	if (words->base) return 1;

	/* Cheques expose the value as decimal gold on the wire. Never infer
	 * the amount from object fields or parse an arbitrary inscription. */
	p = strstr(name, " worth ");
	if (p && (!strncmp(name, "Cheque ", 7) || !strncmp(name, "Cheques ", 8))) {
		const char *pattern = locale_event(LANG_RU, "item.cheque.value");
		const char *number = p + 7, *end = number;
		int value = 0;
		while (*end >= '0' && *end <= '9') {
			int digit = *end++ - '0';
			if (value > (INT_MAX - digit) / 10) return 0;
			value = value * 10 + digit;
		}
		if (!pattern || !strstr(pattern, "{n}") || end == number || strcmp(end, " Au")) return 0;
		*p = 0;
		words->base = base_name(name, count);
		*p = ' ';
		if (!words->base) return 0;
		locale_render(words->amount, pattern, value);
		words->suffix = words->amount;
		return 1;
	}

	/* The random title of a scroll is not a translatable string. */
	p = strstr(name, " titled \"");
	if (!p) p = strstr(name, " \"");
	if (p && name[strlen(name) - 1] == '"') {
		*p = 0;
		words->base = base_name(name, count);
		*p = ' ';
		if (words->base) {
			words->quoted = strchr(p, '"');
			return 1;
		}
	}
	/* A known appearance, e.g. "Light Brown", is independent of "Healing". */
	for (p = strchr(name, ' '); p; p = strchr(p + 1, ' ')) {
		const char *flavor;
		*p = 0;
		flavor = locale_key_for("item.flavor.", name);
		*p = ' ';
		if (flavor && (words->base = base_name(p + 1, count))) {
			words->flavor = flavor;
			return 1;
		}
	}
	return 0;
}

static int match_item(char *name, int count, int definite, int allow_ego, struct item_words *words) {
	if (match_base(name, count, words)) return 1;
	/* Single-spell books have a visible spell name, not a device effect. */
	char *of = strstr(name, " of ");
	if (of) {
		*of = 0;
		const char *book = base_name(name, count);
		int spell = book && (!strncmp(name, "Spell Scroll", 12) || !strncmp(name, "Spell Crystal", 13) ||
			!strncmp(name, "Prayer Scroll", 13) || !strncmp(name, "Spellbook", 9));
		*of = ' ';
		if (spell && (words->spell = locale_key_for("spell.name.", of + 4))) {
			words->base = book;
			return 1;
		}
	}
	for (char *p = strchr(name, ' '); p; p = strchr(p + 1, ' ')) {
		/* Only identified artifacts get the definite article. Equipment
		 * and homes may otherwise show a player inscription as a suffix. */
		const char *suffix = definite ? locale_key_for("art.", p + 1) : NULL;
		if (!suffix) {
			const char *effect = p + 1;
			/* The server's abbreviated names omit "of". */
			if (!strncmp(effect, "of ", 3)) effect += 3;
			suffix = locale_key_for("item.effect.", effect);
		}
		if (!suffix) continue;
		*p = 0;
		if (match_base(name, count, words)) {
			words->suffix = suffix;
			return 1;
		}
		/* A visible effect may itself be followed by one ego property,
		 * e.g. "Iron Rods of Probing of the Istari". Bound the recursion. */
		if (allow_ego && !definite && !strncmp(p + 1, "of ", 3)) {
			const char *ego = locale_key_for("item.effect.ego.", p + 4);
			if (ego && match_item(name, count, 0, 0, words)) {
				words->ego = ego;
				return 1;
			}
		}
		*p = ' ';
	}
	return 0;
}

/* object_desc can put one or two modifiers before the base. Try the
 * complete name first so an Elven Cloak remains a single object kind. */
static int match_visible(char *name, int count, int definite, struct item_words *words) {
	for (int i = 0; ; i++) {
		if (match_item(name, count, definite, 1, words)) return 1;
		if (i == 2 || definite) return 0;
		char *p = name;
		while ((p = strchr(p, ' '))) {
			*p = 0;
			words->prefix[i] = locale_key_for("item.prefix.", name);
			*p++ = ' ';
			if (words->prefix[i]) break;
		}
		if (!p) return 0;
		name = p;
	}
}

/* Recognise only complete fields produced by object_desc. Keep the signs
 * and original decimal digits, even for zero charges or negative bonuses. */
static int detail(char *out, size_t capacity, const char *field) {
	const char *number = field, *unit = NULL, *suffix = NULL;
	int value = 0;
	if (!strncmp(number, "with ", 5)) number += 5;
	const char *p = number;
	if (*p == '+' || *p == '-') p++;
	const char *digits = p;
	while (*p >= '0' && *p <= '9') {
		if (value > 9999999) return 0;
		value = value * 10 + *p++ - '0';
	}
	if (p == digits) {
		suffix = translated("item.detail.", field);
		if (!suffix) return 0;
		return snprintf(out, capacity, "%s", suffix);
	}
	if (*p != ' ') return 0;
	const char *what = p + 1;
	if (!strcmp(what, "charge") || !strcmp(what, "charges")) unit = "charge";
	else if (!strcmp(what, "charge total") || !strcmp(what, "charges total")) unit = "charge total";
	else if (!strcmp(what, "attack") || !strcmp(what, "attacks")) unit = "attack";
	else {
		suffix = translated("item.detail.", what);
		if (!suffix) return 0;
		if (!strncmp(what, "turns of ", 9)) unit = "turn";
		else if (!strncmp(what, "hours of ", 9)) unit = "hour";
	}
	if (unit) {
		unit = translated("item.unit.", unit);
		if (!unit) return 0;
		unit = locale_count_form(LANG_RU, value, unit);
	}
	return snprintf(out, capacity, "%.*s %s%s%s", (int)(p - number), number,
		unit ? unit : "", unit && suffix ? " " : "", suffix ? suffix : "");
}

/* Only the first brace group can denote ownership/level. The second may
 * contain arbitrary user text, including strings such as "(charging)". */
static int append_details(char *out, size_t capacity, const char *tail) {
	const char *p = tail;
	int owner = 0;
	while (*p) {
		if (*p == '{') {
			if (owner++) break;
			p = strchr(p, '}');
			if (!p) break;
		} else if (*p == '(' || (!owner && *p == '[')) {
			char field[LOCALE_TEXT];
			const char *end = strchr(p, *p == '[' ? ']' : ')');
			if (!end || end - p >= LOCALE_TEXT) break;
			memcpy(field, p + 1, end - p - 1);
			field[end - p - 1] = 0;
			size_t prefix = p + 1 - tail;
			if (prefix >= capacity) return 0;
			int n;
			if (*p == '[') {
				const char *hint = translated("item.read.", field);
				n = hint ? snprintf(out + prefix, capacity - prefix, "%s", hint) : 0;
			} else n = detail(out + prefix, capacity - prefix, field);
			if (n < 0 || (size_t)n >= capacity - prefix) return 0;
			if (n) {
				memcpy(out, tail, prefix);
				out += prefix + n;
				capacity -= prefix + n;
				tail = end;
			}
			p = end;
		}
		p++;
	}
	if (strlen(tail) >= capacity) return 0;
	strcpy(out, tail);
	return 1;
}

static int append_words(char *out, size_t capacity, const struct item_words *words) {
	const char *pieces[] = {
		words->quoted ? " " : NULL, words->quoted,
		words->spell ? " «" : NULL, words->spell, words->spell ? "»" : NULL,
		words->suffix ? " " : NULL, words->suffix,
		words->ego ? " " : NULL, words->ego,
		words->flavor ? " (" : NULL, words->flavor, words->flavor ? ")" : NULL,
		words->prefix[0] ? " (" : NULL, words->prefix[0],
		words->prefix[1] ? ", " : NULL, words->prefix[1], words->prefix[0] ? ")" : NULL
	};
	size_t used = 0;
	for (size_t i = 0; i < sizeof(pieces) / sizeof(pieces[0]); i++) {
		if (!pieces[i]) continue;
		size_t len = strlen(pieces[i]);
		if (used + len >= capacity) return -1;
		memcpy(out + used, pieces[i], len);
		used += len;
	}
	out[used] = 0;
	return (int)used;
}

/* Only parse the visible name. The same parser supports legacy servers. */
static int parse_item(const char *visible, int protected_at, struct item_words *words,
    int *quantity, int *lead, int *tail, char name[LOCALE_TEXT]) {
	const char *begin = visible, *end;
	int count = 1, prefix;
	size_t n;
	if (protected_at < 0 || !*visible) return 0;
	while ((unsigned char)*begin == 255 && begin[1] && (unsigned char)begin[1] != 255) begin += 2;
	prefix = (int)(begin - visible);
	int definite = !strncmp(begin, "The ", 4) || !strncmp(begin, "the ", 4);
	if (definite) begin += 4;
	else if (!strncmp(begin, "an ", 3)) begin += 3;
	else if (!strncmp(begin, "a ", 2)) begin += 2;
	else if (!strncmp(begin, "no more ", 8)) {
		count = 0;
		begin += 8;
	} else if (*begin >= '0' && *begin <= '9') {
		count = 0;
		while (*begin >= '0' && *begin <= '9') {
			if (count > 9999) return 0;
			count = count * 10 + *begin++ - '0';
		}
		if (!count || *begin++ != ' ') return 0;
		prefix = (int)(begin - visible);
	}

	/* Separate the visible name from level, bonuses, runes and inscriptions. */
	end = begin + strcspn(begin, "{[(<\377");
	if (protected_at && protected_at < end - visible) end = visible + protected_at;
	while (end > begin && end[-1] == ' ') end--;
	if (end <= begin) return 0;
	n = end - begin;
	if (n >= LOCALE_TEXT) return 0;
	memcpy(name, begin, n);
	name[n] = 0;
	if (!match_visible(name, count, definite, words)) {
		/* A random artifact can have a generated proper name. Preserve
		 * an unknown quoted title as an opaque suffix. */
		const char *quote = definite ? strstr(begin, " '") : NULL;
		if (!quote || quote >= end || end[-1] != '\'') return 0;
		end = quote;
		memcpy(name, begin, end - begin);
		name[end - begin] = 0;
		memset(words, 0, sizeof(*words));
		if (!match_visible(name, count, definite, words)) return 0;
	}
	*quantity = count;
	*lead = prefix;
	*tail = (int)(end - visible);
	return 1;
}

/* Within a negotiated %S field: RS, 5 decimal numbers, 7 optional
 * dictionary keys, RS, then the original name. No server object IDs.
 * An opaque name (note = -1) must never be guessed at by the client. */
const char *item_encode(char *out, size_t capacity, const char *visible, int note, int note_len) {
	struct item_words w = {0};
	char name[LOCALE_TEXT];
	int count = 0, prefix = 0, tail = 0;
	if (!*visible) return visible;
	if (note >= 0 && parse_item(visible, note, &w, &count, &prefix, &tail, name) && !w.quoted && !w.amount[0]) {
		int n = snprintf(out, capacity, "\036%d|%d|%d|%d|%d|%s|%s|%s|%s|%s|%s|%s\036%s",
		    count, prefix, tail, note, note_len, w.base, w.prefix[0] ? w.prefix[0] : "",
		    w.prefix[1] ? w.prefix[1] : "", w.flavor ? w.flavor : "", w.spell ? w.spell : "",
		    w.suffix ? w.suffix : "", w.ego ? w.ego : "", visible);
		if (n > 0 && (size_t)n < capacity) return out;
	}
	/* A lengthy or special title can still carry its inscription boundary. */
	if (note) {
		int n = snprintf(out, capacity, "\036%d|%d\036%s", note, note_len, visible);
		if (n > 0 && (size_t)n < capacity) return out;
	}
	return visible;
}

static int read_number(char **cursor, int *value) {
	char *p = *cursor;
	int result = 0;
	if (*p < '0' || *p > '9') return 0;
	do {
		if (result > 9999) return 0;
		result = result * 10 + *p++ - '0';
	} while (*p >= '0' && *p <= '9');
	if (*p != '|' && *p) return 0;
	*cursor = *p ? p + 1 : p;
	*value = result;
	return 1;
}

int item_decode(struct item_caption *slot, char *wire, size_t name_capacity) {
	struct item_caption next = {0}, *c = &next;
	if (*wire != '\036') {
		if (strlen(wire) >= name_capacity) return 0;
		*slot = next;
		return 1;
	}
	char *p = wire + 1, *name = strchr(p, '\036');
	if (!name) return 0;
	*name++ = 0;
	int len = (int)strlen(name);
	if ((size_t)len >= name_capacity) return 0;
	if (!strcmp(p, "-1|0")) c->note = -1;
	else {
		int a, b;
		if (!read_number(&p, &a) || !read_number(&p, &b)) return 0;
		if (*p) {
			c->count = a;
			c->prefix = b;
			if (!read_number(&p, &c->tail) || !read_number(&p, &c->note) ||
			    !read_number(&p, &c->note_len) || b >= c->tail || c->tail > len) return 0;
			char *fields[] = {c->base, c->left, c->right, c->flavor, c->spell, c->suffix, c->ego};
			const char *domains[] = {"item.base.", "item.prefix.", "item.prefix.", "item.flavor.",
			    "spell.name.", "item.effect.", "item.effect.ego."};
			for (int i = 0; i < 7; i++) {
				size_t n = strspn(p, "abcdefghijklmnopqrstuvwxyz0123456789._");
				if (n >= LOCALE_KEY || p[n] != (i == 6 ? 0 : '|')) return 0;
				if (n && strncmp(p, domains[i], strlen(domains[i])) &&
				    !(i == 5 && !strncmp(p, "art.", 4))) return 0;
				memcpy(fields[i], p, n);
				p += n + (i != 6);
			}
			if (!*c->base || (c->note && c->note < c->tail)) return 0;
		} else {
			c->note = a;
			c->note_len = b;
		}
		if ((!c->note && c->note_len) || c->note > len || c->note_len > len - c->note) return 0;
	}
	*slot = next;
	memmove(wire, name, len + 1);
	return 1;
}

static int render_item(char *out, size_t capacity, const char *visible, const struct item_caption *c, int protected_at, int cells) {
	char name[LOCALE_TEXT], result[LOCALE_TEXT * 5];
	struct item_words words = {0};
	const char *end, *slot, *noun;
	int count, prefix, tail, length;
	if (protected_at >= 0 && c && c->note) protected_at = c->note;
	if (protected_at < 0 || !*visible) goto original;
	if (*visible == '(' && (slot = translated("item.slot.", visible)))
		return copy_cells(out, capacity, slot, cells);

	if (c && *c->base) {
		count = c->count;
		prefix = c->prefix;
		tail = c->tail;
		if ((size_t)tail > strlen(visible) || (protected_at && tail > protected_at)) goto original;
		words.base = c->base;
		words.prefix[0] = c->left;
		words.prefix[1] = c->right;
		words.flavor = c->flavor;
		words.spell = c->spell;
		words.suffix = c->suffix;
		words.ego = c->ego;
	} else if (!parse_item(visible, protected_at, &words, &count, &prefix, &tail, name)) goto original;
	end = visible + tail;
	const char **parts[] = {&words.base, &words.prefix[0], &words.prefix[1], &words.flavor,
	    &words.spell, &words.suffix, &words.ego};
	for (size_t i = 0; i < sizeof(parts) / sizeof(*parts); i++) {
		const char *key = *parts[i];
		if (!key || !*key) *parts[i] = NULL;
		else if (key != words.amount && !(*parts[i] = locale_event(LANG_RU, key))) goto original;
	}
	noun = locale_count_form(LANG_RU, count, words.base);
	length = snprintf(result, sizeof(result), "%.*s%s%s", prefix, visible,
		count == 0 ? "0 " : count > 1 && !strchr(words.base, '|') ? "x " : "", noun);
	if (length < 0 || (size_t)length >= sizeof(result)) goto original;
	int added = append_words(result + length, sizeof(result) - length, &words);
	if (added < 0) goto original;
	length += added;
	/* Copy only the opaque portion. Charges, fuel and other fields after
	 * the inscription still belong to the game. With legacy offsets alone
	 * there is no safe boundary, so preserve the entire remainder. */
	if (protected_at > 0 && c && c->note_len > 0) {
		int resume = protected_at + c->note_len;
		if (resume < tail || (size_t)resume > strlen(visible) ||
		    (size_t)(length + resume - tail) >= sizeof(result)) goto original;
		memcpy(result + length, end, resume - tail);
		length += resume - tail;
		end = visible + resume;
		protected_at = 0;
	}
	if (protected_at || !append_details(result + length, sizeof(result) - length, end)) {
		if (strlen(end) >= sizeof(result) - length) goto original;
		strcpy(result + length, end);
	}
	length = strlen(result);
	/* Prefer a complete original over clipping an inscription or a bonus. */
	if ((utf8_cells(result) > cells || (size_t)length >= capacity) &&
	    utf8_cells(visible) <= cells && strlen(visible) < capacity) goto original;
	return copy_cells(out, capacity, result, cells);
original:
	return copy_cells(out, capacity, visible, cells);
}

int item_display_marked_ru(char *out, size_t capacity, const char *visible, int note, int note_len, int cells) {
	struct item_caption c = {.note = note, .note_len = note_len};
	return render_item(out, capacity, visible, &c, note, cells);
}

int item_display_ru(char *out, size_t capacity, const char *visible, int protected_at, int cells) {
	return render_item(out, capacity, visible, NULL, protected_at, cells);
}

int item_display_caption(char *out, size_t capacity, const char *visible, const struct item_caption *caption, int protected_at, int cells) {
	if (!i18n_is_ru()) return copy_cells(out, capacity, visible, cells);
	return render_item(out, capacity, visible, caption, protected_at, cells);
}

int item_display_name(char *out, size_t capacity, const char *visible, int protected_at, int cells) {
	if (!i18n_is_ru()) return copy_cells(out, capacity, visible, cells);
	return item_display_ru(out, capacity, visible, protected_at, cells);
}
