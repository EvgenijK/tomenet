/* The list of druid forms must use only supplied bestiary entries. */
#include <assert.h>
#include "server/cmd4.c"

static char en[MSG_LEN], ru[512];
void msg_print(int Ind, const char *legacy) {
	assert(Ind == 1 && strlen(legacy) < sizeof(en));
	ru[0] = 0;
	strcpy(en, legacy);
}
void msg_translated(int Ind, const char *translated, const char *legacy) {
	msg_print(Ind, legacy);
	assert(strlen(translated) < sizeof(ru));
	strcpy(ru, translated);
}

int main(void) {
	const char *english = "\377B Cave Bear (#160) and Panther (#198)";
	assert(i18n_server_reload("lib/"));
	druid_forms(1, (const int[]){RI_CAVE_BEAR, RI_PANTHER, 0}, english);
	assert(!strcmp(ru, " Пещерный медведь (#160), Пантера (#198)"));
	assert(!strcmp(en, english));
	druid_forms(1, (const int[]){RI_CAVE_BEAR, 99999, 0}, "Server-defined form");
	assert(!*ru && !strcmp(en, "Server-defined form"));
	puts("i18n druid forms and fallback OK");
	return 0;
}
