/* Exercise both packet endpoints and real catalog rendering without a live
 * server. The server writes its wire bytes for the client test to consume. */
#include <assert.h>
#ifdef CLIENT_SIDE
#include "client/nclient.c"

bool perusing, shopping, is_client_side = TRUE, rl_connection_destroyed;
short screen_icky;
client_opts c_cfg;
unsigned char lamp_fainting;
static char output[MSG_LEN];
static int calls;
errr Term_switch(int screen) { abort(); }
void c_msg_print(cptr text) {
	assert(strlen(text) < sizeof(output));
	strcpy(output, text);
	calls++;
}
int main(void) {
	assert(Sockbuf_init(&rbuf, -1, 4096, SOCKBUF_READ | SOCKBUF_LOCK) != -1);
	rbuf.len = fread(rbuf.buf, 1, rbuf.size, stdin);
	assert(Receive_local_message() == 1 && calls == 1);
	assert(!strcmp(output, "\377gВы восстанавливаете 42 ОЗ."));
	assert(Receive_local_message() == 1 && calls == 2);
	assert(!strncmp(output, "\377R", 2) && locale_text_valid(output + 2));
	assert(utf8_cells(output + 2) == 79);
	assert(Receive_local_message() == 1 && calls == 3);
	assert(!strcmp(output, "\377\377\377Rя"));
	assert(Receive_local_message() == 1 && calls == 4);
	assert(!strcmp(output, "Вы восстанавливаете 11 ОЗ."));
	assert(Receive_local_message() == 1 && calls == 5);
	assert(!strcmp(output, "Ваш свет тускнеет.") && lamp_fainting == 30);
	assert(Receive_local_message() == 1 && calls == 6);
	assert(!strcmp(output, "\374\376\377UЗадание"));
	/* Unknown style bits, raw control bytes and invalid colours do not print. */
	for (int i = 0; i < 3; i++) assert(Receive_local_message() == 1 && calls == 6);
	static const char *expected[] = {
		"\374\376\377yВы уничтожили клубок белых червей. (1 ОП)",
		"\374\376\377uОгромный склизкий клубок червей.",
		"\377yКобольд погибает. Урон: 17. (<1 ОП)",
		"Вы убили нечто.",
		"Кобольд сопротивляется. Урон: 4.",
		"Кобольд засыпает.",
		"Водный кобольд получает 23 урона.",
		"У вас: Кинжал {test %s {n}} (c)(a).",
		"Покупка за 370 золота: Кинжал.",
		"У вас: Кинжал of Speed (a).",
		"На продажу: Кинжал of Speed (b)(c).",
		"Украдено: Кинжал of Speed.",
		"У вас: a Dagger (b).",
		"\377uВы входите в локацию «Учебная башня».",
		"\374\376\377GВы достигли уровня 8. Доступно очков навыков: 13.",
		"Кобольд выдыхает пламя! Вы получаете 24 урона.",
		"В вас что-то попадает! Урон: 24.",
		"\377yНечто погибает. Последний удар наносит кто-то (8 урона).",
		"\377yНечто погибает. Последний удар наносит Ada (8 урона).",
		"В вас что-то попадает! Урон: 24.",
		"\377yНечто погибает. Последний удар наносит кто-то (8 урона).",
		"\377yВолк рассыпается в прах. Последний удар наносит кто-то (8 урона).",
		"\377yКобольд погибает. Урон: 8.",
		"\374\376\377GВам запретили писать в чат на 42 сек.",
		"\375\376\377GВам запретили писать в чат!",
		"Отключение игрока Eva ({n}%s)."
	};
	for (size_t i = 0; i < sizeof(expected)/sizeof(*expected); i++) {
		assert(Receive_local_message() == 1 && calls == 7 + (int)i);
		if (strcmp(output, expected[i])) fprintf(stderr, "message %zu: %s\n", i, output);
		assert(!strcmp(output, expected[i]));
	}
	/* Read an actual server-generated caption including the old marker.
	 * The string used by auto-inscriptions remains canonical English. */
	char wire[MSG_LEN], rendered[ITEM_DISPLAY_BYTES];
	struct item_caption caption;
	int at, len;
	i18n_set_language("ru");
	i18n_client_init("lib/");
	assert(Packet_scanf(&rbuf, "%S", wire) == 1 && decode_inventory_name(&caption, wire));
	read_inscription(wire, &at, &len);
	assert(at == 8 && len == 9 && !strcmp(wire, "a Dagger of Speed"));
	assert(*caption.base && !*caption.suffix && caption.note == at && caption.note_len == len);
	item_display_caption(rendered, sizeof(rendered), wire, &caption, at, 79);
	assert(!strcmp(rendered, "Кинжал of Speed"));
	assert(Packet_scanf(&rbuf, "%S", wire) == 1 && item_decode(&caption, wire, ONAME_LEN));
	assert(caption.note == 8 && caption.note_len == 9 && !*caption.suffix);
	item_display_caption(rendered, sizeof(rendered), wire, &caption, 0, 79);
	assert(!strcmp(rendered, "Кинжал of Speed"));
	read_inscription(wire, &at, &len);
	assert(!at && !len);
	strcpy(wire, "a Dagger\373\177xx");
	read_inscription(wire, &at, &len);
	assert(at == 8 && len == 2);
	assert(rbuf.ptr == rbuf.buf + rbuf.len);
	Sockbuf_cleanup(&rbuf);
	puts("i18n server/client colors, line breaks, ESP, fallback and lamp effect OK");
}

#else
#define SERVER
#include "server/angband.h"
#include "server/netserver.h"
#include "server/monster-locale.h"
cptr quark_str(s32b note) { assert(note == 1); return "# of Speed"; }
static player_type user, observer;
static monster_type races[2];
monster_type *m_list = races;
static player_type *players[] = { NULL, &user, &observer };
player_type **Players = players;
static connection_t first, second;
static connection_t *connections[] = { NULL, &first, &second };
bool suppress_message;
unsigned short locale_transfer(int ind, const char *data, size_t size) {
	assert(ind == 1 && data && size);
	return 7;
}
static int legacy_count;
static char legacy[MSG_LEN];

int find_player(s32b id) { return id == 22 ? 2 : id == 11 ? 1 : 0; }
void msg_print(int Ind, cptr s) {
	assert(Ind == 2 && strlen(s) < sizeof(legacy));
	strcpy(legacy, s);
	legacy_count++;
}
int main(void) {
	char paragraph[MSG_LEN] = "";
	assert(i18n_server_reload("lib/"));
	Conn = connections;
	NumPlayers = 1;
	first.state = second.state = CONN_PLAYING;
	user.conn = 1;
	observer.conn = 2;
	first.locale_lang = LANG_RU;
	assert(player_language(1) == LANG_EN);
	first.locale_login = TRUE;
	assert(player_language(1) == LANG_RU);
	first.locale_login = FALSE;
	first.locale_enabled = TRUE;
	second.locale_lang = LANG_RU; /* not negotiated -> legacy */
	user.esp_link = 22;
	user.esp_link_type = 1;
	user.esp_link_flags = LINKF_MSG;
	assert(Sockbuf_init(&first.c, -1, 4096, SOCKBUF_WRITE | SOCKBUF_LOCK) != -1);
	/* A full socket must not be left with a partial file header. */
	first.c.len = first.c.size - 7;
	refresh_locales();
	assert(first.locale_pending && !first.locale_xfer && first.c.len == first.c.size - 7);
	assert(!Send_file_data(1, 1, "ab", 2) && first.c.len == first.c.size - 7);
	first.c.len = first.c.size - 4;
	assert(!Send_file_end(1, 1) && first.c.len == first.c.size - 4);
	first.c.len = 0;
	refresh_locales();
	assert(!first.locale_pending && first.locale_xfer == 7 && first.c.len == 5 + LOCALE_DIGEST);
	first.c.len = 0;
	first.locale_xfer = 0;
	msg_colored_int(1, "hp.heal", 42, "\377gYou are healed for {n} hit points.");
	assert(legacy_count == 1 && !strcmp(legacy, "\377gYou are healed for 42 hit points."));
	for (int i = 0; i < 80; i++) strcat(paragraph, "я");
	msg_translated(1, paragraph, "\377RWarning!");
	assert(legacy_count == 2 && !strcmp(legacy, "\377RWarning!"));
	/* Observer sending to a Russian ESP recipient. */
	user.esp_link = 0;
	observer.esp_link = 11;
	observer.esp_link_flags = LINKF_MSG;
	observer.esp_link_type = 1;
	msg_translated(2, "Вы восстанавливаете 11 ОЗ.", "You are healed for 11 hit points.");
	assert(legacy_count == 3 && !strcmp(legacy, "You are healed for 11 hit points."));
	observer.esp_link = 0;
	user.esp_link = 22;
	msg_event(1, "lamp.faint", HCMSG_LIGHT_FAINT);
	assert(legacy_count == 4 && !strcmp(legacy, HCMSG_LIGHT_FAINT));
	user.esp_link = 0;
	msg_translated(1, "Задание", "\374\377UQuest");
	suppress_message = TRUE;
	msg_colored(1, "stun.start", "\377oYou have been stunned.");
	assert(legacy_count == 4);
	Packet_printf(&first.c, "%c%s%d%S", PKT_LOCAL_MESSAGE, "", 0x1000, "bad");
	Packet_printf(&first.c, "%c%s%d%S", PKT_LOCAL_MESSAGE, "", 'g', "\377Rbad");
	Packet_printf(&first.c, "%c%s%d%S", PKT_LOCAL_MESSAGE, "", 1, "bad");
	/* Same kill as seen by a Russian player and an English ESP recipient. */
	suppress_message = FALSE;
	user.esp_link = 22;
	monster_type monster = {0};
	monster.r_idx = 31;
	const char *slain = "\374\377yYou have destroyed the White worm mass. (1 XP)";
	monster_victory(1, &monster, "the White worm mass", "destroyed", NULL, 0, 1, FALSE, slain);
	assert(legacy_count == 5 && !strcmp(legacy, slain));
	msg_monster_lore(1, 31, "White worm mass", "It is a large slimy mass of worms.");
	assert(legacy_count == 6 && !strcmp(legacy, "\374\377uIt is a large slimy mass of worms."));
	user.esp_link = 0;
	monster_victory(1, &monster, "the Kobold", NULL, " dies", 17, 0, TRUE, "\377yThe Kobold dies.");
	monster_victory(1, &monster, "it", "killed", NULL, 0, -1, FALSE, "You have killed it.");
	monster_effect_message(1, &monster, "the Kobold", " resists", 4, TRUE, "resists");
	monster_effect_message(1, &monster, "the Kobold", " falls asleep", 0, FALSE, "sleeps");
	monster_message(1, &monster, "the Aquatic kobold", "monster.pain.2", 23, "damage");
	object_type dagger = {0};
	msg_inventory(1, "You have", &dagger, "a Dagger {test %s {n}}", 'c', 'a');
	msg_item(1, "msg.buy", &dagger, "a Dagger", 370, "You bought a Dagger for 370 gold.");
	dagger.note = 1;
	msg_inventory(1, "You have", &dagger, "a Dagger of Speed", 'a', 0);
	msg_inventory(1, "Selling", &dagger, "a Dagger of Speed", 'b', 'c');
	msg_item(1, "msg.steal", &dagger, "a Dagger of Speed", 0, "You stole a Dagger of Speed.");
	dagger.note = 0;
	dagger.tval = TV_SPECIAL;
	dagger.sval = SV_CUSTOM_OBJECT;
	msg_inventory(1, "You have", &dagger, "a Dagger", 'b', 0);
	msg_place(1, "msg.enter", "The Training Tower");
	msg_composed(1, "msg.level", (struct locale_args){.number = 8, .extra = "13"}, "\374\377GWelcome");
	monster_projectile(1, &monster, "the Kobold", "The Kobold breathes fire for", 'o', 24);
	monster_projectile(2, &monster, "it", "The Kobold breathes fire for", 'o', 24);
	assert(!strcmp(legacy, "You are hit by something for \377o24 \377wdamage!"));
	monster_projectile(1, &monster, "it", "The Kobold breathes fire for", 'o', 24);
	/* Observer visibility, hallucination and kill credit are independent. */
	NumPlayers = 2;
	strcpy(observer.name, "Ada");
	int before = first.c.len;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "destroyed", NULL, 8);
	user.cave_flag[0][0] = CAVE_VIEW;
	observer.admin_dm = TRUE;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "destroyed", NULL, 8);
	assert(first.c.len == before);
	observer.admin_dm = FALSE;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "destroyed", NULL, 8);
	user.play_vis[2] = TRUE;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "destroyed", NULL, 8);
	user.mon_vis[1] = TRUE;
	user.image = 1;
	monster_projectile(1, &monster, "the Wolf", "The Kobold breathes fire for", 'o', 24);
	msg_near_victory(2, 1, "the Kobold", "Kobold", "destroyed", NULL, 8);
	observer.image = 1;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "destroyed", NULL, 8);
	user.image = observer.image = 0;
	msg_near_victory(2, 1, "the Kobold", "the Wolf", "slain", " dies", 8);
	/* Unknown spells/custom targets must not acquire a misleading description. */
	monster_effect_message(2, &monster, "the Kobold", " custom", 4, TRUE, "custom spell");
	assert(!strcmp(legacy, "custom spell"));
	monster.questor = 1;
	monster_victory(2, &monster, "the Kobold", "slain", NULL, 0, 12, FALSE, "questor");
	assert(!strcmp(legacy, "questor"));
	msg_monster_lore(2, 31, "Different monster", "Different lore");
	assert(!strcmp(legacy, "\374\377uDifferent lore"));
	/* One packet per recipient, even with reciprocal ESP. Only admins
	 * receive private notices and user fields are never expanded twice. */
	first.locale_fields = TRUE;
	user.esp_link = 22;
	observer.esp_link = 11;
	int prior = legacy_count;
	msg_broadcast_composed(0, "msg.session.muted.sec", (struct locale_args){.number=42}, "\374\377GTest 42");
	assert(legacy_count == prior + 1 && !strcmp(legacy, "\374\377GTest 42"));
	msg_broadcast_composed(2, "msg.session.muted", (struct locale_args){0}, "\375\377GTest");
	user.admin_wiz = TRUE;
	msg_admin_composed("msg.session.out.reason", (struct locale_args){.name="Eva", .extra="{n}%s"}, "admin");
	assert(legacy_count == prior + 1);
	before = first.c.len;
	msg_broadcast_composed(1, "msg.missing", (struct locale_args){0}, "en");
	assert(first.c.len == before && legacy_count == prior + 2 && !strcmp(legacy, "en"));
	char encoded[MSG_LEN];
	object_type inscribed = {.note = 1};
	Packet_printf(&first.c, "%S", item_wire_name(encoded, sizeof(encoded), &inscribed, "a Dagger\373\012 of Speed"));
	Packet_printf(&first.c, "%S", item_wire_name(encoded, sizeof(encoded), &inscribed, "a Dagger of Speed"));
	assert(fwrite(first.c.buf, 1, first.c.len, stdout) == (size_t)first.c.len);
	Sockbuf_cleanup(&first.c);
}
#endif

void plog(cptr s) { fprintf(stderr, "%s\n", s); abort(); }
void quit(cptr s) { plog(s); abort(); }
#ifdef CLIENT_SIDE
char *format(cptr fmt, ...) { abort(); }
#endif
