/* Exercise the real row flushers with a recording backend instead of a display. */
#include "client/z-term.c"
#include <assert.h>

short screen_icky, screen_line_icky, screen_column_icky;
bool perusing, shopping;
byte use_graphics;
client_setup_t Client_setup;

void quit(cptr message) {
	fprintf(stderr, "%s\n", message);
	abort();
}

int color_char_to_attr(char c) {
	return c == 'r' ? TERM_RED : -1;
}

enum { WIDTH = 16, HEIGHT = 2 };
static char output[HEIGHT][4 * WIDTH + 1];
static int columns[HEIGHT], tiles;

static errr record_text(int x, int y, int n, byte a, cptr s) {
	assert(x == columns[y] && n == utf8_cells(s));
	assert(x + n <= WIDTH && locale_text_valid(s));
	assert(strlen(output[y]) + strlen(s) < sizeof(output[y]));
	assert(a == Term->scr->a[y][x]);
	strcat(output[y], s);
	columns[y] += n;
	return 0;
}

static errr record_tile(int x, int y, byte a, char32_t c) {
	assert(x == columns[y] && y == 0 && a == TERM_WHITE && c == 0x0410);
	columns[y]++;
	tiles++;
	return 0;
}

int main(void) {
	term t;
	assert(term_init(&t, WIDTH, HEIGHT, 16) == 0);
	Term = &t;
	t.text_hook = record_text;
	t.utf8_hook = record_text;
	t.pict_hook = record_tile;
	t.higher_pict = TRUE;

	/* Two-byte letters, colour changes and an escaped marker each have
	 * different byte and cell counts. U+0410 must not collide with tile 1040. */
	char mixed[] = "AАё\377rБВ\377\377abcХХ";
	assert(utf8_cells(mixed) == 11);
	assert(Term_putstr(0, 0, 9, TERM_WHITE, mixed) == 0);
	assert(t.scr->cx == 9 && t.scr->a[0][2] == TERM_WHITE && t.scr->a[0][3] == TERM_RED);
	assert(Term_draw(9, 0, TERM_WHITE, 0x0410) == 0);

	/* The terminal clips at the right edge. The caller resumes on the
	 * next row, advancing by complete characters rather than raw bytes. */
	char line[] = "Приветёлка №1!ABВГДЕЖЗИ";
	int printed = Term_putstr(10, 0, -1, TERM_WHITE, line);
	assert(printed == 6 && t.scr->cu && t.scr->c[1][0] == 0);
	assert(Term_addstr(-1, TERM_WHITE, "x") == -1);
	const char *rest = line;
	for (int i = 0; i < printed; i++) utf8_next(&rest);
	assert(Term_gotoxy(0, 1) == 0);
	assert(Term_addstr(-1, TERM_WHITE, rest) == WIDTH);

	Term_fresh_row_both_wipe(0);
	assert(tiles == 1 && columns[0] == WIDTH);
	assert(!strcmp(output[0], "AАёБВ{abcПривет"));
	Term_fresh_row_both_wipe(0);
	assert(tiles == 1 && columns[0] == WIDTH);
	Term_fresh_row_text_text(1);
	assert(columns[1] == WIDTH && !strcmp(output[1], "ёлка №1!ABВГДЕЖЗ"));

	assert(term_nuke(&t) == 0);
	puts("i18n terminal OK");
	return 0;
}
