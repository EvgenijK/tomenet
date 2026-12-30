#ifndef SV_PROTOCOL_SKILLS_UPDATE_H
#define SV_PROTOCOL_SKILLS_UPDATE_H
#include "session/skills.h"
bool sv_skill_packet_supported(unsigned char type);
SvResult sv_skill_packet_decode(const int version[6], const void *, size_t,
    SvSkillUpdate *, size_t *consumed);
#endif
