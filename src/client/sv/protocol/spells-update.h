#ifndef SV_PROTOCOL_SPELLS_UPDATE_H
#define SV_PROTOCOL_SPELLS_UPDATE_H
#include "session/spells.h"
bool sv_spell_packet_supported(unsigned char type);
SvResult sv_spell_packet_decode(const void *, size_t available, SvSpellUpdate *, size_t *consumed);
#endif
