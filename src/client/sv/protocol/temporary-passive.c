#include "protocol/temporary-passive.h"
#include "protocol/startup-prefix.h"
#define CLIENT_SIDE
#include "../../../common/defines.h"
#include "../../../common/pack.h"
#include <string.h>

static int compare(const int version[6], const int threshold[6])
{
    for (unsigned i = 0; i < 6; ++i)
        if (version[i] != threshold[i]) return version[i] > threshold[i] ? 1 : -1;
    return 0;
}

/* Includes the terminator in the bounded wire field, just like Packet_scanf. */
static SvResult text(const unsigned char *bytes, size_t available, size_t *at,
                     size_t limit, char *out)
{
    if (*at > available) return SV_WAITING;
    size_t count = available - *at;
    if (count > limit) count = limit;
    const unsigned char *end = memchr(bytes + *at, 0, count);
    if (!end) return count == limit ? SV_DECODE_ERROR : SV_WAITING;
    size_t length = (size_t)(end - bytes) - *at + 1;
    if (out) memcpy(out, bytes + *at, length);
    *at += length;
    return SV_OK;
}

bool sv_temporary_passive_supports(unsigned char type)
{
    switch (type) {
    case PKT_SPELL_INFO: case PKT_FLOOR: case PKT_TARGET_INFO: case PKT_SOUND:
    case PKT_ITEM_NEWEST: case PKT_BEEP: case PKT_PARTY_STATS:
    case PKT_INVEN_WIDE: case PKT_ACCOUNT_INFO: case PKT_WARNING_BEEP:
    case PKT_MUSIC_VOL: case PKT_WHATS_UNDER_YOUR_FEET: case PKT_EQUIP_WIDE:
    case PKT_ITEM_NEWEST_2ND: case PKT_MACRO_FAILURE:
        return true;
    default: return false;
    }
}

SvResult sv_temporary_passive_decode(const int version[6], const void *data,
    size_t available, SvTemporaryUpdate *update, size_t *consumed)
{
    if (!consumed) return SV_INVALID;
    *consumed = 0;
    if (!version || !update || (available && !data)) return SV_INVALID;
    if (!available) return SV_WAITING;
    const unsigned char *bytes = data;
    if (!sv_temporary_passive_supports(bytes[0])) return SV_INVALID;
    SvTemporaryUpdate result = {0};
    size_t at = 1;
    SvResult status = SV_OK;
#define NEED(n) do { if ((n) > available - at) return SV_WAITING; } while (0)
    switch (bytes[0]) {
    case PKT_SPELL_INFO: case PKT_SOUND: case PKT_INVEN_WIDE:
    case PKT_MUSIC_VOL: case PKT_EQUIP_WIDE: {
        /* The same frame reader is used before and after live activation. */
        SvStartupPrefixConfig config = {0};
        memcpy(config.version, version, sizeof(config.version));
        status = sv_startup_prefix_decode(&config, data, available, &at);
        if (status != SV_OK) return status;
        break;
    }
    case PKT_FLOOR: NEED(1); ++at; break; /* Legacy ignores this value too. */
    case PKT_ITEM_NEWEST: {
        const int wide[6] = {4,8,1,1,0,0};
        size_t size = compare(version, wide) < 0 ? 1u : 4u;
        NEED(size); at += size; break;
    }
    case PKT_ITEM_NEWEST_2ND: NEED(4); at += 4; break;
    case PKT_TARGET_INFO: {
        const int wide[6] = {4,9,0,1,0,0};
        NEED(2); at += 2;
        status = text(bytes, available, &at,
            compare(version, wide) >= 0 ? MSG_LEN : MAX_CHARS, result.text);
        result.kind = SV_TEMP_TEXT;
        break;
    }
    case PKT_WHATS_UNDER_YOUR_FEET: {
        const int wide[6] = {4,7,4,1,0,0};
        NEED(3); at += 3;
        status = text(bytes, available, &at,
            compare(version, wide) >= 0 ? ONAME_LEN : MAX_CHARS, result.text);
        result.kind = SV_TEMP_TEXT;
        /* Display only: item automation belongs to the later inventory owner. */
        break;
    }
    case PKT_PARTY_STATS:
        NEED(8); at += 8;
        status = text(bytes, available, &at, MAX_CHARS, NULL);
        if (status != SV_OK) return status;
        NEED(20); at += 20;
        break;
    case PKT_ACCOUNT_INFO: {
        NEED(2);
        uint16_t value = (uint16_t)((unsigned)bytes[at] << 8 | bytes[at + 1]);
        result.value = value >= 0x8000u ? (int32_t)value - 0x10000 : value;
        result.kind = SV_TEMP_ACCOUNT;
        at += 2; break;
    }
    case PKT_BEEP: result.kind = SV_TEMP_PAGE; break;
    case PKT_WARNING_BEEP: result.kind = SV_TEMP_WARNING; break;
    case PKT_MACRO_FAILURE: result.kind = SV_TEMP_MACRO_FAILURE; break;
    default: return SV_INVALID;
    }
#undef NEED
    if (status != SV_OK) return status;
    *update = result;
    *consumed = at;
    return SV_OK;
}
