#include "quest-locale.h"
#include <assert.h>
#include <stdio.h>

static void check_dialogues(void) {
	FILE *file = fopen("lib/game/q_info.txt", "r");
	char line[2048], rendered[512];
	int count = 0, calls = 0;
	assert(file);
	while (fgets(line, sizeof(line), file)) {
		line[strcspn(line, "\r\n")] = 0;
		char *row = !strncmp(line, "$TEST_SERVER$", 13) ? line + 13 : line;
		if (strncmp(row, "W:", 2) && strncmp(row, "Wr:", 3) && strncmp(row, "yR:", 3) &&
		    strncmp(row, "X:", 2) && strncmp(row, "x:", 2)) continue;
		char *source = strrchr(row, ':') + 1;
		if (!strncmp(source, "//", 2)) {
			assert(!quest_dialogue_text(source, 'y'));
			calls++;
			continue;
		}
		const char *ru = quest_dialogue_text(source, 'y');
		assert(ru);
		/* Input remains English. Every marked command must be discoverable. */
		for (char *p = source; (p = strstr(p, "[[")); p += 2) {
			char *end = strstr(p, "]]");
			assert(end);
			char last = end[2];
			end[2] = 0;
			assert(strstr(ru, p));
			end[2] = last;
			p[0] = end[0] = '\377';
			p[1] = 'y';
			end[1] = '-';
		}
		assert(!strcmp(quest_dialogue_text(source, 'y'), ru));
		assert(quest_expand(rendered, sizeof(rendered), ru, "Player", "новичок", "эльф", "Стражник"));
		assert(!strstr(rendered, "$$") && locale_text_valid(rendered));
		count++;
	}
	fclose(file);
	assert(count >= 77 && calls >= 9);
	printf("%d quest lines, %d untouched Lua calls\n", count, calls);
}

static void check_help(const char *path) {
	char raw[512], wire[512], translated[LOCALE_TEXT];
	FILE *file = fopen(path, "r");
	int lines = 0;
	assert(file);
	while (fgets(raw, sizeof(raw), file)) {
		raw[strcspn(raw, "\r\n")] = 0;
		if (!*raw) continue;
		/* Simulate Send_special_line's colour conversion. */
		strcpy(wire, "\377w");
		size_t n = 2;
		for (const char *p = raw; *p; p++) {
			if (*p == '\\' && p[1] == '{') {
				wire[n++] = '\377';
				p++;
			} else wire[n++] = *p;
		}
		wire[n] = 0;
		assert(quest_help_line(translated, sizeof(translated), wire));
		assert(utf8_cells(translated) <= 79);
		if (strstr(raw, "Drop item")) assert(strstr(translated, "\377Bd   Бросить\377w"));
		lines++;
	}
	fclose(file);
	assert(lines == 38);
}

static void check_catalog(void) {
	FILE *file = fopen("lib/locale/en/quests.tsv", "r");
	char line[512], expanded[512];
	int total = 0;
	assert(file);
	while (fgets(line, sizeof(line), file)) {
		line[strcspn(line, "\r\n")] = 0;
		char *en = strchr(line, '\t');
		assert(en);
		*en++ = 0;
		assert(!strcmp(locale_source(line), en));
		const char *ru = locale_event(LANG_RU, line);
		assert(ru && locale_text_valid(ru));
		if (strncmp(line, "quest.advice.", 13)) continue;
		assert(quest_expand(expanded, sizeof(expanded), en, "death knight", NULL, NULL, NULL));
		const char *advice = quest_advice(expanded, "death knight");
		assert(advice && !strcmp(ru, advice));
		assert(quest_expand(expanded, sizeof(expanded), advice, "рыцарь смерти", NULL, NULL, NULL));
		assert(!strstr(expanded, "$$"));
		total++;
	}
	fclose(file);
	assert(total >= 110);
	printf("%d distinct elder hints\n", total);
}

int main(void) {
	char buf[512];
	i18n_set_language("ru");
	i18n_client_init("lib/");
	check_dialogues();
	check_help("lib/text/tomenet.hlp");
	check_help("lib/text/tomenet-rl.hlp");
	check_catalog();
	assert(!quest_dialogue_text("User-defined story", 'y'));
	assert(!quest_dialogue_text("\377Bunknown colour", 'y'));
	assert(!quest_help_line(buf, sizeof(buf), "\377wCustom help"));
	assert(!quest_expand(buf, sizeof(buf), "//script()", NULL, NULL, NULL, NULL));
	assert(!quest_expand(buf, sizeof(buf), "$$p1", NULL, NULL, NULL, NULL));
	assert(!quest_expand(buf, sizeof(buf), "$$Q", "Joe", NULL, NULL, NULL));
	assert(!quest_expand(buf, 3, "Привет", NULL, NULL, NULL, NULL));
	assert(!strcmp(quest_expand(buf, sizeof(buf), "Hi $$N", "%s$$T", NULL, NULL, NULL), "Hi %s$$T"));
	assert(!strcmp(quest_expand(buf, sizeof(buf), locale_event(LANG_RU, "quest.msg.stacks"),
		"7", "2", NULL, NULL), "Получено предметов — 7, стопок — 2."));
	puts("i18n quest dialogue, notifications and both help sheets OK");
}
