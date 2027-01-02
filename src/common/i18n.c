/* UTF-8 data catalogs. The network can replace only the data bundle.
 * No translated string is executed as a script or used as a printf format. */
#include "i18n.h"
#include "md5.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

struct entry { const char *key, *text; };
struct catalog {
	char *bytes, *lines;
	size_t size, count;
	char digest[LOCALE_DIGEST];
	struct entry *entries, *by_text;
};

static struct catalog *ui, *events[LANG_COUNT], *messages[LANG_COUNT], *cached;
static char cache_path[1024];
static int language = -1;

/* Also used for legacy display strings: consume a single byte on bad input. */
unsigned utf8_next(const char **p) {
	const unsigned char *s = (const unsigned char *)*p;
	unsigned first = *s, cp, n, i;
	if (!first) return 0;
	(*p)++;
	if (first < 0xc2 || first > 0xf4) return first;
	n = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
	cp = first & (0x7f >> n);
	for (i = 1; i < n; i++) {
		if ((s[i] & 0xc0) != 0x80) return first;
		cp = (cp << 6) | (s[i] & 63);
	}
	if ((n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) ||
	    (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff) return first;
	*p += n - 1;
	return cp;
}

/* The supported Latin and Cyrillic alphabets use one cell per character. */
int utf8_cells(const char *text) {
	int cells = 0;
	while (*text) {
		if ((unsigned char)*text == 255 && text[1]) {
			if ((unsigned char)text[1] == 255) cells++;
			text += 2;
		} else {
			utf8_next(&text);
			cells++;
		}
	}
	return cells;
}

int locale_text_valid(const char *text) {
	while (*text) {
		const char *start = text;
		unsigned cp = utf8_next(&text);
		if (cp < 32 || (cp >= 127 && cp < 160) ||
		    (cp >= 128 && text == start + 1)) return 0;
	}
	return 1;
}

static void checksum(char *out, const char *bytes, size_t size) {
	unsigned char digest[16];
	MD5_CTX ctx;
	MD5Init(&ctx);
	MD5Update(&ctx, (const unsigned char *)bytes, (unsigned)size);
	MD5Final(digest, &ctx);
	for (int i = 0; i < 16; i++) sprintf(out + i * 2, "%02x", digest[i]);
}

static int compare_entry(const void *a, const void *b) {
	return strcmp(((const struct entry *)a)->key, ((const struct entry *)b)->key);
}

static int compare_text(const void *a, const void *b) {
	return strcmp(((const struct entry *)a)->text, ((const struct entry *)b)->text);
}

static int compare_text_and_key(const void *a, const void *b) {
	int cmp = compare_text(a, b);
	return cmp ? cmp : compare_entry(a, b);
}

static void dispose(struct catalog *c) {
	if (!c) return;
	free(c->by_text);
	free(c->entries);
	free(c->lines);
	free(c->bytes);
	free(c);
}

static int valid_template(const char *text) {
	/* Exactly zero or one integer slot. Reserve room for a signed int. */
	const char *slot = strpbrk(text, "{}");
	if (slot && (strncmp(slot, "{n}", 3) || strpbrk(slot + 3, "{}"))) return 0;
	return strlen(text) <= 150 && utf8_cells(text) + (slot ? 8 : 0) <= 79;
}

/* Keep the short line contract for ordinary events, including item.cursed
 * and quest.remaining. The other domains have their own bounded renderers. */
static int valid_entry(const char *key, const char *text) {
	if (!strncmp(key, "help.", 5)) return 1; /* printable colour notation */
	if (!strncmp(key, "item.base.", 10) || !strncmp(key, "item.unit.", 10)) {
		const char *first = strchr(text, '|');
		if (!first) return 1;
		const char *second = strchr(first + 1, '|');
		return first != text && second && second > first + 1 && second[1] && !strchr(second + 1, '|');
	}
	if (!strncmp(key, "item.effect.", 12) || !strncmp(key, "item.flavor.", 12) ||
	    !strncmp(key, "item.slot.", 10) || !strncmp(key, "art.", 4))
		return !strpbrk(text, "{}|");
	if (!strncmp(key, "quest.", 6) && strcmp(key, "quest.remaining")) {
		for (const char *p = text; (p = strstr(p, "$$")); p += 3)
			if (!p[2] || !strchr("NTrQc", p[2])) return 0;
		return !strpbrk(text, "{}");
	}
	int monster = !strncmp(key, "monster.", 8);
	int composite = !strncmp(key, "msg.", 4);
	if (!monster && !composite && strncmp(key, "spell.", 6)) return valid_template(text);
	if (!strncmp(key, "spell.name.", 11) && utf8_cells(text) > 22) return 0;
	if (!strncmp(key, "spell.school.", 13) && utf8_cells(text) > 16) return 0;
	const char *slot = text;
	while ((slot = strpbrk(slot, "{}"))) {
		if ((monster || composite) && !strncmp(slot, "{name}", 6)) slot += 6;
		else if (monster && !strncmp(slot, "{acc}", 5)) slot += 5;
		else if ((monster || composite) && !strncmp(slot, "{n}", 3)) slot += 3;
		else if (composite && !strncmp(slot, "{extra}", 7)) slot += 7;
		else if (composite && !strncmp(slot, "{actor}", 7)) slot += 7;
		else if (composite && !strncmp(slot, "{amount}", 8)) slot += 8;
		else if (!monster && !composite && !strncmp(slot, "{spell}", 7)) slot += 7;
		else return 0;
	}
	return 1;
}

static struct catalog *parse(const char *bytes, size_t size, int is_ui) {
	struct catalog *c;
	char *line, *next;
	size_t capacity = 1;
	if (!size || size > LOCALE_LIMIT || memchr(bytes, 0, size)) return NULL;
	c = calloc(1, sizeof(*c));
	if (!c) return NULL;
	for (size_t i = 0; i < size; i++) if (bytes[i] == '\n') capacity++;
	c->bytes = malloc(size);
	c->lines = malloc(size + 1);
	c->entries = calloc(capacity, sizeof(*c->entries));
	if (!c->bytes || !c->lines || !c->entries) goto invalid;
	memcpy(c->bytes, bytes, size);
	c->size = size;
	checksum(c->digest, bytes, size);
	memcpy(c->lines, bytes, size);
	c->lines[size] = 0;
	for (line = c->lines; line; line = next) {
		char *value;
		next = strchr(line, '\n');
		if (next) *next++ = 0;
		if (*line && line[strlen(line)-1] == '\r') line[strlen(line)-1] = 0;
		if (!*line || *line == '#') continue;
		value = strchr(line, '\t');
		if (!value || value == line || value - line >= LOCALE_KEY) goto invalid;
		*value++ = 0;
		if (line[strspn(line, "abcdefghijklmnopqrstuvwxyz0123456789._")]) goto invalid;
		if (!*value || strlen(value) > 240 || !locale_text_valid(value)) goto invalid;
		if (!is_ui && !valid_entry(line, value)) goto invalid;
		c->entries[c->count++] = (struct entry){line, value};
	}
	if (!c->count) goto invalid;
	qsort(c->entries, c->count, sizeof(struct entry), compare_entry);
	for (size_t i = 1; i < c->count; i++)
		if (!strcmp(c->entries[i-1].key, c->entries[i].key)) goto invalid;
	return c;
invalid:
	dispose(c);
	return NULL;
}

static const char *lookup(const struct catalog *c, const char *key) {
	struct entry query = {key, NULL}, *e;
	if (!c) return NULL;
	e = bsearch(&query, c->entries, c->count, sizeof(query), compare_entry);
	return e ? e->text : NULL;
}

static struct catalog *load_file(const char *path, int is_ui) {
	FILE *file = fopen(path, "rb");
	struct catalog *c = NULL;
	char *bytes;
	if (!file) return NULL;
	bytes = malloc(LOCALE_LIMIT + 1);
	if (bytes) {
		size_t n = fread(bytes, 1, LOCALE_LIMIT + 1, file);
		if (!ferror(file)) c = parse(bytes, n, is_ui);
		free(bytes);
	}
	fclose(file);
	return c;
}

/* The same byte-for-byte bundle is used on disk and over PKT_FILE. Keep
 * English reverse lookups local, independent of server-supplied translations. */
static struct catalog *load_bundle(const char *root, int lang) {
	static const char *names[] = {"events", "items", "monsters", "spells", "quests"};
	char path[1024] = "";
	char *bytes = malloc(LOCALE_LIMIT + 1);
	size_t used = 0;
	struct catalog *c = NULL;
	if (!bytes) return NULL;
	for (size_t i = 0; i < sizeof(names)/sizeof(*names); i++) {
		int n = snprintf(path, sizeof(path), "%slocale/%s/%s.tsv", root,
			lang == LANG_RU ? "ru" : "en", names[i]);
		if (n < 0 || (size_t)n >= sizeof(path)) goto fail;
		FILE *file = fopen(path, "rb");
		if (!file) goto fail;
		size_t len = fread(bytes + used, 1, LOCALE_LIMIT + 1 - used, file);
		int error = ferror(file);
		fclose(file);
		if (error || !len || used + len > LOCALE_LIMIT) goto fail;
		used += len;
		if (bytes[used-1] != '\n') bytes[used++] = '\n';
		if (used > LOCALE_LIMIT) goto fail;
	}
	c = parse(bytes, used, 0);
	if (!c) goto fail;
	if (lang == LANG_EN) {
		size_t size = c->count * sizeof(struct entry);
		c->by_text = malloc(size);
		if (!c->by_text) goto fail;
		memcpy(c->by_text, c->entries, size);
		qsort(c->by_text, c->count, sizeof(struct entry), compare_text_and_key);
	}
	free(bytes);
	return c;
fail:
	fprintf(stderr, "Cannot load locale bundle through %s\n", path);
	free(bytes);
	dispose(c);
	return NULL;
}

static struct catalog *load(const char *root, int lang, const char *name) {
	char path[1024];
	struct catalog *c;
	int n = snprintf(path, sizeof(path), "%slocale/%s/%s.tsv", root, lang == LANG_RU ? "ru" : "en", name);
	if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
	c = load_file(path, !strcmp(name, "ui"));
	if (!c) fprintf(stderr, "Cannot load locale catalog: %s\n", path);
	return c;
}

void i18n_set_language(const char *code) {
	if (code && !strcmp(code, "ru")) language = LANG_RU;
	if (code && !strcmp(code, "en")) language = LANG_EN;
}

int i18n_is_ru(void) {
	if (language < 0) {
		language = LANG_EN;
		i18n_set_language(getenv("TOMENET_LANG"));
	}
	return language == LANG_RU;
}

void i18n_client_init(const char *root) {
	int lang = i18n_is_ru();
	dispose(ui);
	ui = load(root, lang, "ui");
	dispose(cached);
	cached = NULL;
	for (int i = 0; i <= lang; i++) {
		dispose(events[i]);
		events[i] = load_bundle(root, i);
	}
}

const char *tr(const char *key, const char *fallback) {
	const char *s = lookup(ui, key);
	return s ? s : fallback;
}

static int compatible(const struct catalog *base, const struct catalog *other) {
	if (!base || !other) return 0;
	for (size_t i = 0; i < other->count; i++) {
		const struct entry *e = &other->entries[i];
		const char *s = lookup(base, e->key);
		if (!s) continue;
		static const char *const fields[] = {
			"{n}", "{spell}", "{name}", "{acc}", "{extra}", "{actor}", "{amount}", "$$N", "$$T", "$$r", "$$Q", "$$c"
		};
		for (size_t j = 0; j < sizeof(fields)/sizeof(*fields); j++) {
			const char *field = fields[j];
			const char *a = s, *b = e->text;
			while ((a = strstr(a, field))) {
				b = strstr(b, field);
				if (!b) return 0;
				a += strlen(field);
				b += strlen(field);
			}
			if (strstr(b, field)) return 0;
		}
	}
	return 1;
}

int i18n_server_reload(const char *root) {
	struct catalog *ev[LANG_COUNT], *msg[LANG_COUNT];
	for (int i = 0; i < LANG_COUNT; i++) {
		ev[i] = load_bundle(root, i);
		msg[i] = load(root, i, "server");
	}
	int ok = compatible(ev[LANG_EN], ev[LANG_RU]) && compatible(msg[LANG_EN], msg[LANG_RU]);
	for (int i = 0; i < LANG_COUNT; i++) {
		dispose(ok ? events[i] : ev[i]);
		dispose(ok ? messages[i] : msg[i]);
		if (ok) {
			events[i] = ev[i];
			messages[i] = msg[i];
		}
	}
	return ok;
}

const char *locale_server_text(int lang, const char *key, const char *fallback) {
	const char *s = lookup(messages[lang], key);
	if (!s) s = lookup(messages[LANG_EN], key);
	return s ? s : fallback;
}

const char *locale_event(int lang, const char *key) {
	const char *s = lookup(cached, key);
	return s ? s : lookup(events[lang], key);
}

const char *locale_source(const char *key) {
	return lookup(events[LANG_EN], key);
}

const char *locale_key_for(const char *prefix, const char *exact_english) {
	const struct catalog *c = events[LANG_EN];
	struct entry query = {NULL, exact_english};
	if (!c || !c->by_text || !exact_english || !prefix) return NULL;
	const struct entry *e = bsearch(&query, c->by_text, c->count, sizeof(query), compare_text);
	if (!e) return NULL;
	while (e > c->by_text && !strcmp(e[-1].text, exact_english)) e--;
	for (; e < c->by_text + c->count && !strcmp(e->text, exact_english); e++)
		if (!strncmp(e->key, prefix, strlen(prefix))) return e->key;
	return NULL;
}

const char *locale_monster(int lang, const char *key) {
	return locale_event(lang, key);
}

const char *locale_digest(int lang) {
	const struct catalog *c = cached ? cached : events[lang];
	return c ? c->digest : "";
}

const char *locale_snapshot(int lang, size_t *size) {
	const struct catalog *c = events[lang];
	*size = c ? c->size : 0;
	return c ? c->bytes : NULL;
}

void locale_render(char *out, const char *text, int value) {
	const char *slot = strstr(text, "{n}");
	if (slot) snprintf(out, LOCALE_TEXT, "%.*s%d%s", (int)(slot - text), text, value, slot + 3);
	else snprintf(out, LOCALE_TEXT, "%s", text);
}

/* Substitute only fields in the template. An inscription or a player name
 * containing braces or '%' remains literal. Never publish a partial field. */
int locale_expand(char *out, size_t capacity, const char *pattern, struct locale_args args) {
	char number[16];
	size_t used = 0;
	if (!pattern || !capacity) return 0;
	while (*pattern) {
		const char *piece;
		size_t len;
		if (!strncmp(pattern, "{name}", 6)) {
			piece = args.name;
			pattern += 6;
		} else if (!strncmp(pattern, "{acc}", 5)) {
			piece = args.acc;
			pattern += 5;
		} else if (!strncmp(pattern, "{extra}", 7)) {
			piece = args.extra;
			pattern += 7;
		} else if (!strncmp(pattern, "{actor}", 7)) {
			piece = args.actor;
			pattern += 7;
		} else if (!strncmp(pattern, "{n}", 3) || !strncmp(pattern, "{amount}", 8)) {
			int amount = pattern[1] == 'a';
			snprintf(number, sizeof(number), "%d", amount ? args.amount : args.number);
			piece = number;
			pattern += amount ? 8 : 3;
		} else {
			if (*pattern == '{' || *pattern == '}' || used + 1 >= capacity) return 0;
			out[used++] = *pattern++;
			continue;
		}
		if (!piece) return 0;
		len = strlen(piece);
		if (len >= capacity - used) return 0;
		memcpy(out + used, piece, len);
		used += len;
	}
	out[used] = 0;
	return used != 0;
}

void locale_client_connect(const char *dir, const char *host, int port) {
	char id[LOCALE_DIGEST];
	int n;
	dispose(cached);
	cached = NULL;
	/* Server-provided filenames are never used for catalog writes. */
	checksum(id, host, strlen(host));
	n = snprintf(cache_path, sizeof(cache_path), "%s/locale-%s-%d-%s.tsv",
		dir, id, port, i18n_is_ru() ? "ru" : "en");
	if (n < 0 || (size_t)n >= sizeof(cache_path)) {
		cache_path[0] = 0;
		return;
	}
	cached = load_file(cache_path, 0);
	if (cached && events[language] && !compatible(events[language], cached)) {
		dispose(cached);
		cached = NULL;
	}
}

static int save_cache(const char *bytes, size_t size) {
	char tmp[sizeof(cache_path) + 16];
	FILE *file;
	if (!cache_path[0]) return 0;
#ifdef _WIN32
	snprintf(tmp, sizeof(tmp), "%s.tmp", cache_path);
	file = fopen(tmp, "wb");
#else
	snprintf(tmp, sizeof(tmp), "%s.XXXXXX", cache_path);
	int fd = mkstemp(tmp);
	if (fd < 0) return 0;
	file = fdopen(fd, "wb");
	if (!file) {
		close(fd);
		remove(tmp);
		return 0;
	}
#endif
	if (!file) return 0;
	int ok = fwrite(bytes, 1, size, file) == size;
	if (fclose(file)) ok = 0;
#ifdef _WIN32
	if (ok) ok = MoveFileExA(tmp, cache_path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
	if (ok) ok = rename(tmp, cache_path) == 0;
#endif
	if (!ok) remove(tmp);
	return ok;
}

int locale_install(const char *bytes, size_t size, const char *digest) {
	struct catalog *c = parse(bytes, size, 0);
	if (!c || strcmp(c->digest, digest) ||
	    (events[language] && !compatible(events[language], c)) || !save_cache(bytes, size)) {
		dispose(c);
		return 0;
	}
	dispose(cached);
	cached = c;
	return 1;
}

/* Forms come from a catalog (at most 240 bytes), and may be nested in a
 * single formatting call. An invariant noun needs only one entry. */
const char *locale_noun_form(const char *forms, int form) {
	static char words[8][LOCALE_TEXT];
	static unsigned cursor;
	const char *start = forms, *end;
	if (!forms || !strchr(forms, '|')) return forms;
	for (int i = 0; i < form && i < 6; i++) {
		end = strchr(start, '|');
		if (!end) { start = forms; break; }
		start = end + 1;
	}
	if (!*start || *start == '|' || form > 5) start = forms;
	size_t len = strcspn(start, "|");
	if (len >= LOCALE_TEXT) return "";
	char *word = words[cursor++ % 8];
	memcpy(word, start, len);
	word[len] = 0;
	return word;
}

const char *locale_count_form(int lang, int number, const char *forms) {
	unsigned n = number < 0 ? 0u - (unsigned)number : (unsigned)number;
	int form;
	if (lang != LANG_RU) form = n == 1 ? 0 : 1;
	else if (n % 100 >= 11 && n % 100 <= 14) form = 2;
	else if (n % 10 == 1) form = 0;
	else form = n % 10 >= 2 && n % 10 <= 4 ? 1 : 2;
	return locale_noun_form(forms, form);
}

/* Consume one display line, never splitting a code point or a TomeNET
 * colour pair. 'bytes' includes the terminator. Callers reserve prefix space. */
const char *locale_line(char *out, size_t bytes, int cells, const char *s) {
	const char *p = s, *space = NULL;
	while (*p && cells > 0) {
		const char *next = p;
		int width = 1;
		if ((unsigned char)*p == 255 && p[1]) {
			width = (unsigned char)p[1] == 255;
			next += 2;
		} else utf8_next(&next);
		if ((size_t)(next - s) >= bytes) break;
		if (*p == ' ' && p != s) space = p;
		p = next;
		cells -= width;
	}
	if (*p && *p != ' ' && space) p = space;
	memcpy(out, s, p - s);
	out[p - s] = 0;
	while (*p == ' ') p++;
	return p;
}

int locale_private_chat(const char *text) {
	return !strncmp(text, "\375\377g", 3) || !strncmp(text, "\375\377s[", 4);
}

/* Return 1 for valid Cyrillic chat, 0 for ordinary ASCII with optional
 * legacy colour/paste markers and -1 for invalid mixed input. */
int locale_chat(const char *text) {
	int result = 0;
	while (*text) {
		unsigned char ch = *text;
		if (ch == 255 || ch == 250) {
			unsigned char code = text[1];
			if ((code < 32 || code > 126) && code != 255 && code != 250) return -1;
			text += 2;
			continue;
		}
		if (ch >= 32 && ch <= 126) {
			text++;
			continue;
		}
		unsigned cp = utf8_next(&text);
		if (cp < 0x400 || cp > 0x4ff) return -1;
		result = 1;
	}
	return result;
}

/* Fall back to an ASCII representation for clients without UTF-8 input or
 * display. One letter consumes at most the original two bytes. */
void locale_chat_ascii(char *out, const char *text) {
	static const char *const letters[] = {
		"A","B","V","G","D","E","Zh","Z","I","Y","K","L","M","N","O","P",
		"R","S","T","U","F","Kh","Ts","Ch","Sh","Sh","'","Y","'","E","Yu","Ya",
		"a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p",
		"r","s","t","u","f","kh","ts","ch","sh","sh","'","y","'","e","yu","ya"
	};
	while (*text) {
		const char *prev = text;
		unsigned cp = utf8_next(&text);
		if (cp >= 0x400 && cp <= 0x4ff) {
			const char *word = cp >= 0x410 && cp <= 0x44f ? letters[cp - 0x410] :
				cp == 0x401 ? "Yo" : cp == 0x451 ? "yo" : "?";
			while (*word) *out++ = *word++;
		} else while (prev < text) *out++ = *prev++;
	}
	*out = 0;
}

/* The Lua formatter measures %s columns in bytes. Pad here by cells,
 * leaving spell IDs, targeting, macros and chat links in their original form. */
const char *spell_display(const char *prefix, const char *english, int width) {
	static char row[LOCALE_TEXT];
	const char *key = i18n_is_ru() ? locale_key_for(prefix, english) : NULL;
	const char *text = key ? locale_event(LANG_RU, key) : NULL;
	if (!text) text = english;
	if (width <= 0 || width > 50) return utf8_cells(text) <= 79 ? text : english;
	const char *p = text;
	int cells = 0;
	while (*p && cells < width) {
		utf8_next(&p);
		cells++;
	}
	memcpy(row, text, p - text);
	memset(row + (p - text), ' ', width - cells);
	row[(p - text) + width - cells] = 0;
	return row;
}
