/* Exercise the same batching and legacy fallback as a temple visit. */
#include <assert.h>
#include "server/store.c"

static char ru[1024], en[MSG_LEN];
static int calls;
void msg_composed(int Ind, const char *key, struct locale_args fields, const char *legacy) {
	const char *pattern = locale_server_text(LANG_RU, key, NULL);
	assert(Ind == 1 && strlen(legacy) < sizeof(en));
	assert(locale_expand(ru, sizeof(ru), pattern, fields));
	strcpy(en, legacy);
	calls++;
}

int main(void) {
	const struct temple_action actions[] = {
		{"msg.world.temple.prayer", "speaks a prayer of curing"},
		{"msg.world.temple.antidote", "administers an antidote, slowing down the poison"},
		{"msg.world.temple.ointment", "applies a healing ointment"},
		{"msg.world.temple.bandage", "applies a bandage to your wound"},
		{"msg.world.temple.bread", "hands you a slice of bread"}
	};
	assert(i18n_server_reload("lib/"));
	temple_notice(1, actions, 0, FALSE);
	assert(!calls);
	temple_notice(1, actions, 3, FALSE);
	assert(!strcmp(ru, "Жрец храма читает исцеляющую молитву, даёт вам противоядие, замедляющее действие яда и наносит целебную мазь."));
	assert(!strcmp(en, "A temple priest speaks a prayer of curing, administers an antidote, slowing down the poison and applies a healing ointment."));
	temple_notice(1, actions + 3, 2, TRUE);
	assert(!strcmp(ru, "Другой жрец храма перевязывает вашу рану и даёт вам ломтик хлеба."));
	assert(!strcmp(en, "Another temple priest applies a bandage to your wound and hands you a slice of bread."));
	temple_notice(1, actions + 4, 1, FALSE);
	assert(!strcmp(ru, "Жрец храма даёт вам ломтик хлеба."));
	assert(!strcmp(en, "A temple priest hands you a slice of bread."));
	assert(calls == 3);
	puts("i18n temple action lists and English fallback OK");
	return 0;
}
