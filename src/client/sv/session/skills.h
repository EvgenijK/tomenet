#ifndef SV_SESSION_SKILLS_H
#define SV_SESSION_SKILLS_H
#include "result.h"
#include <stdbool.h>
#include <stdint.h>

enum { SV_SKILL_COUNT = 128, SV_SKILL_TEXT = 256, SV_SKILL_STEP = 1000,
       SV_SKILL_MAX = 50000 };
typedef struct {
    uint64_t revision;
    bool metadata_available, state_available, dev;
    int16_t father, order;
    int32_t value, mod, mkey;
    uint32_t static_flags;
    uint8_t flags, tval;
    char name[SV_SKILL_TEXT], desc[SV_SKILL_TEXT], action_desc[SV_SKILL_TEXT];
} SvSkill;
typedef struct {
    bool available;
    int16_t raw[12];
    int16_t melee, ranged, saving, stealth, perception, searching, disarming, device;
    int16_t blows, extra_blows, firing, spells, infra;
    bool infra_boosted, infra_maxed;
} SvSkillAggregates;
typedef enum { SV_SKILL_METADATA, SV_SKILL_STATE, SV_SKILL_POINTS,
               SV_SKILL_AGGREGATES } SvSkillUpdateKind;
typedef struct {
    SvSkillUpdateKind kind;
    int id;
    SvSkill skill;
    int32_t points;
    int32_t development; /* -1 preserves local folding on modern servers. */
    bool preserve_development;
    SvSkillAggregates aggregates;
} SvSkillUpdate;
typedef struct SvSkills SvSkills;
SvSkills *sv_skills_create(void);
void sv_skills_destroy(SvSkills *);
SvResult sv_skills_apply(SvSkills *, const SvSkillUpdate *);
/* Borrowed rows expire on update or session close; copy to retain a frame. */
const SvSkill *sv_skills_get(const SvSkills *, int id);
bool sv_skills_copy(const SvSkills *, int id, SvSkill *);
uint64_t sv_skills_revision(const SvSkills *);
int32_t sv_skills_points(const SvSkills *);
bool sv_skills_points_available(const SvSkills *);
SvSkillAggregates sv_skills_aggregates(const SvSkills *);
/* Model-only folding. index -1 changes all rows; no transport side effects. */
SvResult sv_skills_set_development(SvSkills *, int id, bool dev);
#endif
