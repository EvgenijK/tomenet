#include "protocol/skills-update.h"
#include <string.h>

enum { SKILLS = 57, SKILL_MOD = 65, SKILL_INIT = 154, SKILL_PTS = 160 };
static uint16_t get16(const unsigned char *p)
{ return (uint16_t)((uint16_t)p[0] << 8 | p[1]); }
static uint32_t get32(const unsigned char *p)
{ return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int compare(const int version[6], const int threshold[6])
{
    for (unsigned i = 0; i < 6; ++i)
        if (version[i] != threshold[i]) return version[i] > threshold[i] ? 1 : -1;
    return 0;
}
bool sv_skill_packet_supported(unsigned char type)
{ return type == SKILLS || type == SKILL_MOD || type == SKILL_INIT || type == SKILL_PTS; }
static SvResult text(const unsigned char *bytes, size_t available, size_t *at, char out[SV_SKILL_TEXT])
{
    size_t count = available - *at;
    if (count > SV_SKILL_TEXT) count = SV_SKILL_TEXT;
    const unsigned char *end = memchr(bytes + *at, 0, count);
    if (!end) return count == SV_SKILL_TEXT ? SV_DECODE_ERROR : SV_WAITING;
    size_t length = (size_t)(end - (bytes + *at));
    memcpy(out, bytes + *at, length);
    *at += length + 1;
    return SV_OK;
}
SvResult sv_skill_packet_decode(const int version[6], const void *data, size_t available,
    SvSkillUpdate *out, size_t *consumed)
{
    if (!consumed) return SV_INVALID;
    *consumed = 0;
    if (!version || !out || (available && !data)) return SV_INVALID;
    if (!available) return SV_WAITING;
    const unsigned char *bytes = data;
    SvSkillUpdate next = {0};
    size_t at = 1;
    switch (bytes[0]) {
    case SKILL_INIT: {
        if (available < 14) return SV_WAITING;
        next.kind = SV_SKILL_METADATA;
        next.id = get16(bytes + 1);
        next.skill.father = (int16_t)get16(bytes + 3);
        next.skill.order = (int16_t)get16(bytes + 5);
        next.skill.mkey = (int16_t)get16(bytes + 7);
        next.skill.static_flags = get32(bytes + 9);
        next.skill.tval = bytes[13];
        at = 14;
        SvResult result = text(bytes, available, &at, next.skill.name);
        if (result != SV_OK) return result;
        result = text(bytes, available, &at, next.skill.desc);
        if (result != SV_OK) return result;
        result = text(bytes, available, &at, next.skill.action_desc);
        if (result != SV_OK) return result;
        if (next.skill.father < -1 || next.skill.father >= SV_SKILL_COUNT ||
            next.skill.father == next.id) return SV_DECODE_ERROR;
        break;
    }
    case SKILL_MOD: {
        const int compact[6] = {4,4,4,1,0,0}, keep[6] = {4,4,6,2,0,0};
        bool modern = compare(version, compact) > 0;
        at = modern ? 22 : 29;
        if (available < at) return SV_WAITING;
        next.kind = SV_SKILL_STATE;
        next.id = (int32_t)get32(bytes + 1);
        next.skill.value = (int32_t)get32(bytes + 5);
        next.skill.mod = (int32_t)get32(bytes + 9);
        next.development = (int32_t)get32(bytes + 13);
        next.preserve_development = compare(version, keep) > 0 &&
            next.development != 0 && next.development != 1;
        if (modern) {
            next.skill.flags = bytes[17];
            next.skill.mkey = (int32_t)get32(bytes + 18);
        } else {
            next.skill.flags = (get32(bytes + 17) ? 1 : 0) | (get32(bytes + 25) ? 4 : 0);
            next.skill.mkey = (int32_t)get32(bytes + 21);
        }
        break;
    }
    case SKILL_PTS:
        if (available < 5) return SV_WAITING;
        next.kind = SV_SKILL_POINTS;
        next.points = (int32_t)get32(bytes + 1);
        at = 5;
        break;
    case SKILLS: {
        if (available < 25) return SV_WAITING;
        next.kind = SV_SKILL_AGGREGATES;
        SvSkillAggregates *a = &next.aggregates;
        for (unsigned i = 0; i < 12; ++i) a->raw[i] = (int16_t)get16(bytes + 1 + i * 2);
        a->melee = a->raw[0]; a->ranged = a->raw[1]; a->saving = a->raw[2];
        a->stealth = a->raw[3]; a->perception = a->raw[4]; a->searching = a->raw[5];
        a->disarming = a->raw[6]; a->device = a->raw[7];
        a->blows = a->raw[8] & 0x1f; a->extra_blows = (a->raw[8] & 0xe0) >> 5;
        a->firing = a->raw[9]; a->spells = a->raw[10];
        const int packed[6] = {4,7,3,1,0,0};
        bool modern = compare(version, packed) >= 0;
        a->infra = modern ? a->raw[11] & 0x3f : a->raw[11];
        a->infra_boosted = modern && (a->raw[11] & 0x80);
        a->infra_maxed = modern && (a->raw[11] & 0x40);
        a->available = true;
        at = 25;
        break;
    }
    default: return SV_INVALID;
    }
    if ((next.kind == SV_SKILL_METADATA || next.kind == SV_SKILL_STATE) &&
        (next.id < 0 || next.id >= SV_SKILL_COUNT)) return SV_DECODE_ERROR;
    *out = next;
    *consumed = at;
    return SV_OK;
}
