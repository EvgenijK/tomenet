#ifndef SV_INPUT_SKILLS_H
#define SV_INPUT_SKILLS_H
#include "session/skills.h"
#include "input/text-field.h"

typedef enum { SV_SKILLS_CLOSED, SV_SKILLS_TREE, SV_SKILLS_ABILITIES } SvSkillsSurface;
typedef enum { SV_SKILLS_PROMPT_NONE, SV_SKILLS_PROMPT_SEARCH,
               SV_SKILLS_PROMPT_LINE, SV_SKILLS_PROMPT_ABILITY } SvSkillsPrompt;
typedef struct { int id, depth; } SvSkillRow;
/* Local command identities live only in the Abilities projection, never in the
 * server skill model or its mkey namespace. */
enum { SV_ABILITY_OPEN_MIND=SV_SKILL_COUNT, SV_ABILITY_CLOAK,
       SV_ABILITY_CAPACITY };
const char *sv_skills_local_ability_name(int id);
typedef enum { SV_SKILL_CHOICE_NONE, SV_SKILL_CHOICE_SELECTED, SV_SKILL_CHOICE_CANCELLED,
               SV_SKILL_CHOICE_LOCAL } SvSkillChoiceKind;
typedef struct {
    SvSkillChoiceKind kind;
    uint64_t generation, sequence;
    int id;
    int32_t mkey;
} SvSkillChoice;
/* SELECTED remains valid only for the same generation, learned metadata/state
 * and exact ID/mkey. Live expiration becomes NONE without advancing sequence;
 * callers must not substitute a different ID. Named lookup may select mkey 0. */
typedef struct {
    uint64_t generation, revision;
    SvSkillsSurface surface;
    SvSkillsPrompt prompt;
    SvSkillRow rows[SV_SKILL_COUNT];
    int row_count, selected, top, visible_rows;
    int ability_ids[SV_ABILITY_CAPACITY], ability_count, page;
    bool list_visible, show_unavailable;
    int chosen_id; /* Last successful learned identity, including duplicate mkeys. */
    SvSkillChoice choice;
    char text[81], hint[160];
    size_t cursor, anchor;
} SvSkillsView;
typedef struct { int id; bool dev, raise; } SvSkillCommand;
typedef struct {
    SvSkillsView view;
    SvTextField editor;
    uint64_t seen[SV_SKILL_COUNT];
    uint64_t projection_revision;
    bool projection_valid, projection_dirty;
    bool development[SV_SKILL_COUNT], dirty[SV_SKILL_COUNT];
    bool hide_unusable, visibility_override, safe_macros, macro_prompt, flush_macro, manual_scroll;
    bool chosen;
    int chosen_id;
    SvSkillCommand commands[SV_SKILL_COUNT];
    size_t command_at, command_count;
} SvSkillsInput;
void sv_skills_input_reset(SvSkillsInput *);
void sv_skills_input_sync(SvSkillsInput *, const SvSkills *, bool hide_unusable);
void sv_skills_input_open(SvSkillsInput *, const SvSkills *, uint64_t generation,
                          bool abilities, bool show_lists, bool hide_unusable);
SvResult sv_skills_input_key(SvSkillsInput *, const SvSkills *, unsigned char, bool macro);
SvResult sv_skills_input_pick(SvSkillsInput *, const SvSkills *, int id, bool choose);
SvResult sv_skills_input_text(SvSkillsInput *, const char *utf8);
SvResult sv_skills_input_edit(SvSkillsInput *, const SvSkills *, SvEditKey);
void sv_skills_input_prompt(SvSkillsInput *, SvSkillsPrompt, bool macro);
void sv_skills_input_page_rows(SvSkillsInput *, int rows);
/* Local display override, reset to the effective preference on each open. */
void sv_skills_input_toggle_unavailable(SvSkillsInput *, const SvSkills *);
#endif
