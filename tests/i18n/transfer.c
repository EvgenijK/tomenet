#include "i18n.h"
#define SERVER
#include "angband.h"
bool is_client_side = FALSE;
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern int local_file_ack(int, unsigned short);
extern int local_file_err(int, unsigned short);
extern int get_xfers_num(void);
extern void do_xfers(void);
extern void kill_xfers(int);

static char bytes[LOCALE_LIMIT];
static size_t used;
static int finished, full = 1, end_full = 1;
static unsigned short transfer;

int Send_file_data(int ind, unsigned short id, char *buf, unsigned short len) {
	assert(ind == 1 && id == transfer && !finished);
	assert(len && len <= 1024 && used + len <= sizeof(bytes));
	if (full) return 0;
	memcpy(bytes + used, buf, len);
	used += len;
	return 1;
}
int Send_file_end(int ind, unsigned short id) {
	assert(ind == 1 && id == transfer && !finished);
	if (end_full) return 0;
	finished++;
	return 1;
}

int main(void) {
	size_t size;
	assert(i18n_server_reload("lib/"));
	const char *snapshot = locale_snapshot(LANG_RU, &size);
	assert(snapshot && size > 1024);
	transfer = locale_transfer(1, snapshot, size);
	assert(transfer && !local_file_ack(2, transfer));
	do_xfers();
	assert(!used);
	assert(local_file_ack(1, transfer) == 1 && !used);
	do_xfers();
	assert(!used);
	full = 0;
	do_xfers();
	assert(used == 1024);
	while (used < size) {
		size_t before = used;
		assert(local_file_ack(1, transfer) == 1);
		assert(finished || used > before);
		before = used;
		do_xfers();
		assert(used == before); /* no second packet without an ACK */
	}
	assert(local_file_ack(1, transfer) == 1 && !finished);
	end_full = 0;
	do_xfers();
	assert(finished == 1);
	assert(size == used && !memcmp(bytes, snapshot, size));
	assert(local_file_ack(1, transfer) == 2 && !get_xfers_num());
	transfer = locale_transfer(1, snapshot, size);
	local_file_err(1, transfer);
	assert(!get_xfers_num());
	assert(locale_transfer(2, snapshot, size));
	kill_xfers(2);
	assert(!get_xfers_num());
	puts("i18n file transfer, ACK pacing and cancellation OK");
}
