#include "protocol/spells-update.h"
#include <string.h>
static uint16_t get16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}
static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
bool sv_spell_packet_supported(unsigned char type)
{
    return type == 48 || type == 139 || type == 173;
}
SvResult sv_spell_packet_decode(const void *data, size_t available, SvSpellUpdate *out, size_t *consumed)
{
    if (!consumed)
        return SV_INVALID;
    *consumed = 0;
    if (!out || (available && !data))
        return SV_INVALID;
    if (!available)
        return SV_WAITING;
    const unsigned char *b = data;
    SvSpellUpdate u = {0};
    size_t at;
    if (b[0] == 48) {
        if (available < 20)
            return SV_WAITING;
        u.kind = SV_SPELL_METADATA_LINE;
        for (unsigned i = 0; i < 3; ++i)
            u.powers[i] = get32(b + 1 + 4 * i);
        u.realm = get16(b + 13);
        u.book = get16(b + 15);
        u.line = get16(b + 17);
        if (u.realm >= SV_SPELL_REALMS || u.book >= SV_SPELL_BOOKS || u.line >= SV_SPELL_LINES)
            return SV_DECODE_ERROR;
        size_t length = available - 19;
        if (length > SV_SPELL_LINE_BYTES)
            length = SV_SPELL_LINE_BYTES;
        const unsigned char *end = memchr(b + 19, 0, length);
        if (!end)
            return length == SV_SPELL_LINE_BYTES ? SV_DECODE_ERROR : SV_WAITING;
        at = (size_t)(end - b) + 1;
        memcpy(u.text, b + 19, at - 19);
    } else if (b[0] == 139) {
        if (available < 17)
            return SV_WAITING;
        u.kind = SV_SPELL_METADATA_POWERS;
        for (unsigned i = 0; i < 4; ++i)
            u.powers[i] = get32(b + 1 + 4 * i);
        at = 17;
    } else if (b[0] == 173) {
        if (available < 9)
            return SV_WAITING;
        u.kind = SV_SPELL_METADATA_TECHNIQUES;
        u.melee = get32(b + 1);
        u.ranged = get32(b + 5);
        at = 9;
    } else
        return SV_INVALID;
    *out = u;
    *consumed = at;
    return SV_OK;
}
