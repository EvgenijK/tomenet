/* Capture redraws invoked by real client packets. Neither user-supplied names
 * nor the prefix used for Iron Team detection may pass through tr(). */
#include <assert.h>
#include "client/nclient.c"

static char rows[24][512];
static bool cleared[24];

void plog(cptr s) { fprintf(stderr, "%s\n", s); abort(); }
void quit(cptr s) { plog(s); abort(); }

errr Term_putstr(int x, int y, int n, byte a, cptr s) {
	assert(y >= 0 && y < 24 && x >= 0);
	assert(strlen(s) < sizeof(rows[y]));
	if (y == 2 || ((y == 4 || y == 9) && *s == '(')) assert(cleared[y]);
	cleared[y] = FALSE;
	int cells = 0;
	for (cptr p = s; *p; ) {
		if (*p == '\377') { assert(p[1]); p += 2; continue; }
		assert(utf8_next(&p) >= 32);
		cells++;
	}
	assert(x + cells <= 80);
	strcpy(rows[y], s);
	return 0;
}

errr Term_erase(int x, int y, int n) { rows[y][0] = 0; cleared[y] = TRUE; return 0; }
errr Term_locate(int *x, int *y) { *x = 1; *y = 3; return 0; }
errr Term_gotoxy(int x, int y) { assert(x == 1 && y == 3); return 0; }

void c_put_str(byte attr, cptr str, int row, int col) {
	assert(row == ROW_TITLE && col == COL_TITLE);
	assert(strlen(str) < sizeof(rows[row]));
	strcpy(rows[row], str);
}

int main(int argc, char **argv) {
	assert(argc == 2);
	byte colour = TERM_WHITE;
	assert(!strcmp(special_line_start("\377gЩит \377R+1", 5, &colour), "1"));
	assert(colour == TERM_L_RED);
	assert(!strcmp(special_line_start("\377gЩит \377R+1\377- за 7", 7, &colour), "за 7"));
	assert(colour == TERM_GREEN);
	assert(!strcmp(special_line_start("Я\377\377x", 2, &colour), "x"));
	assert(!*special_line_start("Я", 500, &colour));
	server_version.major = 5;
	party_mode = guildcfg_mode = TRUE;
	assert(Sockbuf_init(&rbuf, -1, 4096, SOCKBUF_READ | SOCKBUF_LOCK) != -1);
	assert(Sockbuf_init(&wbuf, -1, 4096, SOCKBUF_WRITE | SOCKBUF_LOCK) != -1);
	for (int ru = 0; ru <= 1; ru++) {
		i18n_set_language(ru ? "ru" : "en");
		i18n_client_init("lib/");
		prt_title("Novice");
		assert(!strcmp(rows[ROW_TITLE], ru ? "Новичок" : "Novice"));
		prt_title("\377vHeroine");
		assert(!strcmp(rows[ROW_TITLE], ru ? "\377vГероиня" : "\377vHeroine"));
		prt_title("Novice %s");
		assert(!strcmp(rows[ROW_TITLE], "Novice %s"));
		assert(Packet_printf(&wbuf, "%c%s%s%s", PKT_PARTY, "Iron Team %s", "2", "Fire") > 0);
		assert(Packet_printf(&wbuf, "%c%s%s%s", PKT_GUILD, "Water", "3", "A{n}") > 0);
		assert(Packet_printf(&wbuf, "%c%d%d%d%d%d%d%d%s%s", PKT_GUILD_CFG,
		    1, GFLG_ALLOW_ADDERS, 17, 2, 32, 31, 8, "Speed", "%s{n}") > 0);
		assert(Packet_printf(&wbuf, "%c%s%s%s", PKT_GUILD, "", "", "") > 0);
		memcpy(rbuf.buf, wbuf.buf, wbuf.len);
		rbuf.ptr = rbuf.buf;
		rbuf.len = wbuf.len;
		wbuf.len = 0;
		assert(Receive_party() == 1 && party_info_mode == PA_IRONTEAM);
		assert(!strcmp(rows[21], "Iron Team %s (2, Fire)"));
		assert(!strcmp(rows[4], ru ? "(\377G3\377w) Добавить игрока в группу" : "(\377G3\377w) Add a player to party"));
		assert(Receive_guild() == 1 && !strcmp(rows[22], "Water (3, A{n})"));
		assert(!strcmp(rows[9], ru ? "(\377Ub\377w) Добавить игрока в гильдию" : "(\377Ub\377w) Add a player to guild"));
		assert(Receive_guild_config() == 1);
		assert(!strcmp(rows[2], ru ? "Зал гильдии находится в северо-восточной части сектора (32,31)." :
		    "The guild hall is located in the north-eastern area of (32,31)."));
		assert(strstr(rows[4], ru ? "\377GДА" : "\377GYES"));
		assert(strstr(rows[6], ru ? "\377rнет" : "\377rno "));
		assert(strstr(rows[9], "17"));
		assert(strstr(rows[11], "Speed, %s{n}"));
		guildhall_wx = -1;
		display_guild_config();
		assert(!strcmp(rows[2], ru ? "У гильдии нет своего зала." : "The guild does not own a guild hall."));
		assert(Receive_guild() == 1);
		assert(!strcmp(rows[9], ru ? "(\377Ub\377w) Вступить в гильдию" : "(\377Ub\377w) Add yourself to guild"));
	}
	locale_client_connect(argv[1], "local", 1234);
	const char update0[] = "rank.novice\tУченик\n";
	assert(locale_install(update0, sizeof(update0) - 1, "088bb6ff4f7c3df6fe4dc48d81662c7e"));
	prt_title("Novice");
	assert(!strcmp(rows[ROW_TITLE], "Ученик"));
	const char update1[] = "rank.novice\t1234567890123\n";
	assert(locale_install(update1, sizeof(update1) - 1, "6e2befcd7ba553b1a69374bb6c441f08"));
	prt_title("Novice");
	assert(!strcmp(rows[ROW_TITLE], "Novice"));
	puts("i18n ranks, party/guild redraws, colours and literal player names OK");
	return 0;
}
