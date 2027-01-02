#include "i18n.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
	char buffer[256], line[161];
	assert(locale_chat("hello") == 0);
	assert(locale_private_chat("\375\377g[One:Two] проверка"));
	assert(locale_private_chat("\375\377s[One:Two] test"));
	assert(!locale_private_chat("\375\377B[One] public"));
	assert(locale_chat("\377Я") == -1);
	assert(locale_chat("Ё\372") == -1);
	assert(locale_chat("\377-Я\377.") == 1);
	assert(locale_chat("!:\377rПривет, Ёж!") == 1);
	assert(locale_chat("Ж\xd0") == -1);
	assert(locale_chat("\xc0\xaf") == -1);
	assert(locale_chat("я\t/x") == -1);
	assert(locale_chat("🍎") == -1);
	locale_chat_ascii(buffer, "\375\376\377w[Player] Ёжик, чаща!");
	assert(!strcmp(buffer, "\375\376\377w[Player] Yozhik, chasha!"));
	const char *p = locale_line(line, 9, 10, "Язык игры");
	assert(!strcmp(line, "Язык") && !strcmp(p, "игры"));
	p = locale_line(line, 10, 4, "\377rабвгд");
	assert(!strcmp(line, "\377rабв") && !strcmp(p, "гд"));
	p = locale_line(line, sizeof(line), 7, "Раз два три");
	assert(!strcmp(line, "Раз два") && !strcmp(p, "три"));
	buffer[0] = 0;
	for (int i = 0; i < 120; i++) strcat(buffer, "ю");
	p = locale_line(line, sizeof(line), 79, buffer);
	assert(utf8_cells(line) == 79 && locale_text_valid(line));
	assert(utf8_cells(p) == 41 && locale_text_valid(p));
	locale_chat_ascii(buffer, line);
	assert(strlen(buffer) == 158);
	p = locale_line(line, sizeof(line), 72, buffer);
	assert(strlen(line) == 72 && strlen(p) == 86);
	puts("i18n chat transport and line breaks OK");
}
