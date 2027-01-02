/* Exercise both spell paths' shared caption and the real inventory labels. */
#include "server/spells2.c"
#include <assert.h>

static object_type dagger;
static char english[ITEM_DISPLAY_BYTES], russian[ITEM_DISPLAY_BYTES];
static const char *inscription = "Dagger of Speed {name}%";

void plog(cptr s) { fprintf(stderr, "%s\n", s); }
void quit(cptr s) { plog(s); abort(); }
void msg_item(int ind, const char *key, const object_type *obj, const char *name, int n, const char *legacy) {
	assert(obj == &dagger && !strcmp(key, "msg.fx.spell.ground"));
	assert(!strcmp(legacy, "On the ground: Dagger of Speed {name}%."));
}

void display_item_ru(char *out, const object_type *obj, const char *visible) {
	assert(obj == &dagger && !strcmp(visible, inscription));
	strcpy(out, "Кинжал of Speed {name}%");
}

void msg_composed(int ind, const char *key, struct locale_args args, const char *legacy) {
	assert(locale_expand(russian, sizeof(russian), locale_server_text(LANG_RU, key, NULL), args));
	strcpy(english, legacy);
}

static player_type actor;
byte adj_str_hold[] = { 5 };
static player_type *players[] = { NULL, &actor };
player_type **Players = players;
int main(void) {
	assert(i18n_server_reload("lib/"));
	identified_item(1, -1, &dagger, inscription);
	identified_item(1, 0, &dagger, inscription);
	assert(!strcmp(english, "In your pack: Dagger of Speed {name}% (a)."));
	assert(!strcmp(russian, "В рюкзаке: Кинжал of Speed {name}% (a)."));
#ifdef ENABLE_SUBINVEN
	identified_item(1, 2 * SUBINVEN_INVEN_MUL + 2, &dagger, inscription);
	assert(!strcmp(english, "In your pack: Dagger of Speed {name}% (b)(c)."));
	assert(!strcmp(russian, "В рюкзаке: Кинжал of Speed {name}% (b)(c)."));
#endif
	static object_type items[INVEN_TOTAL];
	actor.inventory = items;
	actor.inventory[INVEN_WIELD].weight = 60;
	identified_item(1, INVEN_WIELD, &dagger, inscription);
	assert(!strcmp(english, "Just lifting: Dagger of Speed {name}% (a)."));
	assert(!strcmp(russian, "С трудом поднимаете: Кинжал of Speed {name}% (a)."));
	puts("i18n identified item captions and literal notes OK");
	return 0;
}
