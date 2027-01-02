/* Exercise the actual terminal queue and the editor's byte/cell operations. */
#include "client/angband.h"
#include "client/chat-input.h"
#include <assert.h>

void quit(cptr message) {
	fprintf(stderr, "%s\n", message);
	abort();
}

static void test_queue(void) {
	term t;
	Term = &t;
	assert(!term_init(&t, 80, 2, 8));
	Term_chat_key(0x443);
	assert(!t.keys->length); /* Outside a negotiated chat. */
	term_chat_input = TRUE;
	Term_chat_key('\n');
	Term_chat_key(0x1f642);
	assert(!t.keys->length);
	const char *source = "ЁуЯ";
	while (*source) Term_chat_key(utf8_next(&source));
	assert(t.keys->length == 6);

	int at = 0, end = 0;
	char text[8] = "";
	byte lead = 0;
	for (int i = 0; i < 6; i++) {
		enum chat_key_result result = chat_key_byte(&lead, t.keys->queue[i], text, 7, &end, &at);
		assert(result == (i % 2 ? CHAT_INSERTED : CHAT_PENDING));
		assert(locale_text_valid(text));
	}
	assert(!strcmp(text, "ЁуЯ"));
	assert(chat_key_byte(&lead, (byte)NAVI_KEY_LEFT, text, 7, &end, &at) == CHAT_COMMAND);
	assert(chat_key_byte(&lead, 0xd0, text, 7, &end, &at) == CHAT_PENDING);
	assert(chat_key_byte(&lead, 0x81, text, 7, &end, &at) == CHAT_FULL);
	assert(!lead && end == 6 && at == 6 && !strcmp(text, "ЁуЯ"));
	assert(chat_key_byte(&lead, 0xd0, text, 7, &end, &at) == CHAT_PENDING);
	assert(chat_key_byte(&lead, '\r', text, 7, &end, &at) == CHAT_COMMAND && !lead);
	assert(!term_nuke(&t));
	Term = NULL;
}

static void test_edit(void) {
	assert(chat_item_fits("Яabcю", 15, 2, 3, "item:", NULL));
	assert(!chat_item_fits("Яabcю", 14, 2, 3, "item:", NULL));
	char text[16] = "AЯB";
	int at = 4, end = 4, column;
	at = chat_previous(text, at);
	assert(at == 3 && chat_previous(text, at) == 1 && chat_next(text, 1) == 3);
	assert(chat_insert(text, 15, &end, &at, "ё!", TRUE) == 3);
	assert(!strcmp(text, "AЯё!B") && at == 6);
	chat_delete(text, &end, at, chat_next(text, at)); /* Delete B. */
	assert(!strcmp(text, "AЯё!"));
	at = chat_previous(text, at);
	int left = chat_previous(text, at);
	chat_delete(text, &end, left, at); /* Backspace over ё. */
	at = left;
	assert(!strcmp(text, "AЯ!") && end == 4 && at == 3);
	assert(chat_insert(text, 7, &end, &at, "ёж", TRUE) == 2);
	assert(!strcmp(text, "AЯё!") && at == 5 && end == 6);
	assert(chat_view(text, at, 2, &column) == 3 && column == 1);
	assert(chat_view(text, 1, 2, &column) == 1 && column == 0);
	assert(chat_view(text, end, 2, &column) == 3 && column == 2);
	assert(chat_word_left("one два!", 11) == 4 && chat_word_right("one два!", 3) == 10);
	assert(chat_prefix("Xя", 3, FALSE) == 1 && chat_prefix("Xя", 2, TRUE) == 1);
	assert(chat_prefix("X\xd0", 2, TRUE) == 1);
}

static void test_clipboard(void) {
	char text[32];
	chat_paste(text, 31, "Ира: ё\r\n{a\033\377", TRUE, TRUE);
	assert(!strcmp(text, "Ира:: ё {{a"));
	chat_paste(text, 4, "Aя{", TRUE, TRUE);
	assert(!strcmp(text, "Aя"));
	chat_paste(text, 4, "Яблоко", FALSE, TRUE);
	assert(!strcmp(text, "Яб"));
	chat_paste(text, 31, "/test:OK", TRUE, TRUE);
	assert(!strcmp(text, "/test:OK"));
	chat_paste(text, 31, "ABё!", TRUE, FALSE);
	assert(!strcmp(text, "AB!"));
}

int main(void) {
	i18n_set_language("en");
	test_queue();
	test_edit();
	test_clipboard();
	puts("i18n chat input OK");
	return 0;
}
