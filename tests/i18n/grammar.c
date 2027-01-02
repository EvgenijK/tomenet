#include "i18n.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
int main(void) {
	const char *forms = "меч|меча|мечей";
	int many[] = {0, 5, 10, 11, 12, 14, 19, 20, -25, 111, 114, INT_MIN, INT_MAX};
	for (size_t i = 0; i < sizeof(many)/sizeof(*many); i++)
		assert(!strcmp(locale_count_form(LANG_RU, many[i], forms), "мечей"));
	for (int i = -4; i <= 4; i++) if (i)
		assert(!strcmp(locale_count_form(LANG_RU, i, forms), i*i == 1 ? "меч" : "меча"));
	const char *one = locale_count_form(LANG_RU, 21, forms);
	const char *few = locale_count_form(LANG_RU, 122, forms);
	assert(!strcmp(one, "меч") && !strcmp(few, "меча"));
	assert(!strcmp(locale_count_form(LANG_EN, 21, "sword|swords"), "swords"));
	assert(!strcmp(locale_count_form(LANG_EN, -1, "sword|swords"), "sword"));
	assert(!strcmp(locale_count_form(LANG_RU, 5, "золота"), "золота"));
	const char *noun = "волк|волка|волку|волка|волком|волке";
	assert(!strcmp(locale_noun_form(noun, 3), "волка"));
	assert(!strcmp(locale_noun_form(noun, 5), "волке"));
	assert(!strcmp(locale_noun_form(noun, 6), "волк"));
	assert(!strcmp(locale_noun_form("тень||", 1), "тень"));
	assert(!strcmp(locale_noun_form("тень|тени", 5), "тень"));
	puts("i18n plural and case forms OK");
}
