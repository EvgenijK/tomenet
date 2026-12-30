#ifndef SV_PROTOCOL_OVERVIEW_H
#define SV_PROTOCOL_OVERVIEW_H
#include "protocol/map-update.h"
#include "session/overview.h"
bool sv_overview_packet_supported(unsigned char type);
/* One complete packet. WAITING/error leave update and consumed untouched. */
SvResult sv_overview_decode(const int version[6],const SvMapDecodeConfig *,
    const void *,size_t,SvOverviewUpdate *,size_t *consumed);
#endif
