#ifndef SV_PROTOCOL_ITEMS_H
#define SV_PROTOCOL_ITEMS_H
#include "session/items.h"
bool sv_item_packet_supported(unsigned char type);
bool sv_item_bags_supported(const int version[6]);
SvResult sv_item_packet_decode(const int version[6], const void *, size_t,
    SvItemUpdate *, size_t *consumed);
#endif
