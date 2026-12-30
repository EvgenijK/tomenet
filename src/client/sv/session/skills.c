#include "session/skills.h"
#include <stdlib.h>
#include <string.h>

struct SvSkills {
    SvSkill entries[SV_SKILL_COUNT];
    uint64_t revision;
    int32_t points;
    bool points_available;
    SvSkillAggregates aggregates;
};
SvSkills *sv_skills_create(void) { return calloc(1, sizeof(SvSkills)); }
void sv_skills_destroy(SvSkills *skills) { free(skills); }
const SvSkill *sv_skills_get(const SvSkills *skills, int id)
{ return skills && id >= 0 && id < SV_SKILL_COUNT ? &skills->entries[id] : NULL; }
bool sv_skills_copy(const SvSkills *skills, int id, SvSkill *out)
{
    const SvSkill *skill = sv_skills_get(skills, id);
    if (!skill || !out) return false;
    *out = *skill;
    return true;
}
uint64_t sv_skills_revision(const SvSkills *skills) { return skills ? skills->revision : 0; }
int32_t sv_skills_points(const SvSkills *skills) { return skills ? skills->points : 0; }
bool sv_skills_points_available(const SvSkills *skills) { return skills && skills->points_available; }
SvSkillAggregates sv_skills_aggregates(const SvSkills *skills)
{ return skills ? skills->aggregates : (SvSkillAggregates){0}; }

static bool hierarchy_valid(const SvSkills *skills, int id, int father)
{
    if (father < -1 || father >= SV_SKILL_COUNT) return false;
    for (unsigned depth = 0; father != -1; ++depth) {
        if (father == id || depth == SV_SKILL_COUNT) return false;
        const SvSkill *parent = &skills->entries[father];
        if (!parent->metadata_available) return true;
        father = parent->father;
    }
    return true;
}
SvResult sv_skills_apply(SvSkills *skills, const SvSkillUpdate *update)
{
    if (!skills || !update) return SV_INVALID;
    if (skills->revision == UINT64_MAX) return SV_EVENT_OVERFLOW;
    SvSkill next = {0};
    if (update->kind == SV_SKILL_METADATA || update->kind == SV_SKILL_STATE) {
        if (update->id < 0 || update->id >= SV_SKILL_COUNT) return SV_DECODE_ERROR;
        next = skills->entries[update->id];
        if (update->kind == SV_SKILL_METADATA) {
            const SvSkill *metadata = &update->skill;
            if (!memchr(metadata->name, 0, sizeof(metadata->name)) ||
                !memchr(metadata->desc, 0, sizeof(metadata->desc)) ||
                !memchr(metadata->action_desc, 0, sizeof(metadata->action_desc)) ||
                !hierarchy_valid(skills, update->id, metadata->father)) return SV_DECODE_ERROR;
            next.father = metadata->father;
            next.order = metadata->order;
            next.mkey = metadata->mkey;
            next.static_flags = metadata->static_flags;
            next.tval = metadata->tval;
            memcpy(next.name, metadata->name, sizeof(next.name));
            memcpy(next.desc, metadata->desc, sizeof(next.desc));
            memcpy(next.action_desc, metadata->action_desc, sizeof(next.action_desc));
            next.metadata_available = true;
        } else {
            next.value = update->skill.value;
            next.mod = update->skill.mod;
            next.mkey = update->skill.mkey;
            next.flags = update->skill.flags;
            if (!update->preserve_development) next.dev = update->development != 0;
            next.state_available = true;
        }
        next.revision = skills->revision + 1;
        skills->entries[update->id] = next;
    } else if (update->kind == SV_SKILL_POINTS) {
        skills->points = update->points;
        skills->points_available = true;
    } else if (update->kind == SV_SKILL_AGGREGATES) {
        skills->aggregates = update->aggregates;
        skills->aggregates.available = true;
    } else return SV_INVALID;
    ++skills->revision;
    return SV_OK;
}
SvResult sv_skills_set_development(SvSkills *skills, int id, bool dev)
{
    if (!skills || id < -1 || id >= SV_SKILL_COUNT) return SV_INVALID;
    if (skills->revision == UINT64_MAX) return SV_EVENT_OVERFLOW;
    ++skills->revision;
    int first = id == -1 ? 0 : id, end = id == -1 ? SV_SKILL_COUNT : id + 1;
    for (int i = first; i < end; ++i) {
        skills->entries[i].dev = dev;
        skills->entries[i].revision = skills->revision;
    }
    return SV_OK;
}
