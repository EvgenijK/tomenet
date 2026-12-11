#ifndef SV_INPUT_SPELLS_H
#define SV_INPUT_SPELLS_H
#include "input/item-selector.h"
#include "input/skills.h"
#include "lua/gameplay.h"
#include "session/skills.h"
#include "session/spells.h"
enum {
    SV_SPELL_ROWS = 160,
    SV_SPELL_NAME = 160,
    SV_SPELL_DETAIL = 2048,
    SV_SPELL_CHAT_CHUNKS = 80,
    SV_SPELL_CHAT_BYTES = 256
};
typedef enum {
    SV_SPELL_FLOW_NONE,
    SV_SPELL_FLOW_GENERIC,
    SV_SPELL_FLOW_SCHOOL,
    SV_SPELL_FLOW_BROWSE,
    SV_SPELL_FLOW_LEGACY,
    SV_SPELL_FLOW_GHOST,
    SV_SPELL_FLOW_MIMIC,
    SV_SPELL_FLOW_STANCE,
    SV_SPELL_FLOW_MELEE,
    SV_SPELL_FLOW_RANGED,
    SV_SPELL_FLOW_RUNE,
    SV_SPELL_FLOW_BREATH,
    SV_SPELL_FLOW_BREATH_PREFERENCE,
    SV_SPELL_FLOW_TRAP,
    SV_SPELL_FLOW_MYCORRHIZA
} SvSpellFlow;
typedef enum {
    SV_SPELL_CLOSED,
    SV_SPELL_LIST,
    SV_SPELL_TEXT,
    SV_SPELL_ITEM,
    SV_SPELL_DIRECTION,
    SV_SPELL_CONFIRM,
    SV_SPELL_READY
} SvSpellStage;
typedef struct {
    int id, level, cost, fail;
    bool available, metrics_available;
    unsigned char key;
    char name[SV_SPELL_NAME], schools[256], detail[SV_SPELL_DETAIL], info[512];
} SvSpellRow;
typedef struct {
    uint64_t generation, revision, sequence;
    SvSpellFlow flow;
    SvSpellStage stage;
    bool list_visible, browse, cancelled, store_examine;
    bool searching_name, choose_only, fixed_book;
    int selected, row_count, step, book_slot, pane;
    char title[160], prompt[256], notice[256], detail[SV_SPELL_DETAIL];
    char book_name[SV_ITEM_NAME];
    SvLuaGameRune rune; /* Typed production rules and composition, not rendered text. */
    char text[SV_TEXT_CAPACITY + 1];
    size_t cursor, anchor;
    SvSpellRow rows[SV_SPELL_ROWS];
} SvSpellView;
typedef struct {
    bool ghost, server_reply;
    unsigned char mkey;
    int16_t book, spell, item, aux;
    signed char dir;
} SvSpellCommand;
typedef struct {
    uint64_t generation, player_revision;
    const SvSkills *skills;
    const SvItems *items;
    const SvSpells *spells;
    SvLuaRuntime *lua;
    int version[6], trait;
    bool ghost, safe_macros, show_lists, other_query, limit_spells, macro_active;
    /* Return numeric r_info race code or -1. Input is exact game-encoded name. */
    int (*form_by_name)(void *, const char *);
    void *form_context;
    /* Chat transport is supplied by app; never invoked from rendering. */
    SvResult (*chat)(void *, const char *);
    void *chat_context;
} SvSpellContext;
typedef struct {
    int slot, container;
    uint64_t revision, bag_generation;
} SvSpellItemIdentity;
typedef struct {
    SvSpellView view;
    SvTextField editor;
    SvItemSelectPolicy item_policy;
    SvSpellCommand command;
    int skill_id, skill_mkey, skill_tval, selected_id, item_phase, text_kind;
    int limit, extra_kind, pending_spell;
    uint32_t skill_flags, rune, rune_previous[4];
    uint64_t choice_sequence, skill_revision, item_revision, model_revision, items_revision, lua_revision,
        player_revision;
    bool macro, flush_macro, command_pending, described, name_lookup, supplied_book;
    SvItem book_copy;
    const SvLuaRuntime *lua_owner;
    char chat_lines[SV_SPELL_CHAT_CHUNKS][SV_SPELL_CHAT_BYTES];
    SvSpellItemIdentity selected_items[2];
    size_t selected_item_count;
    size_t chat_count, chat_at;
} SvSpellsInput;
void sv_spells_input_reset(SvSpellsInput *);
SvResult sv_spells_input_open(SvSpellsInput *, const SvSpellContext *, const SvSkillChoice *, bool macro);
SvResult sv_spells_input_use(SvSpellsInput *, const SvSpellContext *, int skill_id, int slot, bool macro);
SvResult sv_spells_input_use_trap(SvSpellsInput *, const SvSpellContext *, int slot, bool macro);
SvResult sv_spells_input_choose(SvSpellsInput *, const SvSpellContext *, int book_slot, bool macro);
SvResult sv_spells_input_ghost(SvSpellsInput *, const SvSpellContext *, bool macro);
SvResult sv_spells_input_browse(SvSpellsInput *, const SvSpellContext *, int slot);
bool sv_spells_input_choosing_book(const SvSpellsInput *);
SvResult sv_spells_input_book_pick(SvSpellsInput *, const SvSpellContext *, int slot);
SvResult sv_spells_input_browse_book(SvSpellsInput *, const SvSpellContext *, int slot, const SvItem *);
const SvItem *sv_spells_input_book(const SvSpellsInput *, int slot);
SvResult sv_spells_input_flush_chat(SvSpellsInput *, const SvSpellContext *);
void sv_spells_input_sync(SvSpellsInput *, const SvSpellContext *);
SvResult sv_spells_input_key(SvSpellsInput *, const SvSpellContext *, unsigned char);
SvResult sv_spells_input_pick(SvSpellsInput *, const SvSpellContext *, int row, bool describe);
void sv_spells_input_move(SvSpellsInput *, int delta);
void sv_spells_input_text(SvSpellsInput *, const char *utf8);
SvResult sv_spells_input_edit(SvSpellsInput *, const SvSpellContext *, SvEditKey);
bool sv_spells_input_item_eligible(const SvSpellsInput *, const SvSpellContext *, int slot);
SvResult sv_spells_input_item(SvSpellsInput *, const SvSpellContext *, int slot, bool cancelled);
SvResult sv_spells_input_direction(SvSpellsInput *, const SvSpellContext *, int dir, bool cancelled);
SvResult sv_spells_input_confirm(SvSpellsInput *, const SvSpellContext *, bool answer);
SvResult sv_spells_input_cancel(SvSpellsInput *, const SvSpellContext *);
const SvSpellCommand *sv_spells_input_command(const SvSpellsInput *);
void sv_spells_input_sent(SvSpellsInput *);
SvOutput sv_spell_command_encode(const SvSpellCommand *, void *output, size_t capacity);
#endif
