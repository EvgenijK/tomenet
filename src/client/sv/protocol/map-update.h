#ifndef SV_PROTOCOL_MAP_UPDATE_H
#define SV_PROTOCOL_MAP_UPDATE_H
#include "session/map-update.h"
#include "result.h"
typedef struct {
    unsigned graphics, char_transfer_bytes;
    int rows;
    uint32_t solid_glyph;
} SvMapDecodeConfig;
bool sv_map_decode_config_valid(const SvMapDecodeConfig *);
bool sv_map_packet_supported(unsigned char type);
/* Exactly one complete frame. WAITING/error leave out and consumed untouched. */
SvResult sv_map_decode(const int version[6], const SvMapDecodeConfig *,
    const void *, size_t, SvMapUpdate *, size_t *consumed);
#endif
