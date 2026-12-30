#include "input/item-paste.h"
#include <stdio.h>
#include <string.h>

bool sv_item_paste_text(char out[SV_ITEM_CHAT_BYTES], const char *name,
                        unsigned tval, unsigned sval, bool metadata, SvItemChatMode mode)
{
    if (!out || !name || !*name || mode < SV_ITEM_CHAT_GLOBAL || mode > SV_ITEM_CHAT_GUILD)
        return false;

    char source[SV_ITEM_CHAT_BYTES * 2];
    const char channel[] = " !#$";
    size_t size = 0;
    if (mode != SV_ITEM_CHAT_GLOBAL) {
        source[size++] = channel[mode];
        source[size++] = ':';
        source[size++] = ' ';
        /* Item messages start with a color token, which also separates a
         * leading colon in the description from the channel tag. */
    }
    source[size++] = (char)0xff;
    source[size++] = 's';

    const char *colon = strchr(name, ':');
    for (const char *p = name; *p && size < SV_ITEM_CHAT_BYTES - 1; ++p) {
        source[size++] = *p;
        /* The list commands escape their first description colon in every
         * channel. Global paste then sees an already doubled colon. */
        if (p == colon) source[size++] = ':';
    }
    if (metadata) {
        int written = snprintf(source + size, sizeof(source) - size, "\372%u,%u", tval, sval);
        if (written > 0) size += (size_t)written;
    }
    if (size >= SV_ITEM_CHAT_BYTES) size = SV_ITEM_CHAT_BYTES - 1;
    /* A truncation can cut the final color token or a metadata suffix. */
    if (size && (unsigned char)source[size - 1] == 0xff) --size;
    memcpy(out, source, size);
    out[size] = '\0';
    return true;
}
