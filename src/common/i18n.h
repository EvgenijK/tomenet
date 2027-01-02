#ifndef TOMENET_I18N_H
#define TOMENET_I18N_H

#include <stddef.h>

#define LOCALE_PROTOCOL 1
#define LOCALE_CHAT_FLAG 0x40
#define LOCALE_FIELDS_FLAG 0x20
/* Style bits for rendered PKT_LOCAL_MESSAGE lines with an empty key. */
#define LOCALE_COLOR 0xff
#define LOCALE_CONTINUE 0x100
#define LOCALE_IMPORTANT 0x200
#define LOCALE_ALL 0x400
#define LOCALE_CHAT_ONLY 0x800
#define LOCALE_LIMIT (512 * 1024)
#define LOCALE_DIGEST 33
#define LOCALE_KEY 64
#define LOCALE_TEXT 256

enum { LANG_EN, LANG_RU, LANG_COUNT };
struct catalog;
unsigned utf8_next(const char **p);
int utf8_cells(const char *text);
const char *locale_line(char *out, size_t bytes, int cells, const char *s);
int locale_private_chat(const char *text);
int locale_chat(const char *text);
void locale_chat_ascii(char *out, const char *text);
int locale_text_valid(const char *text);
void i18n_set_language(const char *code);
int i18n_is_ru(void);
void i18n_client_init(const char *root);
const char *tr(const char *key, const char *fallback);
int i18n_server_reload(const char *root);
const char *locale_server_text(int lang, const char *key, const char *fallback);
/* Form results remain valid for the next seven form selections. */
const char *locale_count_form(int lang, int number, const char *forms);
const char *locale_noun_form(const char *forms, int form);
const char *spell_display(const char *prefix, const char *english, int width);
const char *locale_source(const char *key);
const char *locale_key_for(const char *prefix, const char *exact_english);
const char *locale_monster(int lang, const char *key);
const char *locale_event(int lang, const char *key);
const char *locale_digest(int lang);
const char *locale_snapshot(int lang, size_t *size);
struct locale_args {
	const char *name, *acc, *extra;
	int number;
	const char *actor;
	int amount;
};
int locale_expand(char *out, size_t capacity, const char *pattern, struct locale_args args);
void locale_render(char *out, const char *text, int value);
void locale_client_connect(const char *dir, const char *host, int port);
int locale_install(const char *bytes, size_t size, const char *digest);
unsigned short locale_transfer(int ind, const char *data, size_t size);
#endif
