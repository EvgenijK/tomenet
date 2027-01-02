#include "i18n.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Run with the repository as cwd and a disposable copy of lib/locale. */
int main(int argc, char **argv) {
	char text[LOCALE_TEXT], digest[LOCALE_DIGEST];
	size_t size;
	const char *bytes;
	assert(argc == 2);
	assert(utf8_cells("AБё\377rя\377\377") == 5);
	assert(locale_text_valid("Ёж"));
	assert(!locale_text_valid("\xffw"));
	assert(!locale_text_valid("A\xd0"));
	assert(!locale_text_valid("\xed\xa0\x80"));
	assert(!locale_text_valid("\xc0\xaf"));
	assert(!locale_text_valid("\xf4\x90\x80\x80"));

	struct locale_args args = {.name = "100% {n}", .extra = "тест", .number = INT_MIN};
	assert(locale_expand(text, sizeof(text), "{extra} {name} {n}", args));
	assert(!strcmp(text, "тест 100% {n} -2147483648"));
	assert(!locale_expand(text, sizeof(text), "{actor}", args));
	args.actor = "Alice {amount}";
	args.amount = INT_MAX;
	assert(locale_expand(text, sizeof(text), "{actor} {amount} {n} {name}", args));
	assert(!strcmp(text, "Alice {amount} 2147483647 -2147483648 100% {n}"));
	assert(!locale_expand(text, 3, "{extra}", args));
	assert(!locale_expand(text, sizeof(text), "{acc}", args));
	assert(!locale_expand(text, sizeof(text), "{unknown}", args));
	assert(i18n_server_reload("lib/"));
	assert(!strcmp(locale_server_text(LANG_EN, "stairs.no.up", ""), "I see no up staircase here."));
	assert(!strcmp(locale_server_text(LANG_RU, "stairs.no.up", ""), "Здесь нет лестницы наверх."));
	assert(!strcmp(locale_server_text(LANG_RU, "missing", "fallback"), "fallback"));
	locale_render(text, locale_event(LANG_RU, "steal.gold"), 22);
	assert(!strcmp(text, "Вы крадёте 22 золота."));
	locale_render(text, "x={n} 100%", INT_MIN);
	assert(!strcmp(text, "x=-2147483648 100%"));

	i18n_set_language("en");
	i18n_client_init("lib/");
	assert(!strcmp(tr("ui.hud.rookie", ""), "Rookie"));
	i18n_set_language("ru");
	i18n_client_init("lib/");
	assert(!strcmp(tr("ui.hud.rookie", ""), "Новичок"));
	assert(!strcmp(tr("missing", "English"), "English"));

	/* Use a second root to simulate a newer server revision. */
	assert(i18n_server_reload(argv[1]));
	strcpy(digest, locale_digest(LANG_RU));
	bytes = locale_snapshot(LANG_RU, &size);
	assert(bytes && size && size <= LOCALE_LIMIT);
	static char snapshot[LOCALE_LIMIT];
	memcpy(snapshot, bytes, size);
	char path[1024];
	snprintf(path, sizeof(path), "%slocale/ru/events.tsv", argv[1]);
	const char *invalid[] = {
		"item.cursed\t{invalid}\n", "item.base.test\tone|two\n", "quest.msg.test\t$$X\n",
		"msg.invalid\t{slot}\n", "msg.invalid\t{spell}\n", "monster.bad\t{target}\n", "spell.bad\t{target}\n",
		"a\tOK\na\tduplicate\n", "a\t\xffr\n", "a\tbad {other}\n",
		"a\t{n}{n}\n", "steal.gold\tmissing integer\n", "a\tmissing\tseparator\n"
	};
	for (size_t i = 0; i < sizeof(invalid)/sizeof(*invalid); i++) {
		FILE *f = fopen(path, "wb");
		assert(f && fputs(invalid[i], f) >= 0 && !fclose(f));
		assert(!i18n_server_reload(argv[1]));
		assert(!strcmp(digest, locale_digest(LANG_RU)));
	}

	i18n_client_init("lib/");
	locale_client_connect(argv[1], "server-a", 1234);
	assert(strcmp(digest, locale_digest(LANG_RU)));
	assert(!locale_install(snapshot, size - 1, digest));
	assert(!locale_install(snapshot, LOCALE_LIMIT + 1, digest));
	assert(locale_install(snapshot, size, digest));
	assert(!strcmp(locale_event(LANG_RU, "test.marker"), "Обновление"));
	assert(!locale_install(snapshot, size, "wrong revision"));
	assert(!strcmp(locale_digest(LANG_RU), digest));
	locale_client_connect(argv[1], "server-b", 1234);
	assert(!locale_event(LANG_RU, "test.marker"));
	locale_client_connect(argv[1], "server-a", 4321);
	assert(!locale_event(LANG_RU, "test.marker"));
	locale_client_connect(argv[1], "server-a", 1234);
	assert(!strcmp(locale_digest(LANG_RU), digest));
	assert(!strcmp(locale_event(LANG_RU, "test.marker"), "Обновление"));
	puts("i18n catalogs and update rollback OK");
	return 0;
}
