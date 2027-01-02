/* Check visible trap labels, fallback for custom maps, and opaque user text. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "server/trap-locale.h"

static void check(const char *key, struct locale_args fields, const char *want) {
	char text[512];
	const char *pattern = locale_server_text(LANG_RU, key, NULL);
	assert(pattern && locale_expand(text, sizeof(text), pattern, fields));
	assert(!strcmp(text, want));
}

int main(void) {
	assert(i18n_server_reload("lib/"));
	FILE *source = fopen("lib/game/tr_info.txt", "r");
	char line[512];
	int count = 0;
	assert(source);
	while (fgets(line, sizeof(line), source)) {
		if (strncmp(line, "N:", 2)) continue;
		char *name = strchr(line + 2, ':');
		assert(name);
		name++;
		name[strcspn(name, "\r\n")] = 0;
		const char *ru = trap_display_ru(name);
		assert(strcmp(name, ru) && locale_text_valid(ru));
		assert(utf8_cells(ru) <= 55);
		count++;
	}
	fclose(source);
	assert(count > 0);
	assert(!strcmp(trap_display_ru("unknown trap"), "Неизвестная ловушка"));
	assert(!strcmp(trap_display_ru("Custom trap {n}"), "Custom trap {n}"));
	check("msg.world.cmd2.disarmed.xp",
	    (struct locale_args){.name = trap_display_ru("Pit"), .number = 123},
	    "Обезврежено: Яма. Опыт: +123.");
	check("msg.world.cmd2.failed.disarm",
	    (struct locale_args){.name = trap_display_ru("unknown trap")},
	    "Не удалось обезвредить: Неизвестная ловушка.");
	check("msg.world.cmd3.inscription.removed",
	    (struct locale_args){.name = "# of Speed {n} %s"},
	    "Надпись «# of Speed {n} %s» удалена.");
	check("msg.world.cmd6.hit.fire.damage", (struct locale_args){.number = 25},
	    "Огонь наносит вам 25 урона!");
	check("msg.world.cmd2.hint.press.pick.up.automatically",
	    (struct locale_args){.name = "{"},
	    "Совет: клавишей '{' пометьте боеприпасы '!=' для автоподбора!");
	check("msg.world.bldg.deposit.gold.pieces", (struct locale_args){.number = 42},
	    "Вы вносите 42 золотых.");
	check("msg.world.store.accountant.hands.bag.gold.pieces.from",
	    (struct locale_args){.name = "Fire {name}", .number = 31},
	    "Бухгалтер вручает вам мешок золота (31). Отправитель: Fire {name}.");
	check("msg.world.cmd4.speed", (struct locale_args){.number = 1, .amount = 7},
	    "Число перемещений за ход: 1,7.");
	check("msg.world.dungeon.recharge", (struct locale_args){.name = "Кинжал of Speed", .extra = "(b)(c)"},
	    "Перезарядка завершена: Кинжал of Speed (b)(c).");
	check("msg.world.dungeon.type.evinfo.learn.more.evsign.challenge",
	    (struct locale_args){.number = 3, .amount = 3},
	    "Подробности: '/evinfo 3'. Принять вызов: '/evsign 3'.");
	check("msg.world.housing.left", (struct locale_args){.number = 4, .amount = 1},
	    "Предел домов на учётную запись: 4. Доступно ещё: 1.");
	printf("i18n %d trap labels, disarming, inscriptions, activations, banking and mail OK\n", count);
	return 0;
}
