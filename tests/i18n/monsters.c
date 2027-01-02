#include <assert.h>
#include <limits.h>
#ifdef CLIENT_SIDE
#include "client/angband.h"

char monster_list_name[MAX_R_IDX][MAX_CHARS];
int monster_list_code[MAX_R_IDX];

static void check_bestiary_ui(void) {
	static const struct { const char *key; int cells; } fields[] = {
		{"ui.bestiary.title", 45}, {"ui.bestiary.search", 50},
		{"ui.bestiary.filter", 77}, {"ui.bestiary.exit", 77},
		{"ui.bestiary.clear", 77}, {"ui.bestiary.lore", 75},
		{"ui.bestiary.stats", 75}, {"ui.bestiary.flags", 6},
		{"ui.bestiary.menu", 35}, {"ui.bestiary.melee", 78},
		{"ui.bestiary.none", 78}
	};
	for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
		const char *s = tr(fields[i].key, NULL);
		assert(s && utf8_cells(s) <= fields[i].cells);
	}
}

/* Exercise the client's real width limit and the server's reverse lookup,
 * including races only used on arcade, Maia or test servers. */
static void check_races(void) {
	FILE *races = fopen("lib/game/r_info.txt", "r");
	char line[1024], key[LOCALE_KEY];
	int count = 0, lore_count = 0, has_lore = 0;
	assert(races);
	while (fgets(line, sizeof(line), races)) {
		char *p = line, *name;
		const char *reverse, *ru;
		while (*p == '$' || *p == '%') {
			p = strpbrk(p + 1, "$!");
			assert(p);
			p++;
		}
		/* Multiple D: lines form one bestiary entry. As in monster_lore_aux,
		 * use only the Russian catalog for display and wrap at 78 cells. */
		if (!strncmp(p, "D:", 2) && !has_lore) {
			char row[MSG_LEN];
			int rows = 0;
			assert(count);
			snprintf(key, sizeof(key), "monster.lore.%d", monster_list_code[1]);
			ru = locale_monster(LANG_RU, key);
			assert(locale_source(key) && ru && *ru && strcmp(locale_source(key), ru));
			while (*ru) {
				const char *next = locale_line(row, sizeof(row), 78, ru);
				assert(next > ru && locale_text_valid(row) && utf8_cells(row) <= 78);
				ru = next;
				rows++;
			}
			assert(rows <= 15);
			has_lore = 1;
			lore_count++;
		}
		if (strncmp(p, "N:", 2)) continue;
		has_lore = 0;
		name = strchr(p + 2, ':');
		assert(name);
		*name++ = 0;
		name[strcspn(name, "\r\n")] = 0;
		snprintf(key, sizeof(key), "monster.name.%s", p + 2);
		assert(locale_source(key) && !strcmp(locale_source(key), name));
		ru = locale_monster(LANG_RU, key);
		assert(ru && *ru && strcmp(name, ru));
		/* Several IDs can have identical English names. */
		reverse = locale_key_for("monster.name.", name);
		assert(reverse && !strcmp(locale_monster(LANG_RU, reverse), ru));
		assert(strlen(name) < sizeof(monster_list_name[1]));
		strcpy(monster_list_name[1], name);
		monster_list_code[1] = atoi(p + 2);
		assert(!strcmp(monster_display_name(1), locale_noun_form(ru, 0)));
		count++;
	}
	assert(!ferror(races) && count > 0);
	fclose(races);
	assert(lore_count > 0);
	printf("i18n %d race names and %d descriptions OK\n", count, lore_count);
}

int main(void) {
	monster_list_code[1] = 30;
	strcpy(monster_list_name[1], "Kobold");
	i18n_set_language("en");
	i18n_client_init("lib/");
	check_bestiary_ui();
	assert(!strcmp(monster_display_name(1), "Kobold"));
	i18n_set_language("ru");
	i18n_client_init("lib/");
	check_bestiary_ui();
	assert(!strcmp(monster_display_name(1), "Кобольд"));
	assert(!strcmp(monster_list_name[1], "Kobold"));
	assert(!strcmp(locale_monster(LANG_RU, "monster.lore.30"),
	    "Приземистое уродливое человекоподобное существо с собачьей головой."));
	/* Another r_info version can reuse the same index. */
	strcpy(monster_list_name[1], "Snail");
	assert(!strcmp(monster_display_name(1), "Snail"));
	check_races();
	puts("i18n client bestiary OK");
}
#else
#define SERVER
#include "server/angband.h"
#include "server/monster-locale.h"

static player_type viewer;
static player_type *players[] = { NULL, &viewer };
player_type **Players = players;
static int language = LANG_RU;
static char output[MSG_LEN];
int player_language(int Ind) { assert(Ind == 1); return language; }
void msg_print(int Ind, const char *s) {
	assert(Ind == 1 && strlen(s) < sizeof(output));
	strcpy(output, s);
}
void msg_direct(int Ind, const char *ru, const char *en) { abort(); }
void msg_translated(int Ind, const char *ru, const char *en) {
	assert(locale_text_valid(ru));
	msg_print(Ind, language == LANG_RU ? ru : en);
}

cptr quark_str(s32b note) { assert(note == 1); return "# of Speed"; }

static void check_monster_actions(const monster_type *m) {
	static const struct { const char *group; int variants; } speech[] = {
		{"insult", 8}, {"moan", 4}, {"pumpkin", 4}, {"xmas", 5}, {"whisper", 7}, {"show", 2}
	};
	for (size_t i = 0; i < sizeof(speech)/sizeof(*speech); i++) {
		for (int j = 1; j <= speech[i].variants; j++) {
			char key[LOCALE_KEY], expected[MSG_LEN];
			snprintf(key, sizeof(key), "monster.act.%s.%d", speech[i].group, j);
			const char *pattern = locale_source(key);
			assert(pattern && !strncmp(pattern, "{name} ", 7));
			assert(locale_expand(expected, sizeof(expected), locale_monster(LANG_RU, key),
			    (struct locale_args){.name = "Кобольд"}));
			monster_action(1, m, "the Kobold", pattern + 7, FALSE);
			assert(!strcmp(output, expected));
		}
	}
	monster_action(1, m, "the Kobold", "wakes up.", FALSE);
	assert(!strcmp(output, "Кобольд просыпается."));
	monster_action(1, m, "it", "says: Happy Halloween!", TRUE);
	assert(!strcmp(output, "Нечто поздравляет вас с Хэллоуином!"));
	monster_action(1, m, "the Wolf", "\377oThe Great Pumpkin wails and suddenly vanishes into thin air!", FALSE);
	assert(!strcmp(output, "Волк с воплем исчезает в воздухе!"));
	language = LANG_EN;
	monster_action(1, m, "the Kobold", "says: Happy Halloween!", TRUE);
	assert(!strcmp(output, "\377oThe Kobold says: Happy Halloween!"));
	language = LANG_RU;
	monster_action(1, m, "the Kobold", "custom %s {n}", FALSE);
	assert(!strcmp(output, "The Kobold custom %s {n}"));
	monster_message(1, m, "something", "monster.attack.curse", 15, "fallback");
	assert(!strcmp(output, "Нечто указывает на вас и проклинает, нанося 15 урона."));
	monster_message(1, m, "the Kobold", "monster.pet.xp", 8, "fallback");
	assert(!strcmp(output, "Кобольд погибает от лап вашего питомца. (8 ОП)"));
	object_type item = {0};
	monster_item_message(1, m, "the Kobold", &item, "a Dagger", "msg.mob.item.take", "fallback");
	assert(!strcmp(output, "Кобольд поднимает «Кинжал»."));
	item.number = 2;
	monster_item_loss(1, &item, "Daggers", 'c', 'a', FALSE);
	assert(!strcmp(output, "У вас украли один предмет из стопки «2 Кинжала» (c)(a)!"));
	language = LANG_EN;
	monster_item_loss(1, &item, "Daggers", 'c', 'a', FALSE);
	assert(!strcmp(output, "\376\377oOne of your Daggers (c)(a) was stolen!"));
	language = LANG_RU;
	item.number = 1;
	monster_item_loss(1, &item, "Lembas", 'b', 0, TRUE);
	assert(!strcmp(output, "У вас съели «Лембас» (b)!"));
	item.note = 1;
	monster_item_message(1, m, "it", &item, "a Dagger of Speed", "msg.mob.item.take", "fallback");
	assert(!strcmp(output, "Нечто поднимает «Кинжал of Speed»."));
}

static void check_interception(const monster_type *m) {
	static player_type actor;
	assert(!strcmp(monster_observer_name(&actor, &viewer, 1, "the Kobold", "the Wolf"), "it"));
	viewer.mon_vis[1] = TRUE;
	assert(!strcmp(monster_observer_name(&actor, &viewer, 1, "the Kobold", "the Wolf"), "the Kobold"));
	viewer.image = 1;
	assert(!strcmp(monster_observer_name(&actor, &viewer, 1, "the Kobold", "the Wolf"), "it"));
	actor.image = 1;
	assert(!strcmp(monster_observer_name(&actor, &viewer, 1, "the Kobold", "the Wolf"), "the Wolf"));
	assert(!strcmp(monster_observer_name(&actor, &viewer, 1, "the Kobold", "the Kobold"), "it"));
	viewer.mon_vis[1] = FALSE;
	viewer.image = 0;
	const char *actions[] = {"cast", "fire", "run", "teleport", "magic"};
	for (size_t i = 0; i < sizeof(actions)/sizeof(*actions); i++) {
		char key[LOCALE_KEY];
		snprintf(key, sizeof(key), "monster.intercept.%s", actions[i]);
		monster_message(1, m, "the Kobold", key, 0, "fallback");
		assert(strstr(output, "Кобольд"));
		snprintf(key, sizeof(key), "msg.mob.near.%s", actions[i]);
		msg_composed(1, key, (struct locale_args){.name = "Кобольд", .extra = "Ada"}, "fallback");
		assert(strstr(output, "Кобольд") && strstr(output, "Ada"));
	}
	msg_composed(1, "msg.mob.near.unseen", (struct locale_args){.extra = "Ada"}, "fallback");
	assert(!strcmp(output, "Ada перехватывает противника!"));
}

static void check_egos(const monster_type *m) {
	FILE *egos = fopen("lib/game/re_info.txt", "r");
	char line[1024], key[LOCALE_KEY], seen[MSG_LEN], expected[MSG_LEN], ego[MAX_CHARS];
	int id = 0, count = 0;
	assert(egos);
	while (fgets(line, sizeof(line), egos)) {
		if (!strncmp(line, "N:", 2)) {
			char *name = strchr(line + 2, ':');
			assert(name);
			name++;
			name[strcspn(name, "\r\n")] = 0;
			assert(strlen(name) < sizeof(ego));
			strcpy(ego, name);
			id = atoi(line + 2);
		} else if (!strncmp(line, "W:", 2)) {
			const char *place = strrchr(line, ':');
			assert(id && place && (place[1] == 'A' || place[1] == 'B'));
			int before = place[1] == 'B';
			snprintf(key, sizeof(key), "monster.ego.%s.%d", before ? "before" : "after", id);
			assert(locale_source(key) && !strcmp(locale_source(key), ego));
			const char *ru = locale_monster(LANG_RU, key);
			assert(ru && *ru && strcmp(ego, ru));
			snprintf(seen, sizeof(seen), before ? "the %s Kobold" : "the Kobold %s", ego);
			snprintf(expected, sizeof(expected), "Кобольд (%s)", ru);
			const char *forms = monster_display_forms(m, seen);
			assert(forms && !strcmp(forms, expected));
			id = 0;
			count++;
		}
	}
	assert(!ferror(egos) && !id && count > 0);
	fclose(egos);
	printf("i18n %d ego modifiers OK\n", count);
}

int main(void) {
	monster_type m = {0};
	char look[MSG_LEN] = "A Kobold (Lv 1, unhurt)";
	const char *english = "You hit the Kobold for \377g12 \377wdamage.";
	assert(i18n_server_reload("lib/"));
	check_egos(&m);
	check_monster_actions(&m);
	check_interception(&m);
	assert(!monster_display_forms(&m, "the Kobold Spectral"));
	assert(!monster_display_forms(&m, "the Spectral Mystery"));
	assert(!monster_display_forms(&m, "the Spectral it"));
	assert(!strcmp(monster_display_forms(&m, "the Skeleton troll"), "Скелет тролля"));
	monster_message(1, &m, "the Kobold Veteran Archer", "monster.hit", 3, english);
	assert(!strcmp(output, "Кобольд (опытный лучник) получает 3 урона от вашего удара."));
	m.r_idx = 30;
	monster_message(1, &m, "the Kobold", "monster.hit", 12, english);
	assert(!strcmp(output, "Вы бьёте кобольда и наносите 12 урона."));
	language = LANG_EN;
	monster_message(1, &m, "the Kobold", "monster.hit", 12, english);
	assert(!strcmp(output, english));
	localize_monster_look(1, &m, look, "A Kobold", 1, "unhurt", 0, 0);
	assert(!strcmp(look, "A Kobold (Lv 1, unhurt)"));
	language = LANG_RU;
	localize_monster_look(1, &m, look, "A Kobold", 1, "unhurt", 0, 0);
	assert(!strcmp(look, "Кобольд (ур. 1, без ран)"));
	localize_monster_look(1, &m, look, "A Kobold", 1, "asleep", 1, 1);
	assert(!strcmp(look, "\377DКобольд (ур. 1, спит, клон)"));
	/* The hidden pronoun is distinct from a monster actually named It. */
	m.r_idx = 393;
	monster_blow_message(1, &m, "it", RBM_BITE, 7, "hidden");
	assert(!strcmp(output, "Нечто кусает вас и наносит 7 урона."));
	monster_message(1, &m, "It", "monster.dodge", 0, "It misses.");
	assert(!strcmp(output, "Оно промахивается."));
	monster_message(1, &m, "it", "monster.cast.mumble", 0, "It mumbles.");
	assert(!strcmp(output, "Нечто бормочет."));
	const char *summon = locale_key_for("monster.cast.", "{name} magically summons spiders!");
	assert(summon);
	monster_message(1, &m, "the Kobold", summon, 0, "The Kobold magically summons spiders!");
	assert(!strcmp(output, "Кобольд призывает пауков!"));
	language = LANG_EN;
	monster_message(1, &m, "it", "monster.cast.shriek", 0, "\377RIt makes a high-pitched shriek.");
	assert(!strcmp(output, "\377RIt makes a high-pitched shriek."));
	language = LANG_RU;
	/* Use the apparent race chosen by the game instead of the true ID. */
	viewer.image = 1;
	monster_message(1, &m, "the Wolf", "monster.hit", INT_MAX, "apparent");
	assert(!strcmp(output, "Волк получает 2147483647 урона от вашего удара."));
	viewer.image = 0;
	m.questor = 1;
	monster_message(1, &m, "the Kobold", "monster.miss", 0, "custom name");
	assert(!strcmp(output, "custom name"));
	m.questor = 0;
	m.owner = 3;
	assert(!monster_display_forms(&m, "the Kobold"));
	m.owner = 0;
	assert(!monster_display_forms(&m, "an unknown monster"));
	monster_message(1, &m, "the Kobold", "monster.unknown", 0, "fallback");
	assert(!strcmp(output, "fallback"));
	for (int i = RBM_HIT; i <= RBM_SPORE; i++) {
		monster_blow_message(1, &m, "the Wolf", i, 123, "fallback");
		assert(strstr(output, "Волк") && strstr(output, "123"));
	}
	/* A harmless attack is not a report of zero damage. Keep the visible
	 * name even if the underlying monster is different. */
	for (int method = RBM_HIT; method <= RBM_BEG; method++) {
		char key[LOCALE_KEY];
		snprintf(key, sizeof(key), "monster.melee.touch.%d", method);
		monster_message(1, &m, "the Wolf", key, 0, "fallback");
		assert(strstr(output, "Волк") && !strstr(output, "0"));
	}
	monster_message(1, &m, "it", "monster.melee.dodge", 0, "You dodge its attack!");
	assert(!strcmp(output, "Нечто атакует, но вы уклоняетесь!"));
	monster_message(1, &m, "Kobold", "monster.melee.stab.sleep", 17, "legacy");
	assert(!strcmp(output, "Кобольд получает 17 урона во сне от внезапного удара."));
	monster_message(1, &m, "the Wolf", "monster.melee.burn", 6, "legacy");
	assert(!strcmp(output, "Волк получает 6 урона от огня!"));
	language = LANG_EN;
	monster_message(1, &m, "it", "monster.melee.dodge", 0, "You dodge its attack!");
	assert(!strcmp(output, "You dodge its attack!"));
	puts("i18n monster look, privacy and combat OK");
}
#endif
