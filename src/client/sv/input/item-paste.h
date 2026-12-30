#ifndef SV_ITEM_PASTE_H
#define SV_ITEM_PASTE_H
#include <stdbool.h>
#include <stddef.h>

enum { SV_ITEM_CHAT_BYTES = 256 };
typedef enum {
    SV_ITEM_CHAT_GLOBAL, SV_ITEM_CHAT_PARTY, SV_ITEM_CHAT_LEVEL, SV_ITEM_CHAT_GUILD
} SvItemChatMode;

/* Name is the original display byte string, including color escapes. */
bool sv_item_paste_text(char out[SV_ITEM_CHAT_BYTES], const char *name,
                        unsigned tval, unsigned sval, bool metadata, SvItemChatMode);
#endif
