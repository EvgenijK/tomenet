/* Exercise the server's real dispatch path, including admin-only audiences. */
#include <assert.h>
#include "server/slash.c"
#include "server/netserver.h"

char list_invalid_name[MAX_LIST_INVALID][ACCNAME_LEN], list_invalid_host[MAX_LIST_INVALID][HOSTNAME_LEN];
char list_invalid_addr[MAX_LIST_INVALID][MAX_CHARS], list_invalid_date[MAX_LIST_INVALID][24];
static player_type ru, en, player;
static player_type *players[] = { NULL, &ru, &en, &player };
player_type **Players = players;
static connection_t first, second, third;
static connection_t *connections[] = { NULL, &first, &second, &third };
bool suppress_message, is_client_side, rl_connection_destroyed;
static int legacy_count;
static char english[MSG_LEN];

void plog(cptr s) { fprintf(stderr, "%s\n", s); }
void quit(cptr s) { plog(s); abort(); }
int find_player(s32b id) { return id == 33 ? 3 : 0; }

void msg_print(int Ind, cptr s) {
	assert(Ind == 2 && strlen(s) < sizeof(english));
	strcpy(english, s);
	legacy_count++;
}

static void expect_line(connection_t *conn, int style, const char *want) {
	unsigned char packet;
	int value;
	char key[MAX_CHARS], text[MSG_LEN];
	sockbuf_t readback = conn->c;
	readback.state = SOCKBUF_READ | SOCKBUF_LOCK;
	readback.ptr = readback.buf;
	assert(Packet_scanf(&readback, "%c%s%d%S", &packet, key, &value, text) == 4);
	assert(packet == PKT_LOCAL_MESSAGE && !*key && value == style);
	assert(!strcmp(text, want));
	assert(readback.ptr == readback.buf + readback.len);
	Sockbuf_clear(&conn->c);
}

int main(void) {
	assert(i18n_server_reload("lib/"));
	assert(!strcmp(character_role("Elf"), "эльф"));
	assert(!strcmp(character_role("Istar"), "истар"));
	assert(!strcmp(character_role("My Custom Class"), "My Custom Class"));
	NumPlayers = 3;
	Conn = connections;
	for (int i = 1; i <= NumPlayers; i++) {
		Players[i]->conn = i;
		Conn[i]->state = CONN_PLAYING;
		Conn[i]->locale_enabled = TRUE;
		Conn[i]->locale_lang = i == 2 ? LANG_EN : LANG_RU;
		assert(Sockbuf_init(&Conn[i]->c, -1, 4096, SOCKBUF_WRITE | SOCKBUF_LOCK) != -1);
	}
	ru.admin_dm = en.admin_wiz = TRUE;
	ru.esp_link = en.esp_link = 33;
	ru.esp_link_type = en.esp_link_type = 1;
	ru.esp_link_flags = en.esp_link_flags = LINKF_MSG;
	msg_admin_composed("msg.admin.stop.none", (struct locale_args){0},
	    "\377y* Shutting down when no players are on anymore *");
	assert(legacy_count == 1 && !strcmp(english, "\377y* Shutting down when no players are on anymore *"));
	expect_line(&first, 'y', "* Остановка после выхода всех игроков. *");
	assert(!third.c.len);
	msg_composed(1, "msg.session.out.reason", (struct locale_args){.name = "Ada", .extra = "A% {name}"}, "test");
	expect_line(&first, 0, "Отключение игрока Ada (A% {name}).");
	assert(!third.c.len);
	ru.esp_link = en.esp_link = 0;
	/* Explicit exclusions apply to both languages. Payloads are opaque,
	 * even when a moderator's reason contains apparent argument slots. */
	msg_broadcast_composed(1, "msg.admin.warning", (struct locale_args){.name = "Ringil %s {n}"},
	    "\374\377R*** Note: Ringil %s {n} ***");
	assert(!first.c.len && legacy_count == 2 && !strcmp(english, "\374\377R*** Note: Ringil %s {n} ***"));
	expect_line(&third, LOCALE_ALL | LOCALE_IMPORTANT | 'R', "*** Внимание! Ringil %s {n} ***");
	char ban[] = "  127.0.0.1  5   multiple  words %s {n}";
	assert(!strcmp(moderation_tail(ban, 2), "multiple  words %s {n}"));
	assert(!strcmp(moderation_tail(ban, 1), "5   multiple  words %s {n}"));
	assert(!moderation_tail("127.0.0.1 5 ", 2));
	assert(ban_fields_fit(1, "127.0.0.1", moderation_tail(ban, 2)));
	char reason[MAX_CHARS + 1];
	memset(reason, 'x', sizeof(reason) - 1);
	reason[MAX_CHARS] = 0;
	assert(!ban_fields_fit(1, "127.0.0.1", reason));
	expect_line(&first, 0, "Причина блокировки должна занимать не более 79 байт.");
	ru.esp_link = en.esp_link = 33;
	report_ban(1, "Ada", NULL, 5, "A% {name}");
	expect_line(&first, 0, "Блокировка учётной записи «Ada» на 5 мин. (A% {name}).");
	msg_colored(1, "msg.admin.help.kick", "\377oUsage: /kick <character name>[:reason]");
	expect_line(&first, 'o', "Команда /kick <имя персонажа>[:причина]");
	msg_colored(3, "msg.admin.mute.self", "\377fYou have been muted.");
	expect_line(&third, 'f', "Вам запрещено писать в чат.");
	/* Unnegotiated clients keep the literal legacy notice. */
	second.locale_enabled = FALSE;
	msg_colored(2, "msg.admin.welcome", "\377G -- Welcome to TomeNET, your account has just been validated!");
	assert(legacy_count == 3 && !strcmp(english, "\377G -- Welcome to TomeNET, your account has just been validated!"));
	report_ban(2, "Ada", "127.0.0.1", -1, "A% {name}");
	assert(legacy_count == 4 && !strcmp(english, "Banning 'Ada'/127.0.0.1 for -1 minutes (A% {name})."));
	report_ban(1, "Ada", "127.0.0.1", -1, "A% {name}");
	expect_line(&first, 0, "Бессрочная блокировка 'Ada'/127.0.0.1 (A% {name}).");
	report_ban(1, NULL, "127.0.0.1", 15, NULL);
	expect_line(&first, 0, "Блокировка IP 127.0.0.1 на 15 мин.");
	strcpy(list_invalid_name[0], "Ringil");
	strcpy(list_invalid_host[0], "host");
	strcpy(list_invalid_addr[0], "127.0.0.1");
	strcpy(list_invalid_date[0], "2027");
	report_pending_account(1, 0, TRUE, TRUE);
	expect_line(&first, 'G', "Подтверждение записи № 0) 2027 Ringil@host (127.0.0.1)");
	assert(!third.c.len);
	msg_composed(2, "msg.admin.missing.translation", (struct locale_args){0}, "Private reason");
	assert(legacy_count == 5 && !strcmp(english, "Private reason") && !third.c.len);
	global_event_type event = {0};
	strcpy(event.title, "Highlander Tournament");
	strcpy(event.description[0], "Player text %s {n}");
	assert(!strcmp(event_title_ru(&event), event.title));
	event_description(2, &event, 5, 0);
	assert(!strcmp(english, event.description[0]));
	event.getype = GE_HIGHLANDER;
	assert(!strcmp(event_title_ru(&event), "Турнир горцев"));
	msg_composed(1, "msg.event.commands", (struct locale_args){.number = 12}, "event");
	expect_line(&first, 0, "Подробности — /evinfo 12. Для участия введите /evsign 12.");
	Sockbuf_clear(&third.c);
	event.getype = GE_ARENA_MONSTER;
	strcpy(event.description[1], "English arena prompt");
	ru.esp_link = 0;
	event_description(1, &event, 5, 1);
	expect_line(&first, 0, "/evsign 5 <имя монстра>. Вы сможете вызвать его на бой насмерть");
	event_description(2, &event, 5, 1);
	assert(!strcmp(english, "English arena prompt"));
	/* Confirmation text has a smaller wire limit than a normal message.
	 * The price, id and default answer must all survive the round trip. */
	struct locale_args price = {.number = 123456789, .amount = 99999};
	char *fallback = "Send 123456789 for 99999?";
	assert(request_prompt(2, "msg.prompt.gold", price, fallback) == fallback);
	char *prompt = request_prompt(1, "msg.prompt.gold", price, fallback);
	assert(!strcmp(prompt, "Отправить 123456789 зол. за 99999 зол.?"));
	assert(strlen(prompt) < MAX_CHARS);
	first.version.major = 5;
	assert(Send_request_cfr(1, RID_SEND_GOLD, prompt, 2) > 0);
	sockbuf_t packet = first.c;
	packet.state = SOCKBUF_READ | SOCKBUF_LOCK;
	packet.ptr = packet.buf;
	char request, reply, received[MAX_CHARS];
	int id;
	assert(Packet_scanf(&packet, "%c%d%s%c", &request, &id, received, &reply) == 4);
	assert((unsigned char)request == PKT_REQUEST_CFR && id == RID_SEND_GOLD && reply == 2);
	assert(!strcmp(received, prompt) && packet.ptr == packet.buf + packet.len);
	assert(request_prompt(1, "msg.prompt.invalid", price, fallback) == fallback);
	assert(!strcmp(request_prompt(1, "msg.prompt.recipient", price, "To: "), "Кому отправить? "));
	for (int i = 1; i <= NumPlayers; i++) Sockbuf_cleanup(&Conn[i]->c);
	puts("i18n admin audiences, command syntax, literal names, reasons and fallback OK");
}
