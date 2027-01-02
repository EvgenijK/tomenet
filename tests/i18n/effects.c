/* Exercise real skill thresholds and both localized text and legacy colour. */
#include "server/files.c"
#include <assert.h>

static player_type actor;
static player_type *players[] = { NULL, &actor };
player_type **Players = players;
static int notices;
static int language;
int player_language(int ind) { assert(ind == 1); return language; }
void update_sanity_bars(player_type *p) { (void)p; abort(); }
void toggle_aura(int ind, int aura) { (void)ind; (void)aura; abort(); }

void msg_colored(int ind, const char *key, const char *english) {
	assert(ind == 1 && notices++ == 0);
	assert(!strcmp(english, "\374\377GYour sneakiness allows you to move faster!"));
	assert(!strcmp(locale_server_text(LANG_EN, key, ""), english + 3));
	assert(!strcmp(locale_server_text(LANG_RU, key, ""), "Скрытность позволяет вам двигаться быстрее!"));
}

static void inspect_file(void) {
	FILE *file = tmpfile();
	char line[ONAME_LEN], original[ONAME_LEN] = "\377G    ";
	assert(file);
	strcpy(actor.infofile, "player.tmp");
	language = LANG_EN;
	assert(!localized_item_file(1, actor.infofile, "Item Details"));
	language = LANG_RU;
	assert(!localized_item_file(1, "other.tmp", "Item Details"));
	assert(!localized_item_file(1, actor.infofile, "Server Settings"));
	assert(!localized_item_file(1, actor.infofile, NULL));
	assert(localized_item_file(1, actor.infofile, "Item Details"));
	assert(localized_item_file(1, actor.infofile, "Basic Item Information"));
	/* A single 79-cell line, much longer than 79 bytes, with room
	 * for the prefix added by Send_special_line(). */
	for (int i = 0; i < 69; i++) strcat(original, "Я");
	strcat(original, " ABCDE");
	assert(utf8_cells(original) == 79 && strlen(original) <= ONAME_LEN - 4);
	fprintf(file, "%s\n", original);
	fputs("\377gabc\320!\n", file);
	fputs("Plain ASCII\n", file);
	rewind(file);
	assert(!read_display_line(file, line, sizeof(line), localized_item_file(1, actor.infofile, "Basic Item Information")));
	assert(!strcmp(line, original));
	assert(!read_display_line(file, line, sizeof(line), TRUE));
	assert(!strcmp(line, "\377gabc!"));
	assert(!read_display_line(file, line, sizeof(line), FALSE));
	assert(!strcmp(line, "Plain ASCII"));
	rewind(file);
	assert(read_display_line(file, line, 80, TRUE) && !line[0]);
	fclose(file);
}

int main(void) {
	inspect_file();
	assert(i18n_server_reload("lib/"));
	actor.lev = 35;
	actor.s_info[SKILL_SNEAKINESS].value = 7142;
	msg_gained_abilities(1, 0, SKILL_SNEAKINESS, 0);
	assert(!notices);
	actor.s_info[SKILL_SNEAKINESS].value++;
	msg_gained_abilities(1, 71, SKILL_SNEAKINESS, 7142);
	assert(notices == 1);
	msg_gained_abilities(1, 71, SKILL_SNEAKINESS, 7143);
	assert(notices == 1);
	puts("i18n skill threshold, style and languages OK");
	return 0;
}
