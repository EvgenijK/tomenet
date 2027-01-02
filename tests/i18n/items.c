#include "item-locale.h"
#include "i18n.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(const char *wire, int protected_at, const char *want) {
	char name[ITEM_DISPLAY_BYTES], original[ITEM_DISPLAY_BYTES];
	strcpy(original, wire);
	int cells = item_display_name(name, sizeof(name), original, protected_at, 78);
	if (strcmp(name, want)) fprintf(stderr, "%s -> %s, expected %s\n", wire, name, want);
	assert(!strcmp(name, want));
	assert(!strcmp(original, wire));
	assert(cells == utf8_cells(name));
}

/* Validate the visible names of all shipped kinds, including both sides
 * of conditional records. Skip tiles, blank placeholders and custom text. */
static void check_sources(const char *path, char domain) {
	char line[512], wire[512], translated[ITEM_DISPLAY_BYTES];
	FILE *file = fopen(path, "r");
	int count = 0;
	assert(file);
	while (fgets(line, sizeof(line), file)) {
		char *record = line;
		while (*record == '$') {
			record++;
			record += strcspn(record, "!$");
			if (*record) record++;
		}
		if (strncmp(record, "N:", 2)) continue;
		char *name = strchr(record + 2, ':');
		assert(name);
		*name++ = 0;
		name[strcspn(name, "\r\n")] = 0;
		int id;
		assert(sscanf(record + 2, "%d", &id) == 1);
		assert(strlen(name) < 200);
		if (domain == 'k') {
			if (!id || id == 653 || id == 1028 || id == 1040 ||
			    (id >= 816 && id <= 838) || (id >= 1042 && id <= 1075)) continue;
			if (!strncmp(name, "& ", 2)) name += 2;
			char *tilde = strchr(name, '~');
			if (tilde) memmove(tilde, tilde + 1, strlen(tilde));
			char *disabled = strstr(name, " (");
			if (disabled) *disabled = 0;
			if (id == 719) name += 2; /* mixture flavour */
			char *spell = strstr(name, " of #");
			if (spell) *spell = 0;
			if (id == 549 || id == 550 || id == 555 || id == 560 || id == 562 || id == 563)
				snprintf(wire, sizeof(wire), "%s Trap Kit", name);
			else if (id == 787 || id == 907 || id == 908 || id == 976 || id == 977 ||
			    (id >= 992 && id <= 995) || id == 1038 || id == 1039) {
				char *hint = strstr(name, " [");
				if (hint) *hint = 0;
				snprintf(wire, sizeof(wire), "Parchment - %s", name);
			} else if (locale_key_for("item.effect.", name)) {
				snprintf(wire, sizeof(wire), "Potion of %s", name);
			} else snprintf(wire, sizeof(wire), "%s", name);
		} else if (domain == 'a') {
			assert(locale_key_for("art.", name));
			snprintf(wire, sizeof(wire), "The Long Sword %s", name);
		} else if (locale_key_for("item.prefix.", name)) {
			snprintf(wire, sizeof(wire), "%s Long Sword", name);
		} else snprintf(wire, sizeof(wire), "Long Sword %s", name);
		item_display_ru(translated, sizeof(translated), wire, 0, 250);
		if (!strcmp(translated, wire)) fprintf(stderr, "%s #%d: %s\n", path, id, wire);
		assert(strcmp(translated, wire));
		count++;
	}
	assert(!ferror(file) && count > 100);
	fclose(file);
	printf("%s: %d item records OK\n", path, count);
}

static void check_caption(const char *original, int offset, int length, const char *want) {
	struct item_caption c = {0};
	char buf[256], wire[256], display[ITEM_DISPLAY_BYTES];
	const char *encoded = item_encode(buf, sizeof(buf), original, offset, length);
	assert(*encoded == '\036');
	strcpy(wire, encoded);
	assert(item_decode(&c, wire, 160));
	assert(!strcmp(wire, original));
	assert(c.note == offset && c.note_len == length);
	item_display_caption(display, sizeof(display), wire, &c, 0, 100);
	assert(!strcmp(display, want));
	item_display_caption(display, sizeof(display), wire, &c, -1, 100);
	assert(!strcmp(display, original));
	/* Reject malformed headers without changing previous slot metadata. */
	struct item_caption saved = c;
	strcpy(wire, "\0361|0|20|15|8|item.base.invalid||||||\036a Dagger");
	assert(!item_decode(&c, wire, 160) && !memcmp(&saved, &c, sizeof(c)));
	strcpy(wire, "\0361|0|8|0|0|spell.name.1||||||\036a Dagger");
	assert(!item_decode(&c, wire, 160) && !memcmp(&saved, &c, sizeof(c)));
	strcpy(wire, "a Dagger");
	assert(item_decode(&c, wire, 160) && !c.note && !*c.base);
}

int main(void) {
	char out[ITEM_DISPLAY_BYTES];
	i18n_set_language("en");
	i18n_client_init("lib/");
	check("2 Daggers {+1}", 0, "2 Daggers {+1}");
	i18n_set_language("ru");
	i18n_client_init("lib/");

	check_caption("The Long Sword 'Ringil'", 0, 0, "Длинный меч «Рингиль»");
	check_caption("The Long Sword 'Ringil'", 14, 9, "Длинный меч 'Ringil'");
	check_caption("a Dagger of Speed", 8, 9, "Кинжал of Speed");
	check_caption("a Wooden Torch of Speed {+,0} (with 1231 turns of light)", 14, 9,
	    "Деревянный факел of Speed {+,0} (1231 ход света)");
	check_caption("a Dagger (charging) {+,0} (with 5 charges)", 8, 11,
	    "Кинжал (charging) {+,0} (5 зарядов)");
	item_display_marked_ru(out, sizeof(out), "a Wooden Torch of Speed {+,0} (with 1231 turns of light)", 14, 9, 79);
	assert(!strcmp(out, "Деревянный факел of Speed {+,0} (1231 ход света)"));
	check_caption("a Dagger of Speed", -1, 0, "a Dagger of Speed");
	check_caption("2 Daggers {+,1} (+2,+3) {@w1}", 0, 0, "2 Кинжала {+,1} (+2,+3) {@w1}");
	check_caption("a Dagger Текст %s {n}", 8, strlen(" Текст %s {n}"), "Кинжал Текст %s {n}");
	check_caption("a Fiery Sharp Long Sword of Slay Orc", 0, 0, "Длинный меч убийцы орков (пламя, острота)");
	check_caption("a Silver Wand of Magic Missile (with 18 charges)", 0, 0,
	    "Жезл магической стрелы (серебро) (18 зарядов)");

	/* Verify every delivered source/translation pair and its reverse lookup. */
	FILE *file = fopen("lib/locale/en/items.tsv", "r");
	assert(file);
	while (fgets(out, sizeof(out), file)) {
		char *english = strchr(out, '\t');
		assert(english);
		*english++ = 0;
		english[strcspn(english,"\r\n")] = 0;
		assert(locale_source(out) && !strcmp(locale_source(out), english));
		assert(locale_key_for(out, english));
		const char *ru = locale_event(LANG_RU, out);
		assert(ru && locale_text_valid(ru));
		if (strchr(ru, '|')) {
			assert(!strncmp(out, "item.base.", 10) || !strncmp(out, "item.unit.", 10));
			assert(strchr(strchr(ru, '|') + 1, '|'));
		}
	}
	fclose(file);
	check_sources("lib/game/a_info.txt", 'a');
	check_sources("lib/game/e_info.txt", 'e');
	check_sources("lib/game/k_info.txt", 'k');
	check("(shield)", 0, "(щит)");
	check("The Phial of Galadriel {+,10}", 0, "Фиал Галадриэли {+,10}");
	check("The Long Sword 'Ringil' (4d5)", 0, "Длинный меч «Рингиль» (4d5)");
	check("a Dagger", 0, "Кинжал");
	check("an Administrative Decree {1}", 0, "Административный указ {1}");
	check("3 Iron Rods of Probing of the Istari {1}", 0,
		"3 Стержня зондирования истари (железо) {1}");
	check("2 Daggers {+,1} (1d4) (+2,+3) {@w1}", 0, "2 Кинжала {+,1} (1d4) (+2,+3) {@w1}");
	check("21 Daggers", 0, "21 Кинжал");
	check("13 Arrows", 0, "13 Стрел");
	check("2 Pairs of Soft Leather Boots", 0, "2 x Мягкие кожаные сапоги");
	check("2 Staves of Healing", 0, "2 Посоха лечения");
	check("an Ivory Staff", 0, "Посох (слоновая кость)");
	check("a Red Potion {?}", 0, "Зелье (красный) {?}");
	check("a Light Brown Potion of Healing", 0, "Зелье лечения (светло-коричневый)");
	check("5 Scrolls of Identify", 0, "5 Свитков опознания");
	check("a Scroll titled \"un id\"", 0, "Свиток \"un id\"");
	check("a Scroll \"un id\" of Identify", 0, "Свиток \"un id\" опознания");
	check("\377r5 Arrows\377- {X}", 0, "\377r5 Стрел\377- {X}");

	check("no more Daggers", 0, "0 Кинжалов");
	check("no more Potions of Healing", 0, "0 Зелий лечения");
	check("a Dagger [2,+4] {a}", 0, "Кинжал [2,+4] {a}");
	check("a Parchment - Adventurer's Guide to Middle Earth ['r' to read]", 0,
		"Пергамент — Путеводитель по Средиземью [читать — r]");
	/* Rare kinds, shared and paired ego words and irregular plurals. */
	check("a Fiery Sharp Long Sword of Slay Orc", 0, "Длинный меч убийцы орков (пламя, острота)");
	check("an Elven Cloak of Protection", 0, "Эльфийский плащ защиты");
	check("an Automatic Catapult Trap Kit for Dragons", 0,
		"Ловушка-катапульта против драконов (автомат)");
	check("a Long Sword (*Defender*) {1}", 0, "Длинный меч (*защитник*) {1}");
	check("The H.Adamant. Plate Armour of Antiriad {+,50} (5 hours of energy)", 0,
		"Тяжёлые адамантитовые латы Антириада {+,50} (5 часов энергии)");
	check("The Ring of Power 'The One Ring'", 0, "Кольцо Власти «Единое кольцо»");
	check("The Ring of Power of Uvatha the Horseman", 0, "Кольцо Власти Уваты Всадника");
	check("The Ring of Power of The Witch-King of Angmar", 0, "Кольцо Власти Короля-чародея Ангмара");
	check("a Cheque worth 123 Au {+,1}", 0, "Чек на 123 зол. {+,1}");
	check("a Cheque worth 99999999999 Au", 0, "a Cheque worth 99999999999 Au");
	check("a Cheque worth 12 abc", 0, "a Cheque worth 12 abc");
	check("a Pungent Glittering Mixture", 0, "Смесь (резкий запах, блеск)");
	check("6 Arrow Trap Kits", 0, "6 Стрелковых ловушек");
	check("4 Lembais", 0, "4 Лембаса");
	check("11 Codices", 0, "11 Кодексов");
	check("21 Adamantite Aegides", 0, "21 x Адамантитовая эгида");
	check("a Gift, Wrapped in Green Paper", 0, "Подарок в зелёной бумаге");
	check("a Potion of Cure Insanity", 0, "Зелье исцеления безумия");
	check("a Spell Scroll of Globe of Light I", 0, "Свиток заклинания «Сфера света I»");
	check("a Wand of Magic Missile of Healing", 0, "a Wand of Magic Missile of Healing");
	check("a Scroll of Small Red Firework", 0, "Свиток малого красного фейерверка");

	/* Details can repeat. The final inscription always remains verbatim. */
	check("a Wand of Magic Missile {+,0} (1 charge)", 0, "Жезл магической стрелы {+,0} (1 заряд)");
	check("2 Wands {1} (22 charges total) {@a1}", 0, "2 Жезла {1} (22 заряда всего) {@a1}");
	check("a Brass Lantern {1} (with 7500 turns of light) {on sale}", 0,
		"Латунный фонарь {1} (7500 ходов света) {on sale}");
	check("a Wooden Torch {1} (with 21 turns of light)", 0, "Деревянный факел {1} (21 ход света)");
	check("a Rod of Probing {+,5} (charging)", 0, "Стержень зондирования {+,5} (перезарядка)");
	check("a Ring of Speed {+,10} (+3 to speed) (-1 attack)", 0,
		"Кольцо скорости {+,10} (+3 к скорости) (-1 атака)");
	check("a Wand {1} (13 charges) {Test (charging)}", 0, "Жезл {1} (13 зарядов) {Test (charging)}");
	check("a Wand (123456789012345 charges)", 0, "Жезл (123456789012345 charges)");
	check("a Wand (2 charges)", 6, "Жезл (2 charges)");
	check("a Fiery Dagger of Speed", 14, "Кинжал (пламя) of Speed");
	check("a Confusing Dagger of Mana", 0, "a Confusing Dagger of Mana");
	check("a Dagger {3} (unknown)", 0, "Кинжал {3} (unknown)");

	/* Do not resolve a player inscription as an artifact or infer an effect. */
	check("a Red Potion of Healing 'Ringil' {+,9} {@q1}", 23,
		"Зелье лечения (красный) 'Ringil' {+,9} {@q1}");
	check("a Red Potion of Healing#custom", 23, "Зелье лечения (красный)#custom");
	check("\377gThe Long Sword 'Ringil' {+,10} (4d5) {@w1}\377-", 0,
		"\377gДлинный меч «Рингиль» {+,10} (4d5) {@w1}\377-");
	check("a Dagger 'Ringil'", 9, "Кинжал 'Ringil'");
	check("a Dagger 'Ringil'", 0, "a Dagger 'Ringil'");
	check("a Dagger", -1, "a Dagger");
	check("a Mystery Potion", 0, "a Mystery Potion");
	check("a Potion {of Healing}", 0, "Зелье {of Healing}");
	check("The Long Sword 'Made up'", 0, "Длинный меч 'Made up'");
	check("9999999999 Daggers", 0, "9999999999 Daggers");

	/* Short buffers, including in-place clipping, must keep whole code points. */
	assert(item_display_name(out, sizeof(out), "a Dagger", 0, 3) == 3 && !strcmp(out, "Кин"));
	assert(item_display_name(out, 6, "a Dagger", 0, 3) == 2 && !strcmp(out, "Ки"));
	assert(item_display_name(out, 0, "a Dagger", 0, 3) == 0);
	assert(item_display_name(out, 10, "a Dagger", 0, 8) == 8 && !strcmp(out, "a Dagger"));
	strcpy(out, "\377rЩит\377- ABC");
	assert(item_clip(out, 3) == 3 && !strcmp(out, "\377rЩит"));
	strcpy(out, "Щит\377");
	assert(item_clip(out, 10) == 3 && !strcmp(out, "Щит"));
	/* Per-recipient server rendering must not change the default language. */
	i18n_set_language("en");
	item_display_ru(out, sizeof(out), "a Ring of Speed", 0, 78);
	assert(!strcmp(out, "Кольцо скорости") && !i18n_is_ru());
	check("a Ring of Speed", 0, "a Ring of Speed");
	puts("i18n visible item names, inscriptions, count forms and clipping OK");
}
