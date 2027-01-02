/* Exercise the real hostility list, combat templates and network senders. */
#include <assert.h>
#include "server/cmd1.c"
#include "server/cmd2.c"
#include "server/spells1.c"
#include "server/netserver.h"

server_opts cfg;
wilderness_type wild_info[MAX_WILD_Y][MAX_WILD_X];
party_type parties[MAX_PARTIES];
static player_type attacker, defender, witness;
static player_type *players[] = { NULL, &attacker, &defender, &witness };
player_type **Players = players;
static connection_t first, second, third;
static connection_t *connections[] = { NULL, &first, &second, &third };
bool suppress_message;
bool is_client_side, rl_connection_destroyed;
void plog(cptr s) { abort(); }
void quit(cptr s) { abort(); }
static int legacy_count;
static char english[MSG_LEN];

int find_player(s32b id) { return id; }
bool check_blood_bond(int a, int b) { assert(a > 0 && b > 0); return FALSE; }
int s_printf(const char *text, ...) { return 0; }
void player_death(int i) { abort(); }
void msg_print(int i, cptr s) {
	assert(i == 2 && strlen(s) < sizeof(english));
	strcpy(english, s);
	legacy_count++;
}
int name_lookup(int i, cptr name, u16b party, bool account, bool quiet) {
	assert(party && i == 1);
	if (!strcmp(name, parties[1].name)) return -1;
	assert(!strcmp(name, defender.name));
	return 2;
}
int name_lookup_loose(int i, cptr name, u16b party, bool account, bool quiet) {
	return name_lookup(i, name, party, account, quiet);
}

static void expect(connection_t *conn, int style, const char *want) {
	char text[MSG_LEN], key[LOCALE_KEY];
	int flags;
	unsigned char type;
	sockbuf_t packet = conn->c;
	packet.state = SOCKBUF_READ | SOCKBUF_LOCK;
	packet.ptr = packet.buf;
	assert(Packet_scanf(&packet, "%c%s%d%S", &type, key, &flags, text) == 4);
	assert(packet.ptr == packet.buf + packet.len);
	assert(type == PKT_LOCAL_MESSAGE && flags == style && !*key);
	assert(!strcmp(text, want));
	Sockbuf_clear(&conn->c);
}

int main(void) {
	assert(i18n_server_reload("lib/"));
	NumPlayers = 3;
	Conn = connections;
	for (int i = 1; i <= NumPlayers; i++) {
		connection_t *conn = Conn[i];
		Players[i]->conn = Players[i]->id = i;
		conn->state = CONN_PLAYING;
		conn->locale_enabled = i != 2;
		conn->locale_lang = LANG_RU;
		assert(Sockbuf_init(&conn->c, -1, 4096, SOCKBUF_WRITE | SOCKBUF_LOCK) != -1);
	}
	strcpy(attacker.name, "Kobold");
	strcpy(defender.name, "Ringil");
	strcpy(parties[1].name, "Wolf {n}%s");
	hash_entry entry = {.name = defender.name, .id = 2};
	hash_table[2] = &entry;
	wild_info[0][0].type = WILD_TOWN;
	cfg.use_pk_rules = PK_RULES_TRAD;
	const int important = LOCALE_ALL | LOCALE_IMPORTANT;

	assert(add_hostility(1, defender.name, TRUE, TRUE));
	assert(attacker.hostile && attacker.hostile->id == defender.id);
	expect(&first, important | 'R', "Вы объявили войну игроку Ringil.");
	assert(!strcmp(english, "\374\377R* Player Kobold declared war on you! *"));
	assert(!add_hostility(1, defender.name, TRUE, TRUE));
	expect(&first, 'y', "Вы уже враждуете с игроком Ringil.");
	assert(remove_hostility(1, defender.name, TRUE));
	assert(!attacker.hostile);
	expect(&first, important | 'G', "Вы больше не враждуете с игроком Ringil.");
	assert(!strcmp(english, "\374\377GKobold is no longer hostile toward you."));
	assert(legacy_count == 2 && !third.c.len);

	assert(add_hostility(1, parties[1].name, TRUE, TRUE));
	expect(&first, 'R', "Вы объявили войну группе «Wolf {n}%s».");
	expect(&third, important | 'R', "* Kobold объявляет войну группе «Wolf {n}%s». *");
	assert(!strcmp(english, "\374\377R* Kobold declares war on party 'Wolf {n}%s'. *"));
	assert(remove_hostility(1, parties[1].name, TRUE));
	expect(&first, important | 'G', "Вы больше не враждуете с группой «Wolf {n}%s».");
	expect(&third, important | 'G', "Kobold больше не враждует с группой «Wolf {n}%s».");
	assert(legacy_count == 4 && !attacker.hostile);

	/* Attacker sees the target, target cannot see the attacker. */
	attacker.play_vis[2] = TRUE;
	struct pvp_name target = pvp_seen_by(&attacker, 2);
	struct pvp_name actor = pvp_seen_by(&defender, 1);
	assert(!strcmp(target.ru, "Ringil") && !strcmp(target.en, "Ringil"));
	assert(!strcmp(actor.ru, "Кто-то") && !strcmp(actor.en, "Someone"));
	defender.play_vis[1] = TRUE;
	defender.image = 1;
	actor = pvp_seen_by(&defender, 1);
	assert(!strcmp(actor.ru, "Кто-то") && !strcmp(actor.en, "Someone"));
	defender.image = 0;
	actor = pvp_seen_by(&defender, 1);
	assert(!strcmp(actor.ru, "Kobold") && !strcmp(actor.en, "Kobold"));
	projectile_message(1, -2, NULL, "Ringil", "Ringil fires a magic missile for", 'o', 35);
	expect(&first, 0, "Ringil выпускает магическую стрелу! Вы получаете 35 урона.");
	attacker.image = 1;
	projectile_message(1, -2, NULL, "Ringil", "Ringil fires a magic missile for", 'o', 35);
	expect(&first, 0, "В вас что-то попадает! Урон: 35.");
	attacker.image = 0;
	defender.play_vis[1] = FALSE;
	projectile_message(2, -1, NULL, "It", "Kobold breathes fire for", 'o', 35);
	assert(!strcmp(english, "You are hit by something for \377o35 \377wdamage!"));

	pvp_hit(1, defender.name, 17, -1, "You hit Ringil.");
	expect(&first, 0, "Ringil получает 17 урона от вашего удара.");
	pvp_hit(1, defender.name, 17, 0, "You punch Ringil.");
	expect(&first, 0, "Ringil получает 17 урона от вашей атаки кулаком.");
	pvp_missile_hit(1, 2, TRUE, pvp_seen_by(&defender, 1),
	    "Кинжал 'Ringil'", "Dagger 'Ringil'", 18, TRUE);
	expect(&first, 0, "Ringil получает 18 урона. Снаряд — Кинжал 'Ringil'.");
	assert(!strcmp(english, "Someone hits you with a Dagger 'Ringil' for \377R18 \377wdamage."));
	pvp_missile_hit(1, 2, FALSE, pvp_seen_by(&defender, 1), "Стрела", "Arrow", 23, FALSE);
	expect(&first, 0, "Попадание в цель! Снаряд — Стрела.");
	assert(!strcmp(english, "You are hit by an Arrow!"));

	/* An unrelated observer sees neither invitation nor removal. */
	attacker.guild = defender.guild = 1;
	witness.guild = 2;
	attacker.esp_link = witness.id;
	attacker.esp_link_type = 1;
	attacker.esp_link_flags = LINKF_MSG;
	struct locale_args added = {.name = "Ringil", .extra = "Wolf {n}%s", .actor = "Ada"};
	group_notice(1, TRUE, "msg.party.guild.add", added, "\374\377yRingil has been added to Wolf {n}%s by Ada.");
	expect(&first, important | 'y', "Ada принимает игрока Ringil в гильдию «Wolf {n}%s».");
	assert(!strcmp(english, "\374\377yRingil has been added to Wolf {n}%s by Ada.") && !third.c.len);
	attacker.party = defender.party = 2;
	witness.party = 1;
	group_notice(2, FALSE, "msg.party.leave", added, "\374\377yRingil has left the party.");
	expect(&first, important | 'y', "Ringil покидает группу.");
	assert(!strcmp(english, "\374\377yRingil has left the party.") && !third.c.len);
	attacker.esp_link = attacker.esp_link_type = 0;
	auction_print_error(1, AUCTION_ERROR_INVALID_ID);
	expect(&first, 'B', "[@] Неверный номер лота!");
	auction_time_notice(1, "msg.auction.remaining", 90004, "\377B[@] \377wTime left: ");
	expect(&first, 'B', "[@] Осталось времени — 25 ч 0 мин 4 с");
	auction_time_notice(2, "msg.auction.remaining", 90004, "\377B[@] \377wTime left: ");
	assert(!strcmp(english, "\377B[@] \377wTime left: 1 days and 1 hours"));
	msg_composed(1, "msg.auction.sold", (struct locale_args){.name = "Ada", .number = 35, .amount = 9999}, "sold");
	expect(&first, 0, "[@] Ada выкупает лот №35 за 9999 золотых.");
	spell_effect_notice(1, "msg.rune.trace", "moderate light bolt", 15, "You trace a moderate light bolt with 15 mana.");
	expect(&first, 0, "Вы чертите руны «Умеренный / Свет / Стрела», расходуя 15 маны.");
	spell_effect_notice(2, "msg.rune.mana", "odd rune", 8, "Missing mana.");
	assert(!strcmp(english, "Missing mana."));
	spell_effect_notice(1, "msg.rune.project", "", 4, "radius 4");
	expect(&first, 0, "Ваши вспомогательные заклинания теперь действуют на игроков в радиусе 4.");
	puts("i18n group audiences and auctions OK");
	for (int i = 1; i <= NumPlayers; i++) Sockbuf_cleanup(&Conn[i]->c);
	puts("i18n PvP hostility, parties, mixed-language observers and martial arts OK");
}
