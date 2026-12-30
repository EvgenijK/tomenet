#include "input/spells.h"
#include "lua/gameplay.h"
#include "spells-tables.inc"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum {
    HARDCODE = 0x08000000U,
    REALM_SPELL = 0x10000000U,
    USE_ITEM = 0x40000000U,
    USE_DIRECTION = 0x80000000U
};
enum { TEXT_NAME = 1, TEXT_FORM, TEXT_IMMUNITY, TEXT_BREATH, TEXT_LIMIT };
enum {
    ITEM_GENERIC = 1,
    ITEM_LEGACY_BOOK,
    ITEM_SCHOOL_BOOK,
    ITEM_SCHOOL_EXTRA,
    ITEM_TRAP_KIT,
    ITEM_TRAP_LOAD,
    ITEM_MUSHROOM,
    ITEM_BROWSE_BOOK
};
static const char *const melee_names[16] = {"Sprint",     "Taunt",        "Throw Dirt",    "Bash",
                                            "Distract",   "Apply Poison", "Track Animals", "Perceive Noise",
                                            "Flash Bomb", "Steam Blast",  "Spin",          "Assassinate",
                                            "Berserk",    "Jump",         "Shadow Jump",   "Shadow Run"};
static const char *const ranged_names[16] = {"Flare Missile",
                                             "Precision Shot",
                                             "Craft Ammunition",
                                             "Double Shot",
                                             "Barrage",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX",
                                             "XXX"};
static const char *const breath_names[13] = {"Check",  "None",   "Lightning",     "Frost",   "Fire",
                                             "Acid",   "Poison", "Confusion",     "Inertia", "Sound",
                                             "Shards", "Chaos",  "Disenchantment"};
static const char *const immunity_names[8] = {"Check", "None", "Electricity", "Cold",
                                              "Fire",  "Acid", "Poison",      "Water"};
static void copy(char *out, size_t capacity, const char *in)
{
    if (capacity)
        snprintf(out, capacity, "%s", in ? in : "");
}
static bool after(const int v[6], const int threshold[6])
{
    for (int i = 0; i < 6; ++i)
        if (v[i] != threshold[i])
            return v[i] > threshold[i];
    return false;
}
static void touch(SvSpellsInput *s)
{
    ++s->view.revision;
}
static void note(SvSpellsInput *s, const char *message)
{
    copy(s->view.notice, sizeof(s->view.notice), message);
    touch(s);
}
static SvResult close_flow(SvSpellsInput *s, const SvSpellContext *c, bool cancelled)
{
    s->view.stage = SV_SPELL_CLOSED;
    s->view.searching_name = false;
    s->view.cancelled = cancelled;
    s->command_pending = false;
    if (cancelled && s->macro && c->safe_macros &&
        (s->view.flow == SV_SPELL_FLOW_TRAP || s->view.flow == SV_SPELL_FLOW_MYCORRHIZA ||
         s->view.flow == SV_SPELL_FLOW_SCHOOL))
        s->flush_macro = true;
    touch(s);
    return SV_OK;
}
/* bell() marks abort_prompt only during an active macro. The mimic selector
 * alone captures safe_input and aborts that failed choice; immunity and other
 * selectors retain their own retry/cancel rules. A server MACRO_FAILURE only
 * flushes the active tail, so later manual failures must not inherit it. */
static SvResult invalid_choice(SvSpellsInput *s, const SvSpellContext *c, const char *message)
{
    note(s, message);
    if (s->view.flow == SV_SPELL_FLOW_MIMIC && s->view.step == 0 && s->macro && c->safe_macros &&
        c->macro_active) {
        s->flush_macro = true;
        return close_flow(s, c, true);
    }
    return SV_RECOVERED;
}
/* Resource/rule availability is local to this interaction. Propagating it as
 * a protocol failure would disconnect an otherwise healthy session after a
 * completed item/direction child. No command or chat suffix survives it. */
static SvResult unavailable(SvSpellsInput *s, const SvSpellContext *c)
{
    note(s, "Spell rules or callbacks are unavailable.");
    s->chat_at = s->chat_count = 0;
    return close_flow(s, c, true);
}
void sv_spells_input_reset(SvSpellsInput *s)
{
    if (s) {
        memset(s, 0, sizeof(*s));
        s->skill_id = -1;
        s->view.book_slot = -1;
    }
}
static void begin(SvSpellsInput *s, const SvSpellContext *c, SvSpellFlow flow, bool macro)
{
    uint64_t revision = s->view.revision, sequence = s->view.sequence;
    sv_spells_input_reset(s);
    s->view.revision = revision + 1;
    s->view.sequence = sequence + 1;
    s->view.flow = flow;
    s->view.generation = c->generation;
    s->lua_owner = c->lua;
    s->lua_revision = c->lua ? sv_lua_revision(c->lua) : 0;
    s->view.list_visible = c->show_lists;
    s->macro = macro;
    s->model_revision = sv_spells_revision(c->spells);
    s->items_revision = sv_items_revision(c->items);
    s->player_revision = c->player_revision;
    s->command.item = 0;
    s->command.dir = 0;
}
static bool current(const SvSpellsInput *s, const SvSpellContext *c)
{
    if (!s || !c || s->view.generation != c->generation)
        return false;
    if ((s->view.flow == SV_SPELL_FLOW_SCHOOL || s->view.flow == SV_SPELL_FLOW_BROWSE ||
         s->view.flow == SV_SPELL_FLOW_RUNE || s->view.flow == SV_SPELL_FLOW_MIMIC) &&
        (c->lua != s->lua_owner || (s->lua_revision && (!c->lua || !sv_lua_ready(c->lua) ||
                                                        sv_lua_revision(c->lua) != s->lua_revision))))
        return false;
    for (size_t n = 0; n < s->selected_item_count; ++n) {
        const SvSpellItemIdentity *identity = &s->selected_items[n];
        const SvItem *item = sv_items_find(c->items, identity->slot);
        if (!item || !item->available || item->revision != identity->revision ||
            (identity->container >= 0 &&
             sv_items_bag_generation(c->items, identity->container) != identity->bag_generation))
            return false;
    }
    if (s->skill_id >= 0) {
        const SvSkill *skill = sv_skills_get(c->skills, s->skill_id);
        if (!skill || !skill->metadata_available || !skill->state_available || !skill->value ||
            skill->mkey != s->skill_mkey || skill->static_flags != s->skill_flags ||
            skill->tval != s->skill_tval)
            return false;
    }
    return true;
}
static bool retain_item(SvSpellsInput *s, const SvSpellContext *c, int slot)
{
    const SvItem *item = sv_items_find(c->items, slot);
    if (!item || !item->available)
        return false;
    size_t index = s->selected_item_count;
    for (size_t n = 0; n < s->selected_item_count; ++n)
        if (s->selected_items[n].slot == slot) {
            index = n;
            break;
        }
    if (index >= 2)
        return false;
    int container = slot >= SV_ITEM_BAG_MULTIPLIER ? slot / SV_ITEM_BAG_MULTIPLIER - 1 : -1;
    s->selected_items[index] = (SvSpellItemIdentity){
        .slot = slot,
        .container = container,
        .revision = item->revision,
        .bag_generation = container >= 0 ? sv_items_bag_generation(c->items, container) : 0};
    if (index == s->selected_item_count)
        ++s->selected_item_count;
    return true;
}
static void list(SvSpellsInput *s, const char *title, const char *prompt)
{
    s->view.stage = SV_SPELL_LIST;
    s->view.searching_name = false;
    s->view.row_count = 0;
    s->view.selected = 0;
    s->view.detail[0] = 0;
    copy(s->view.title, sizeof(s->view.title), title);
    copy(s->view.prompt, sizeof(s->view.prompt), prompt);
    touch(s);
}
static SvSpellRow *row(SvSpellsInput *s, int id, const char *name)
{
    if (s->view.row_count >= SV_SPELL_ROWS)
        return NULL;
    int at = s->view.row_count++;
    SvSpellRow *r = &s->view.rows[at];
    memset(r, 0, sizeof(*r));
    r->id = id;
    r->available = true;
    r->key = at < 26 ? (unsigned char)('a' + at) : 0;
    copy(r->name, sizeof(r->name), name);
    return r;
}
static void selection_detail(SvSpellsInput *s)
{
    if (s->view.selected >= 0 && s->view.selected < s->view.row_count)
        copy(s->view.detail, sizeof(s->view.detail), s->view.rows[s->view.selected].detail);
    else
        s->view.detail[0] = 0;
}
static void editor_view(SvSpellsInput *s)
{
    copy(s->view.text, sizeof(s->view.text), s->editor.bytes);
    s->view.cursor = s->editor.cursor;
    s->view.anchor = s->editor.anchor;
    touch(s);
}
static void edit_begin(SvSpellsInput *s, int kind, const char *prompt, const char *initial, size_t limit)
{
    s->text_kind = kind;
    s->view.searching_name = kind == TEXT_NAME;
    s->view.stage = SV_SPELL_TEXT;
    copy(s->view.prompt, sizeof(s->view.prompt), prompt);
    sv_text_begin(&s->editor, initial, limit, false);
    editor_view(s);
}
static SvResult ready(SvSpellsInput *s, const SvSpellContext *c)
{
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    if (s->view.flow == SV_SPELL_FLOW_MIMIC && s->view.step == 0 && s->selected_id >= 4) {
        unsigned bit = (unsigned)(s->selected_id - 4);
        if (!(sv_spells_powers(c->spells, bit / 32) & (UINT32_C(1) << (bit % 32)))) {
            close_flow(s, c, true);
            return SV_STALE;
        }
    }
    if (s->view.flow == SV_SPELL_FLOW_MELEE || s->view.flow == SV_SPELL_FLOW_RANGED) {
        if (!(sv_spells_techniques(c->spells, s->view.flow == SV_SPELL_FLOW_RANGED) &
              (UINT32_C(1) << (unsigned)s->command.spell))) {
            close_flow(s, c, true);
            return SV_STALE;
        }
    }
    if (s->item_revision && s->view.book_slot >= 0 &&
        (s->view.flow == SV_SPELL_FLOW_SCHOOL || s->view.flow == SV_SPELL_FLOW_TRAP)) {
        const SvItem *book = sv_items_find(c->items, s->view.book_slot);
        if (!book || !book->available || book->revision != s->item_revision) {
            close_flow(s, c, true);
            return SV_STALE;
        }
    }
    s->view.stage = SV_SPELL_READY;
    s->command_pending = true;
    touch(s);
    return SV_OK;
}
static SvResult direction(SvSpellsInput *s, const char *prompt)
{
    s->view.stage = SV_SPELL_DIRECTION;
    copy(s->view.prompt, sizeof(s->view.prompt), prompt);
    touch(s);
    return SV_OK;
}
static bool potion(const SvItems *items, const SvItem *i, int slot)
{
    (void)items;
    (void)slot;
    return i->tval == 71 || i->tval == 72 || i->tval == 77;
}
static bool scroll_rune(const SvItems *items, const SvItem *i, int slot)
{
    (void)items;
    (void)slot;
    return i->tval == 70 || i->tval == 107;
}
static bool device(const SvItems *items, const SvItem *i, int slot)
{
    (void)items;
    (void)slot;
    return i->tval == 55 || i->tval == 65 || i->tval == 66 || i->tval == 47;
}
static bool mushroom(const SvItems *items, const SvItem *i, int slot)
{
    (void)items;
    (void)slot;
    return i->tval == 80 && ((i->sval == 255 && i->is_mushroom) || i->sval == 206 || i->sval <= 99);
}
static SvResult item_begin(SvSpellsInput *s, int phase, int tval, unsigned sources, const char *prompt,
                           const char *empty)
{
    memset(&s->item_policy, 0, sizeof(s->item_policy));
    s->item_policy.bag = -1;
    s->item_phase = phase;
    s->view.stage = SV_SPELL_ITEM;
    s->item_policy.sources = sources;
    s->item_policy.tval = tval;
    s->item_policy.inventory_first = true;
    s->item_policy.name_search = true;
    s->item_policy.show_list = s->view.list_visible;
    s->item_policy.prompt = prompt;
    s->item_policy.empty = empty;
    s->item_policy.unprefer_bag = phase == ITEM_GENERIC || phase == ITEM_SCHOOL_BOOK ||
                                  phase == ITEM_LEGACY_BOOK || phase == ITEM_TRAP_LOAD ||
                                  phase == ITEM_BROWSE_BOOK;
    copy(s->view.prompt, sizeof(s->view.prompt), prompt);
    touch(s);
    return SV_OK;
}
static SvResult school_rows(SvSpellsInput *, const SvSpellContext *);
static SvResult school_after_direction(SvSpellsInput *, const SvSpellContext *);
static SvResult school_after_extra(SvSpellsInput *, const SvSpellContext *);
static SvResult rune_rows(SvSpellsInput *, const SvSpellContext *);
static SvResult special_rows(SvSpellsInput *s, const SvSpellContext *c)
{
    switch (s->view.flow) {
    case SV_SPELL_FLOW_MIMIC:
        list(s, "Mimic powers", "Choose power, @ name, * list, Escape cancel");
        row(s, 0, "Polymorph Self into next known form");
        row(s, 1, "Polymorph Self into next form with fitting extremities");
        row(s, 2, "Polymorph Self into a specific form");
        row(s, 3, "Set preferred immunity");
        for (unsigned g = 0; g < 4; ++g)
            for (unsigned bit = 0; bit < 32; ++bit) {
                if (!(sv_spells_powers(c->spells, g) & (UINT32_C(1) << bit)))
                    continue;
                unsigned index = g * 32 + bit;
                SvSpellRow *r = row(s, (int)index + 4, mimic_powers[index].name);
                SvLuaGameSpell p = {0};
                if (r && c->lua && sv_lua_game_mimic(c->lua, (int)index, &p) == SV_LUA_OK) {
                    copy(r->name, sizeof(r->name), p.name);
                    r->cost = p.cost;
                    r->fail = p.fail;
                    r->level = p.level;
                    r->metrics_available = p.numbers_available;
                }
            }
        break;
    case SV_SPELL_FLOW_STANCE:
        list(s, "Combat stances", "a Balanced, b Defensive, c Offensive, - previous");
        row(s, 0, "Balanced stance");
        row(s, 1, "Defensive stance");
        row(s, 2, "Offensive stance");
        break;
    case SV_SPELL_FLOW_MELEE:
    case SV_SPELL_FLOW_RANGED: {
        bool ranged = s->view.flow == SV_SPELL_FLOW_RANGED;
        list(s, ranged ? "Ranged techniques" : "Melee techniques",
             "Choose technique, @ name, * list, Escape cancel");
        uint32_t mask = sv_spells_techniques(c->spells, ranged);
        for (int bit = 0; bit < 32; ++bit)
            if (mask & (UINT32_C(1) << bit)) {
                char unknown[40];
                snprintf(unknown, sizeof(unknown), "Technique %d —", bit);
                row(s, bit, bit < 16 ? (ranged ? ranged_names[bit] : melee_names[bit]) : unknown);
            }
        if (!s->view.row_count)
            note(s, "No techniques available");
        break;
    }
    case SV_SPELL_FLOW_BREATH_PREFERENCE:
        list(s, "Breath's element", "Choose element, @ name, * list, Escape cancel");
        for (int i = 0; i < (c->trait == 13 ? 13 : 7); ++i)
            row(s, i, breath_names[i]);
        break;
    default:
        return SV_INVALID;
    }
    selection_detail(s);
    return SV_OK;
}
static int realm(int tval)
{
    switch (tval) {
    case 90:
        return 0;
    case 91:
        return 1;
    case 92:
        return 2;
    case 93:
        return 3;
    case 94:
        return 4;
    case 95:
        return 5;
    case 89:
        return 6;
    default:
        return 0;
    }
}
static SvResult legacy_rows(SvSpellsInput *s, const SvSpellContext *c)
{
    int book = s->view.book_slot, which = 7, sval = 0;
    if (s->view.flow != SV_SPELL_FLOW_GHOST) {
        const SvItem *i = sv_items_find(c->items, book);
        if (!i || !i->available)
            return close_flow(s, c, true);
        which = realm(i->tval);
        sval = i->sval;
    }
    list(s, s->view.flow == SV_SPELL_FLOW_GHOST ? "Ghost powers" : "Spells",
         "Lowercase use; uppercase alternate; * list; Escape cancel");
    int count = 0;
    for (int i = 0; i < 9; ++i) {
        const char *line = sv_spells_line(c->spells, (unsigned)which, (unsigned)sval, (unsigned)i);
        if (line && line[0] && !strstr(line, "unknown"))
            ++count;
    }
    for (int i = 0; i < count; ++i)
        row(s, i, sv_spells_line(c->spells, (unsigned)which, (unsigned)sval, (unsigned)i));
    if (!count) {
        note(s, "No usable spells available");
        return close_flow(s, c, true);
    }
    selection_detail(s);
    return SV_OK;
}
static SvResult open_skill(SvSpellsInput *s, const SvSpellContext *c, int skill_id, bool macro)
{
    if (!s || !c)
        return SV_INVALID;
    const SvSkill *skill = sv_skills_get(c->skills, skill_id);
    if (!skill || !skill->metadata_available || !skill->state_available || !skill->value)
        return SV_STALE;
    begin(s, c, SV_SPELL_FLOW_GENERIC, macro);
    s->skill_id = skill_id;
    s->skill_mkey = skill->mkey;
    s->skill_tval = skill->tval;
    s->skill_flags = skill->static_flags;
    s->skill_revision = skill->revision;
    s->command.mkey = (unsigned char)skill->mkey;
    s->command.book = -1;
    if (skill->static_flags & HARDCODE) {
        switch (skill->mkey) {
        case 3:
            s->view.flow = SV_SPELL_FLOW_MIMIC;
            break;
        case 13:
            s->view.flow = SV_SPELL_FLOW_STANCE;
            break;
        case 5:
            s->view.flow = SV_SPELL_FLOW_MELEE;
            break;
        case 6:
            s->view.flow = SV_SPELL_FLOW_RANGED;
            break;
        case 19:
            if (c->trait != 6 && c->trait != 13) {
                note(s, "In your lineage you cannot switch breath elements.");
                return close_flow(s, c, true);
            }
            s->view.flow = SV_SPELL_FLOW_BREATH_PREFERENCE;
            break;
        case 18:
            s->view.flow = SV_SPELL_FLOW_BREATH;
            s->command.book = 0;
            return direction(s, "Breathe in which direction?");
        case 12:
            s->view.flow = SV_SPELL_FLOW_RUNE;
            s->command.dir = -1;
            return rune_rows(s, c);
        case 10:
            s->view.flow = SV_SPELL_FLOW_TRAP;
            return item_begin(s, ITEM_TRAP_KIT, 46, 1 | 4, "Use which trapping kit?",
                              "You have no trapping kits.");
        case 20:
            s->view.flow = SV_SPELL_FLOW_MYCORRHIZA;
            item_begin(s, ITEM_MUSHROOM, 80, 1 | 4, "Use which Mushroom?", "You have no fungus.");
            s->item_policy.filter = mushroom;
            return SV_OK;
        case 21:
            s->view.flow = SV_SPELL_FLOW_MYCORRHIZA;
            s->command.mkey = 20;
            s->command.book = 0;
            s->command.item = -1;
            return ready(s, c);
        default:
            note(s, "You need a more recent client for this ability.");
            return close_flow(s, c, true);
        }
        s->command.book = 0;
        return special_rows(s, c);
    }
    if (skill->mkey == 11) {
        s->view.flow = SV_SPELL_FLOW_SCHOOL;
        s->command.dir = -1;
        s->command.item = -1;
        return item_begin(s, ITEM_SCHOOL_BOOK, 111, 1 | 2, "Cast from which book?",
                          "You have no books that you can cast from.");
    }
    if (skill->static_flags & REALM_SPELL) {
        s->view.flow = SV_SPELL_FLOW_LEGACY;
        return item_begin(s, ITEM_LEGACY_BOOK, skill->tval, 1 | 2, "Cast from which book?",
                          "You have no books that you can cast from.");
    }
    if (skill->static_flags & USE_ITEM)
        return item_begin(s, ITEM_GENERIC, skill->tval, 1 | 2, "Which item?", "No eligible item.");
    if (skill->static_flags & USE_DIRECTION)
        return direction(s, "In which direction?");
    return ready(s, c);
}
SvResult sv_spells_input_open(SvSpellsInput *s, const SvSpellContext *c,
                              const SvSkillChoice *choice, bool macro)
{
    if (!s || !c || !choice || choice->kind != SV_SKILL_CHOICE_SELECTED ||
        choice->generation != c->generation)
        return SV_INVALID;
    const SvSkill *skill = sv_skills_get(c->skills, choice->id);
    if (!skill || skill->mkey != choice->mkey)
        return SV_STALE;
    SvResult result = open_skill(s, c, choice->id, macro);
    s->choice_sequence = choice->sequence;
    return result;
}
SvResult sv_spells_input_use(SvSpellsInput *s, const SvSpellContext *c, int skill_id,
                            int slot, bool macro)
{
    SvResult result = open_skill(s, c, skill_id, macro);
    if (result == SV_STALE) {
        begin(s, c, SV_SPELL_FLOW_GENERIC, macro);
        note(s, "The item's ability is no longer available.");
        return close_flow(s, c, true);
    }
    if (result != SV_OK)
        return result;
    if (s->view.flow == SV_SPELL_FLOW_GENERIC && s->view.stage != SV_SPELL_ITEM) {
        /* Legacy passes its supplied item even when USE_ITEM is absent. */
        if (!retain_item(s, c, slot)) {
            note(s, "The selected item is no longer available.");
            return close_flow(s, c, true);
        }
        s->command.book = (int16_t)slot;
        return SV_OK;
    }
    if (s->view.stage != SV_SPELL_ITEM)
        return result;
    /* Only these initial steps consume the supplied item. Hardcoded
     * mycorrhiza ignores it in legacy and retains its own mushroom prompt. */
    if (s->item_phase == ITEM_GENERIC || s->item_phase == ITEM_LEGACY_BOOK ||
        s->item_phase == ITEM_SCHOOL_BOOK || s->item_phase == ITEM_TRAP_KIT)
        return sv_spells_input_item(s, c, slot, false);
    return result;
}
SvResult sv_spells_input_use_trap(SvSpellsInput *s, const SvSpellContext *c, int slot, bool macro)
{
    if (!s || !c)
        return SV_INVALID;
    /* do_trap(item) is callable directly from Use without a skill selection. */
    begin(s, c, SV_SPELL_FLOW_TRAP, macro);
    s->command.mkey = 10;
    item_begin(s, ITEM_TRAP_KIT, 46, 1 | 2 | 4, "Use which trapping kit?",
               "You have no trapping kits.");
    return sv_spells_input_item(s, c, slot, false);
}
SvResult sv_spells_input_choose(SvSpellsInput *s, const SvSpellContext *c, int slot, bool macro)
{
    if (!s || !c)
        return SV_INVALID;
    begin(s, c, SV_SPELL_FLOW_SCHOOL, macro);
    s->view.choose_only = true;
    s->view.fixed_book = slot >= 0;
    s->command.server_reply = true;
    if (slot < 0)
        return item_begin(s, ITEM_SCHOOL_BOOK, 111, 1 | 2, "Choose from which book?",
                          "You have no books that you can choose from.");
    /* The request uses i32 while the reply uses i16. Validate before lookup;
     * this school path never supports encoded bag slots. */
    SvItemSelectPolicy policy = {.bag = -1, .tval = 111, .sources = 1 | 2};
    if (!sv_item_policy_candidate(&policy, c->items, slot, policy.sources) ||
        !retain_item(s, c, slot)) {
        note(s, "The requested book is unavailable.");
        return close_flow(s, c, true);
    }
    s->view.book_slot = slot;
    return school_rows(s, c);
}
SvResult sv_spells_input_ghost(SvSpellsInput *s, const SvSpellContext *c, bool macro)
{
    if (!s || !c)
        return SV_INVALID;
    begin(s, c, SV_SPELL_FLOW_GHOST, macro);
    if (!c->ghost) {
        note(s, "You are not undead.");
        return close_flow(s, c, true);
    }
    s->command.ghost = true;
    s->view.book_slot = 0;
    return legacy_rows(s, c);
}
bool sv_spells_input_choosing_book(const SvSpellsInput *s)
{
    return s && s->view.flow == SV_SPELL_FLOW_SCHOOL && s->view.stage == SV_SPELL_ITEM &&
        s->item_phase == ITEM_SCHOOL_BOOK;
}
SvResult sv_spells_input_book_pick(SvSpellsInput *s, const SvSpellContext *c, int slot)
{
    if (!s || !c || (s->view.stage != SV_SPELL_LIST && !sv_spells_input_choosing_book(s)) ||
        (s->view.flow != SV_SPELL_FLOW_SCHOOL && s->view.flow != SV_SPELL_FLOW_BROWSE))
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        return close_flow(s, c, true);
    }
    if (s->view.fixed_book && slot != s->view.book_slot)
        return SV_INVALID;
    if (s->chat_count)
        return SV_BUSY;
    SvItemSelectPolicy policy = {
        .bag = -1, .sources = SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT, .tval = 111};
    if (!sv_item_policy_candidate(&policy, c->items, slot, policy.sources))
        return SV_INVALID;
    /* The source pane commits the same initial book step as the C021 keyboard
     * selector. Selecting a source does not consume a spell or send a cast. */
    if (sv_spells_input_choosing_book(s))
        return sv_spells_input_item(s, c, slot, false);
    s->selected_item_count = 0;
    s->supplied_book = false;
    s->command_pending = false;
    s->pending_spell = -1;
    s->selected_id = -1;
    s->extra_kind = 0;
    s->view.notice[0] = 0;
    s->command = (SvSpellCommand){.server_reply = s->view.choose_only,
        .mkey = 11, .book = -1, .dir = -1, .item = -1};
    item_begin(s, s->view.browse ? ITEM_BROWSE_BOOK : ITEM_SCHOOL_BOOK, 111,
               SV_ITEM_SOURCE_INVENTORY | SV_ITEM_SOURCE_EQUIPMENT, "Choose a book",
               "You have no books that you can read.");
    return sv_spells_input_item(s, c, slot, false);
}
const SvItem *sv_spells_input_book(const SvSpellsInput *s, int slot)
{
    return s && s->supplied_book && slot == s->view.book_slot ? &s->book_copy : NULL;
}
static SvResult school_rows(SvSpellsInput *s, const SvSpellContext *c)
{
    /* Editing a level/name does not change the preview selection. New source
     * selection starts from the first row; an unsuccessful lookup restores it. */
    bool restore = s->view.stage == SV_SPELL_TEXT;
    int previous_id = restore && s->view.selected >= 0 && s->view.selected < s->view.row_count
        ? s->view.rows[s->view.selected].id : -1;
    const SvItem *book = sv_spells_input_book(s, s->view.book_slot);
    if (!book)
        book = sv_items_find(c->items, s->view.book_slot);
    if (!book || !book->available || book->tval != 111) {
        note(s, "That is not a book to browse.");
        return close_flow(s, c, true);
    }
    int ids[SV_SPELL_ROWS];
    size_t count = 0;
    if (!c->lua || sv_lua_game_book(c->lua, s->view.book_slot, book->sval, book->pval, ids, SV_SPELL_ROWS,
                                    &count) != SV_LUA_OK) {
        note(s, "Spell rules or book data are unavailable.");
        close_flow(s, c, true);
        return unavailable(s, c);
    }
    list(s, s->view.browse ? "Spellbook" : s->view.choose_only ? "Choose a spell" : "Cast a spell",
         s->view.browse ? "Lowercase describe; uppercase share description; Escape return"
                        : "Choose spell; @ name; # level; * list; Escape cancel");
    s->item_revision = book->revision;
    copy(s->view.book_name, sizeof(s->view.book_name), book->name);
    for (size_t i = 0; i < count && i < SV_SPELL_ROWS; ++i) {
        SvLuaGameSpell spell = {0};
        if (sv_lua_game_spell(c->lua, ids[i], s->view.book_slot, s->limit, &spell) != SV_LUA_OK) {
            note(s, "Spell rules are unavailable.");
            close_flow(s, c, true);
            return unavailable(s, c);
        }
        SvSpellRow *r = row(s, ids[i], spell.name);
        if (!r)
            break;
        r->available = s->view.browse || (spell.eligibility_available && spell.usable);
        r->metrics_available = spell.numbers_available;
        r->level = spell.level;
        r->cost = spell.cost;
        r->fail = spell.fail;
        copy(r->schools, sizeof(r->schools), spell.schools);
        copy(r->detail, sizeof(r->detail), spell.description);
        copy(r->info, sizeof(r->info), spell.info);
    }
    if (!count) {
        note(s, "This book contains no spells.");
        if (s->supplied_book && s->view.book_slot < 0 && book->sval >= 100 && book->sval <= 102) {
            s->view.store_examine = true;
            return close_flow(s, c, false);
        }
    }
    if (restore)
        for (int i = 0; i < s->view.row_count; ++i)
            if (s->view.rows[i].id == previous_id) {
                s->view.selected = i;
                break;
            }
    selection_detail(s);
    return SV_OK;
}
static SvResult school_after_extra(SvSpellsInput *s, const SvSpellContext *c)
{
    SvLuaGameSpell spell = {0};
    if (!c->lua ||
        sv_lua_game_spell(c->lua, s->pending_spell, s->view.book_slot, s->limit, &spell) != SV_LUA_OK)
        return unavailable(s, c);
    if (spell.has_item) {
        SvLuaGamePrompt p = {0};
        sv_lua_game_cast_context(c->lua, s->view.book_slot, s->limit);
        if (sv_lua_game_item(c->lua, s->pending_spell, &p) != SV_LUA_OK)
            return unavailable(s, c);
        unsigned sources = (p.inventory ? 1U : 0U) | (p.equipment ? 2U : 0U);
        /* Lua owners pass their exact flags; eligible bags are part of inventory. */
        if (p.inventory)
            sources |= 4;
        item_begin(s, ITEM_SCHOOL_EXTRA, 0, sources, "Select an item for the spell", "No eligible item.");
        copy(s->view.prompt, sizeof(s->view.prompt), p.prompt);
        s->item_policy.prompt = s->view.prompt;
        return SV_OK;
    }
    return ready(s, c);
}
static SvResult school_after_direction(SvSpellsInput *s, const SvSpellContext *c)
{
    SvLuaGameSpell spell = {0};
    if (!c->lua ||
        sv_lua_game_spell(c->lua, s->pending_spell, s->view.book_slot, s->limit, &spell) != SV_LUA_OK)
        return unavailable(s, c);
    if (spell.has_extra) {
        SvLuaGamePrompt p = {0};
        sv_lua_game_cast_context(c->lua, s->view.book_slot, s->limit);
        if (sv_lua_game_extra(c->lua, s->pending_spell, false, false, &p) != SV_LUA_OK)
            return unavailable(s, c);
        if (p.needed) {
            s->view.stage = SV_SPELL_CONFIRM;
            s->extra_kind = 1;
            copy(s->view.prompt, sizeof(s->view.prompt), p.prompt);
            touch(s);
            return SV_OK;
        }
        s->command.aux = (int16_t)p.value;
    }
    return school_after_extra(s, c);
}
static SvResult school_cast(SvSpellsInput *s, const SvSpellContext *c, int spell_id)
{
    SvLuaGameSpell spell = {0};
    if (!c->lua || sv_lua_game_spell(c->lua, spell_id, s->view.book_slot, s->limit, &spell) != SV_LUA_OK)
        return unavailable(s, c);
    if (!spell.eligibility_available || !spell.usable) {
        note(s, "You cannot use this spell.");
        return SV_RECOVERED;
    }
    if (s->view.choose_only) {
        /* Preserve Send_spell's lower16 wire bits without signed overflow. */
        uint16_t bits = (uint16_t)((uint32_t)spell_id + 1000U * (unsigned)s->limit);
        s->command.book = (int16_t)s->view.book_slot;
        s->command.spell = bits <= INT16_MAX ? (int16_t)bits : (int16_t)((int)bits - 65536);
        s->command.server_reply = true;
        return ready(s, c);
    }
    s->pending_spell = spell_id;
    s->command.mkey = 11;
    s->command.book = (int16_t)s->view.book_slot;
    s->command.spell = (int16_t)spell_id;
    s->command.aux = (int16_t)s->limit;
    s->command.item = -1;
    s->command.dir = -1;
    if (spell.needs_direction)
        return direction(s, "Cast in which direction?");
    return school_after_direction(s, c);
}
static SvResult rune_rows(SvSpellsInput *s, const SvSpellContext *c)
{
    SvLuaGameRune rune = {0};
    if (!c->lua || sv_lua_game_rune(c->lua, s->rune, &rune) != SV_LUA_OK) {
        note(s, "Runecraft rules unavailable.");
        close_flow(s, c, true);
        return unavailable(s, c);
    }
    s->view.rune = rune;
    if (rune.done) {
        s->command.mkey = 12;
        s->command.book = (int16_t)(uint16_t)s->rune;
        s->command.spell = (int16_t)(uint16_t)(s->rune >> 16);
        s->command.dir = -1;
        if (rune.needs_direction)
            return direction(s, "Cast rune in which direction?");
        return ready(s, c);
    }
    list(s, "Draw a rune", rune.prompt);
    for (size_t i = 0; i < rune.count && i < SV_LUA_GAME_ROWS; ++i) {
        const SvLuaGameRuneRow *a = &rune.rows[i];
        SvSpellRow *r = row(s, (int)i, a->name);
        if (!r)
            break;
        r->metrics_available = a->numbers_available;
        r->level = a->level;
        r->cost = a->cost;
        r->fail = a->fail;
        copy(r->detail, sizeof(r->detail), a->detail);
        copy(r->info, sizeof(r->info), a->info);
    }
    selection_detail(s);
    return SV_OK;
}
SvResult sv_spells_input_browse(SvSpellsInput *s, const SvSpellContext *c, int slot)
{
    if (!s || !c)
        return SV_INVALID;
    begin(s, c, SV_SPELL_FLOW_BROWSE, false);
    s->view.browse = true;
    if (slot == -1)
        return item_begin(s, ITEM_BROWSE_BOOK, 111, 1 | 2, "Browse which book?",
                          "You have no books that you can read.");
    s->view.book_slot = slot;
    if (slot >= 0 && !retain_item(s, c, slot))
        return close_flow(s, c, true);
    return school_rows(s, c);
}
SvResult sv_spells_input_browse_book(SvSpellsInput *s, const SvSpellContext *c, int slot, const SvItem *book)
{
    if (!s || !c || !book || !book->available)
        return SV_INVALID;
    begin(s, c, SV_SPELL_FLOW_BROWSE, false);
    s->view.browse = true;
    s->view.book_slot = slot;
    s->supplied_book = true;
    s->book_copy = *book;
    return school_rows(s, c);
}
/* Prepare every packet before sending any prefix. The wire's 256-byte slot
 * reserves one byte for NUL. Keep FF colour pairs and existing :: escapes
 * indivisible, restore the active colour on continuation, and escape each
 * packet's first literal colon so splitting cannot turn public text private.
 * Eight getter lines of at most2047 bytes need at most72 bounded chunks. */
static SvResult prepare_chat(SvSpellsInput *s, const SvLuaGameChat *lines)
{
    s->chat_at = s->chat_count = 0;
    if (lines->count > SV_LUA_GAME_CHAT_LINES)
        return SV_INVALID;
    for (size_t line = 0; line < lines->count; ++line) {
        const unsigned char *source = (const unsigned char *)lines->lines[line];
        const unsigned char *end = memchr(source, 0, SV_LUA_GAME_TEXT);
        if (!end)
            goto invalid;
        size_t length = (size_t)(end - source), at = 0;
        unsigned char colour = 0;
        do {
            if (s->chat_count >= SV_SPELL_CHAT_CHUNKS)
                goto invalid;
            char *out = s->chat_lines[s->chat_count];
            size_t used = 0;
            bool colon_seen = false;
            if (at && colour && source[at] != 255) {
                out[used++] = (char)255;
                out[used++] = (char)colour;
            }
            while (at < length) {
                bool colour_pair = source[at] == 255;
                bool colon_pair = source[at] == ':' && at + 1 < length && source[at + 1] == ':';
                size_t count = colour_pair || colon_pair ? 2 : 1;
                if (colour_pair && at + 1 >= length)
                    goto invalid;
                bool escape = source[at] == ':' && !colon_seen && !colon_pair;
                if (used + count + (escape ? 1U : 0U) >= SV_SPELL_CHAT_BYTES)
                    break;
                if (colour_pair)
                    colour = source[at + 1];
                else if (source[at] == ':')
                    colon_seen = true;
                if (escape)
                    out[used++] = ':';
                memcpy(out + used, source + at, count);
                used += count;
                at += count;
            }
            out[used] = 0;
            ++s->chat_count;
        } while (at < length);
    }
    return SV_OK;
invalid:
    s->chat_at = s->chat_count = 0;
    note(s, "The spell description cannot be prepared for chat.");
    return SV_RECOVERED;
}
SvResult sv_spells_input_flush_chat(SvSpellsInput *s, const SvSpellContext *c)
{
    if (!s || !c)
        return SV_INVALID;
    if (!s->chat_count)
        return SV_OK;
    if (!current(s, c)) {
        s->chat_at = s->chat_count = 0;
        close_flow(s, c, true);
        return SV_OK;
    }
    if (s->chat_at < s->chat_count && !c->chat)
        return unavailable(s, c);
    while (s->chat_at < s->chat_count) {
        SvResult result = c->chat(c->chat_context, s->chat_lines[s->chat_at]);
        if (result != SV_OK) {
            if (result == SV_BACKPRESSURE || result == SV_WAITING)
                return result;
            s->chat_at = s->chat_count = 0;
            note(s, "The spell description could not be sent to chat.");
            return SV_OK;
        }
        ++s->chat_at;
    }
    s->chat_at = s->chat_count = 0;
    return SV_OK;
}
static SvResult immunity_rows(SvSpellsInput *s, const SvSpellContext *c)
{
    const int gate[6] = {4, 4, 9, 1, 0, 0};
    if (!after(c->version, gate)) {
        note(s, "Server version too old - this feature is not available.");
        return close_flow(s, c, true);
    }
    list(s, "Preferred immunity", "Choose immunity, @ name, * list, Escape cancel");
    s->view.step = 1;
    for (int i = 0; i < 8; ++i)
        row(s, i + 1, immunity_names[i]);
    return SV_OK;
}
SvResult sv_spells_input_pick(SvSpellsInput *s, const SvSpellContext *c, int index, bool describe)
{
    if (!s || !c || s->view.stage != SV_SPELL_LIST || index < 0 || index >= s->view.row_count)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    s->view.selected = index;
    selection_detail(s);
    touch(s);
    int id = s->view.rows[index].id;
    if (s->view.flow == SV_SPELL_FLOW_SCHOOL || s->view.flow == SV_SPELL_FLOW_BROWSE) {
        SvLuaGameSpell spell = {0};
        if (!c->lua || sv_lua_game_spell(c->lua, id, s->view.book_slot, s->limit, &spell) != SV_LUA_OK)
            return unavailable(s, c);
        copy(s->view.detail, sizeof(s->view.detail), spell.description);
        /* Description is always available. Keep baseline uppercase actions:
         * Browse shares to chat; school describes without casting. */
        if (s->view.browse) {
            if (describe) {
                SvLuaGameChat lines = {0};
                if (!c->chat || sv_lua_game_chat(c->lua, id, s->view.book_slot, &lines) != SV_LUA_OK)
                    return unavailable(s, c);
                if (s->chat_count)
                    return SV_BUSY;
                SvResult prepared = prepare_chat(s, &lines);
                if (prepared != SV_OK)
                    return prepared;
                SvResult sent = sv_spells_input_flush_chat(s, c);
                if (sent != SV_OK && sent != SV_BACKPRESSURE)
                    return sent;
            }
            touch(s);
            return SV_OK;
        }
        if (describe) {
            touch(s);
            return SV_OK;
        }
        return school_cast(s, c, id);
    }
    if (describe && (s->view.flow != SV_SPELL_FLOW_LEGACY && s->view.flow != SV_SPELL_FLOW_GHOST))
        return SV_OK;
    s->selected_id = id;
    switch (s->view.flow) {
    case SV_SPELL_FLOW_MIMIC:
        if (s->view.step == 1) {
            s->command.spell = 25000;
            s->command.dir = (signed char)id;
            return ready(s, c);
        }
        if (id == 2) {
            edit_begin(s, TEXT_FORM, "Which form (name or number; 0 player; -1 previous)?", "", 40);
            return SV_OK;
        }
        if (id == 3)
            return immunity_rows(s, c);
        s->command.spell = (int16_t)id;
        if (!id && c->other_query) {
            s->extra_kind = 2;
            s->view.stage = SV_SPELL_CONFIRM;
            copy(s->view.prompt, sizeof(s->view.prompt), "Really change the form?");
            touch(s);
            return SV_OK;
        }
        if (id > 3) {
            const int gate[6] = {4, 4, 5, 10, 0, 0};
            if (after(c->version, gate)) {
                --s->command.spell;
                bool uses = mimic_powers[id - 4].direction;
                SvLuaGameSpell p = {0};
                if (c->lua) {
                    if (sv_lua_game_mimic(c->lua, id - 4, &p) != SV_LUA_OK)
                        return unavailable(s, c);
                    uses = p.needs_direction;
                }
                if (uses)
                    return direction(s, "Use power in which direction?");
            }
        }
        return ready(s, c);
    case SV_SPELL_FLOW_STANCE:
        s->command.book = (int16_t)id;
        return ready(s, c);
    case SV_SPELL_FLOW_MELEE:
    case SV_SPELL_FLOW_RANGED:
        s->command.spell = (int16_t)id;
        return ready(s, c);
    case SV_SPELL_FLOW_BREATH_PREFERENCE:
        s->command.book = (int16_t)id;
        return ready(s, c);
    case SV_SPELL_FLOW_LEGACY:
    case SV_SPELL_FLOW_GHOST:
        s->command.spell = (int16_t)(id + (describe ? 64 : 0));
        return ready(s, c);
    case SV_SPELL_FLOW_RUNE: {
        SvLuaGameRune r = {0};
        if (!c->lua || sv_lua_game_rune(c->lua, s->rune, &r) != SV_LUA_OK)
            return unavailable(s, c);
        if (index >= (int)r.count) {
            note(s, "The selected rune is no longer available.");
            return close_flow(s, c, true);
        }
        if (s->view.step >= 4)
            return SV_INVALID;
        s->rune_previous[s->view.step++] = s->rune;
        s->rune |= r.rows[index].bit;
        return rune_rows(s, c);
    }
    default:
        return SV_INVALID;
    }
}
void sv_spells_input_move(SvSpellsInput *s, int delta)
{
    if (!s || s->view.stage != SV_SPELL_LIST || !s->view.row_count)
        return;
    int64_t next = (int64_t)s->view.selected + delta;
    s->view.selected = next < 0 ? 0 : next >= s->view.row_count ? s->view.row_count - 1 : (int)next;
    selection_detail(s);
    touch(s);
}
bool sv_spells_input_item_eligible(const SvSpellsInput *s, const SvSpellContext *c, int slot)
{
    if (!s || !c || !current(s, c))
        return false;
    if (s->item_phase != ITEM_SCHOOL_EXTRA)
        return true;
    if (c->lua)
        sv_lua_game_cast_context(c->lua, s->view.book_slot, s->limit);
    bool allowed = false;
    return c->lua && sv_lua_game_item_ok(c->lua, s->pending_spell, slot, &allowed) == SV_LUA_OK && allowed;
}
SvResult sv_spells_input_item(SvSpellsInput *s, const SvSpellContext *c, int slot, bool cancelled)
{
    if (!s || !c || s->view.stage != SV_SPELL_ITEM)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    if (cancelled) {
        if (s->item_phase == ITEM_SCHOOL_EXTRA) {
            s->command.item = -1;
            return ready(s, c);
        }
        return close_flow(s, c, true);
    }
    const SvItem *item = sv_items_find(c->items, slot);
    if (!item || !item->available || !sv_spells_input_item_eligible(s, c, slot)) {
        note(s, "This item is unavailable for this action.");
        return SV_RECOVERED;
    }
    if (!sv_item_policy_candidate(&s->item_policy, c->items, slot, s->item_policy.sources))
        return SV_INVALID;
    if (!retain_item(s, c, slot)) {
        note(s, "The selected item is no longer available.");
        return close_flow(s, c, true);
    }
    switch (s->item_phase) {
    case ITEM_GENERIC:
        s->command.book = (int16_t)slot;
        if (s->skill_flags & USE_DIRECTION)
            return direction(s, "In which direction?");
        return ready(s, c);
    case ITEM_LEGACY_BOOK:
        s->command.book = (int16_t)slot;
        s->view.book_slot = slot;
        return legacy_rows(s, c);
    case ITEM_SCHOOL_BOOK:
    case ITEM_BROWSE_BOOK:
        s->view.book_slot = slot;
        return school_rows(s, c);
    case ITEM_SCHOOL_EXTRA:
        s->command.item = (int16_t)slot;
        return ready(s, c);
    case ITEM_MUSHROOM:
        s->command.book = 0;
        s->command.item = (int16_t)slot;
        return ready(s, c);
    case ITEM_TRAP_LOAD:
        s->command.spell = (int16_t)slot;
        return ready(s, c);
    case ITEM_TRAP_KIT: {
        s->command.book = (int16_t)slot;
        s->view.book_slot = slot;
        s->item_revision = item->revision;
        int subtype = item->sval;
        item_begin(s, ITEM_TRAP_LOAD, 0, 1 | 2 | 4, "Load with what?",
                   "You have nothing to load that trap with.");
        switch (subtype) {
        case 1:
            s->item_policy.tval = 16;
            break;
        case 2:
            s->item_policy.tval = 17;
            break;
        case 3:
            s->item_policy.tval = 18;
            break;
        case 4:
            s->item_policy.filter = potion;
            break;
        case 5:
            s->item_policy.filter = scroll_rune;
            break;
        case 6:
            s->item_policy.filter = device;
            break;
        default:
            note(s, "Unknown trapping kit type!");
            if (s->macro && c->safe_macros)
                s->flush_macro = true;
            break;
        }
        return SV_OK;
    }
    default:
        return SV_INVALID;
    }
}
SvResult sv_spells_input_direction(SvSpellsInput *s, const SvSpellContext *c, int dir, bool cancelled)
{
    if (!s || !c || s->view.stage != SV_SPELL_DIRECTION)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        return close_flow(s, c, true);
    }
    if (cancelled) {
        /* The school owner explicitly flushes book/spell cancellation, but
         * get_dir() cancellation returns directly without that flush. */
        bool previous_flush = s->flush_macro;
        SvResult result = close_flow(s, c, true);
        if (s->view.flow == SV_SPELL_FLOW_SCHOOL)
            s->flush_macro = previous_flush;
        return result;
    }
    if (dir < 1 || dir > 11)
        return SV_INVALID;
    s->command.dir = (signed char)dir;
    if (s->view.flow == SV_SPELL_FLOW_SCHOOL)
        return school_after_direction(s, c);
    return ready(s, c);
}
SvResult sv_spells_input_confirm(SvSpellsInput *s, const SvSpellContext *c, bool answer)
{
    if (!s || !c || s->view.stage != SV_SPELL_CONFIRM)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    if (s->extra_kind == 2) {
        if (!answer)
            return close_flow(s, c, true);
        return ready(s, c);
    }
    if (s->extra_kind == 1) {
        SvLuaGamePrompt p = {0};
        if (c->lua)
            sv_lua_game_cast_context(c->lua, s->view.book_slot, s->limit);
        if (!c->lua || sv_lua_game_extra(c->lua, s->pending_spell, true, answer, &p) != SV_LUA_OK)
            return unavailable(s, c);
        s->command.aux = (int16_t)p.value;
        return school_after_extra(s, c);
    }
    return SV_INVALID;
}
static bool contains(const char *text, const char *pattern)
{
    size_t n = strlen(pattern);
    for (const char *p = text; *p; ++p)
        if (!strncasecmp(p, pattern, n))
            return true;
    return false;
}
static int element_name(const char *text, bool immunity)
{
    if (immunity) {
        const char *tokens[] = {"Ch", "No", "El", "Co", "Fi", "Ac", "Po", "Wa"};
        for (int i = 0; i < 8; ++i)
            if (contains(text, tokens[i]))
                return i + 1;
        return -1;
    }
    if (contains(text, "Ch") && !contains(text, "Cha"))
        return 0;
    const char *tokens[] = {"No", "Li", "Fr", "Fi", "Ac", "Po", "Co", "In", "So", "Sh", "Cha", "Di"};
    for (int i = 0; i < 12; ++i)
        if (contains(text, tokens[i]))
            return i + 1;
    return -1;
}
static SvResult accept_text(SvSpellsInput *s, const SvSpellContext *c, bool cancelled)
{
    int kind = s->text_kind;
    s->view.searching_name = false;
    char text[SV_TEXT_CAPACITY + 1];
    copy(text, sizeof(text), s->editor.bytes);
    if (kind == TEXT_LIMIT) {
        s->limit = cancelled ? 0 : atoi(text);
        if (s->limit < 0)
            s->limit = 0;
        if (s->limit > 99)
            s->limit = 99;
        if (s->view.book_slot >= 0)
            return school_rows(s, c);
        return item_begin(s, ITEM_SCHOOL_BOOK, 111, 1 | 2, "Cast from which book?",
                          "You have no books that you can cast from.");
    }
    if (kind == TEXT_FORM) {
        if (!text[0])
            return close_flow(s, c, true);
        bool named = false;
        const char *p = text;
        if (*p == '-')
            ++p;
        for (; *p; ++p)
            if (*p < '0' || *p > '9') {
                named = true;
                break;
            }
        long n = strtol(text, NULL, 10);
        if (named && n != -1) {
            const char *name = text[0] == '@' ? text + 1 : text;
            if (!c->form_by_name) {
                note(s, "Cannot specify monster by name: r_info data unavailable.");
                return close_flow(s, c, true);
            }
            int code = c->form_by_name(c->form_context, name);
            if (code < 0 || code > 12767) {
                note(s, "Form not found. Make sure r_info data is up to date.");
                return close_flow(s, c, true);
            }
            s->command.spell = (int16_t)(20000 + code);
        } else if (n == -1)
            s->command.spell = 32767;
        else if (n < 0 || n > 2767)
            return close_flow(s, c, true);
        else
            s->command.spell = (int16_t)(20000 + n);
        s->command.dir = 0;
        return ready(s, c);
    }
    if (cancelled) {
        if (kind == TEXT_BREATH)
            return special_rows(s, c);
        return close_flow(s, c, true);
    }
    if (kind == TEXT_IMMUNITY || kind == TEXT_BREATH) {
        int id = element_name(text, kind == TEXT_IMMUNITY);
        if (id < 0) {
            if (kind == TEXT_IMMUNITY)
                immunity_rows(s, c);
            else
                special_rows(s, c);
            note(s, "No matching element.");
            return SV_RECOVERED;
        }
        if (kind == TEXT_IMMUNITY) {
            s->command.spell = 25000;
            s->command.dir = (signed char)id;
        } else
            s->command.book = (int16_t)id;
        return ready(s, c);
    }
    if (kind == TEXT_NAME) {
        if (s->view.flow == SV_SPELL_FLOW_SCHOOL) {
            int id = -1, book = -1;
            if (!c->lua)
                return unavailable(s, c);
            SvLuaStatus found = s->view.fixed_book ?
                sv_lua_game_find_book(c->lua, text, s->limit, s->view.book_slot, &id, &book) :
                sv_lua_game_find(c->lua, text, s->limit, &id, &book);
            if (found != SV_LUA_OK)
                return unavailable(s, c);
            if (id < 0 || book < 0) {
                if (s->view.book_slot >= 0)
                    school_rows(s, c);
                else
                    item_begin(s, ITEM_SCHOOL_BOOK, 111, 1 | 2, "Cast from which book?",
                               "You have no books that you can cast from.");
                note(s, "No available spell matches that name.");
                return SV_RECOVERED;
            }
            s->view.book_slot = book;
            s->selected_item_count = 0;
            if (!retain_item(s, c, book)) {
                note(s, "The selected spell book is no longer available.");
                return close_flow(s, c, true);
            }
            const SvItem *item = sv_items_find(c->items, book);
            s->item_revision = item ? item->revision : 0;
            return school_cast(s, c, id);
        }
        /* Lookup uses the baseline tables, independently of Lua display names. */
        for (int i = 0; i < s->view.row_count; ++i) {
            int id = s->view.rows[i].id;
            const char *name = NULL;
            if (s->view.flow == SV_SPELL_FLOW_MIMIC && id >= 4 && id < 132)
                name = mimic_powers[id - 4].name;
            else if (s->view.flow == SV_SPELL_FLOW_MELEE && id >= 0 && id < 16)
                name = melee_names[id];
            else if (s->view.flow == SV_SPELL_FLOW_RANGED && id >= 0 && id < 16)
                name = ranged_names[id];
            if (name && !strcasecmp(name, text)) {
                s->view.stage = SV_SPELL_LIST;
                return sv_spells_input_pick(s, c, i, false);
            }
        }
        special_rows(s, c);
        return invalid_choice(s, c, "No available power matches that name.");
    }
    return SV_INVALID;
}
void sv_spells_input_text(SvSpellsInput *s, const char *utf8)
{
    if (!s || s->view.stage != SV_SPELL_TEXT)
        return;
    SvTextResult r = sv_text_insert_utf8(&s->editor, utf8);
    if (r == SV_TEXT_ENCODING_ERROR)
        note(s, "This text cannot be represented in the game encoding.");
    else if (r == SV_TEXT_TRUNCATED)
        note(s, "Text reached the field byte limit.");
    editor_view(s);
}
SvResult sv_spells_input_edit(SvSpellsInput *s, const SvSpellContext *c, SvEditKey key)
{
    if (!s || !c || s->view.stage != SV_SPELL_TEXT)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    if (key == SV_EDIT_ACCEPT)
        return accept_text(s, c, false);
    if (key == SV_EDIT_CANCEL)
        return accept_text(s, c, true);
    sv_text_key(&s->editor, key);
    editor_view(s);
    return SV_OK;
}
SvResult sv_spells_input_cancel(SvSpellsInput *s, const SvSpellContext *c)
{
    if (!s || !c)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        return close_flow(s, c, true);
    }
    if (s->view.stage == SV_SPELL_TEXT)
        return accept_text(s, c, true);
    if (s->view.stage == SV_SPELL_DIRECTION)
        return sv_spells_input_direction(s, c, 0, true);
    if (s->view.stage == SV_SPELL_CONFIRM && s->extra_kind == 1)
        return sv_spells_input_confirm(s, c, false);
    if (s->view.stage == SV_SPELL_ITEM && s->item_phase == ITEM_SCHOOL_EXTRA)
        return sv_spells_input_item(s, c, -1, true);
    return close_flow(s, c, true);
}
SvResult sv_spells_input_key(SvSpellsInput *s, const SvSpellContext *c, unsigned char key)
{
    if (!s || !c)
        return SV_INVALID;
    if (!current(s, c)) {
        note(s, "The spell interaction is no longer available.");
        close_flow(s, c, true);
        return SV_OK;
    }
    if (key == 27)
        return sv_spells_input_cancel(s, c);
    if (s->view.stage == SV_SPELL_TEXT) {
        if (key == 13 || key == 10)
            return sv_spells_input_edit(s, c, SV_EDIT_ACCEPT);
        if (key == 8 || key == 127)
            return sv_spells_input_edit(s, c, SV_EDIT_BACKSPACE);
        if (key >= 32) {
            char value[3] = {(char)key, 0, 0};
            if (key >= 128) {
                value[0] = (char)(key < 192 ? 0xc2 : 0xc3);
                value[1] = (char)(key < 192 ? key : key - 64);
            }
            sv_spells_input_text(s, value);
            return SV_OK;
        }
        return SV_RECOVERED;
    }
    if (s->view.stage == SV_SPELL_CONFIRM) {
        if (key == 'y' || key == 'Y')
            return sv_spells_input_confirm(s, c, true);
        if (key == 'n' || key == 'N' || key == 13 || key == 10)
            return sv_spells_input_confirm(s, c, false);
        return SV_RECOVERED;
    }
    if (s->view.flow == SV_SPELL_FLOW_SCHOOL &&
        (s->view.stage == SV_SPELL_ITEM || s->view.stage == SV_SPELL_LIST)) {
        if (key == '@') {
            edit_begin(s, TEXT_NAME, "Spell name?", "", 79);
            return SV_OK;
        }
        if (key == '#' && c->limit_spells && !s->view.fixed_book) {
            edit_begin(s, TEXT_LIMIT, "Limit spell level (0-99)?", "0", 2);
            return SV_OK;
        }
    }
    if (s->view.stage != SV_SPELL_LIST)
        return SV_RECOVERED;
    if (key == ' ' || key == '*' || key == '?') {
        if (s->view.browse) {
            note(s, "Choose a spell to describe.");
            return SV_RECOVERED;
        }
        s->view.list_visible = !s->view.list_visible;
        touch(s);
        return SV_OK;
    }
    if (key == '@') {
        if (s->view.flow == SV_SPELL_FLOW_MIMIC) {
            edit_begin(s, s->view.step == 1 ? TEXT_IMMUNITY : TEXT_NAME,
                       s->view.step == 1 ? "Immunity?" : "Power?", "", s->view.step == 1 ? 49 : 79);
            return SV_OK;
        }
        if (s->view.flow == SV_SPELL_FLOW_BREATH_PREFERENCE) {
            edit_begin(s, TEXT_BREATH, "Element?", "", 49);
            return SV_OK;
        }
        if (s->view.flow == SV_SPELL_FLOW_MELEE || s->view.flow == SV_SPELL_FLOW_RANGED) {
            edit_begin(s, TEXT_NAME, "Technique?",
                       s->view.flow == SV_SPELL_FLOW_MELEE ? "Sprint" : "Flare Missile", 79);
            return SV_OK;
        }
    }
    if (key == '-' && s->view.flow == SV_SPELL_FLOW_STANCE) {
        s->command.book = -1;
        return ready(s, c);
    }
    if ((key == 8 || key == 127) && s->view.flow == SV_SPELL_FLOW_RUNE) {
        if (!s->view.step)
            return close_flow(s, c, true);
        s->rune = s->rune_previous[--s->view.step];
        return rune_rows(s, c);
    }
    if (key == 13 || key == 10)
        return sv_spells_input_pick(s, c, s->view.selected, false);
    if (key == '2' || key == '8') {
        sv_spells_input_move(s, key == '2' ? 1 : -1);
        return SV_OK;
    }
    bool uppercase = key >= 'A' && key <= 'Z';
    int index = uppercase ? key - 'A' : key >= 'a' && key <= 'z' ? key - 'a' : -1;
    if (uppercase && s->view.flow != SV_SPELL_FLOW_SCHOOL && s->view.flow != SV_SPELL_FLOW_BROWSE &&
        s->view.flow != SV_SPELL_FLOW_LEGACY && s->view.flow != SV_SPELL_FLOW_GHOST)
        index = -1;
    if (index >= 0 && index < s->view.row_count)
        return sv_spells_input_pick(s, c, index, uppercase);
    return invalid_choice(s, c, "Invalid choice.");
}
void sv_spells_input_sync(SvSpellsInput *s, const SvSpellContext *c)
{
    if (!s || !c || s->view.stage == SV_SPELL_CLOSED)
        return;
    if (!current(s, c)) {
        note(s, "The selected ability is no longer available.");
        close_flow(s, c, true);
        return;
    }
    if (s->view.stage == SV_SPELL_READY) {
        (void)ready(s, c);
        return;
    }
    if (s->view.stage != SV_SPELL_LIST)
        return;
    uint64_t model = sv_spells_revision(c->spells), items = sv_items_revision(c->items);
    uint64_t skill_revision = sv_skills_revision(c->skills);
    if (s->model_revision == model && s->items_revision == items && s->skill_revision == skill_revision &&
        s->player_revision == c->player_revision)
        return;
    s->player_revision = c->player_revision;
    s->model_revision = model;
    s->items_revision = items;
    s->skill_revision = skill_revision;
    int id = s->view.selected >= 0 && s->view.selected < s->view.row_count ? s->view.rows[s->view.selected].id
                                                                           : -1;
    int selected = s->view.selected;
    if (s->view.flow == SV_SPELL_FLOW_SCHOOL || s->view.flow == SV_SPELL_FLOW_BROWSE)
        school_rows(s, c);
    else if (s->view.flow == SV_SPELL_FLOW_LEGACY || s->view.flow == SV_SPELL_FLOW_GHOST)
        legacy_rows(s, c);
    else if (s->view.flow == SV_SPELL_FLOW_RUNE)
        rune_rows(s, c);
    else if (s->view.flow == SV_SPELL_FLOW_MIMIC && s->view.step == 1)
        immunity_rows(s, c);
    else
        special_rows(s, c);
    if (s->view.row_count) {
        s->view.selected = selected < s->view.row_count ? selected : s->view.row_count - 1;
        for (int i = 0; i < s->view.row_count; ++i)
            if (s->view.rows[i].id == id) {
                s->view.selected = i;
                break;
            }
        selection_detail(s);
    }
}
const SvSpellCommand *sv_spells_input_command(const SvSpellsInput *s)
{
    return s && s->command_pending && s->view.stage == SV_SPELL_READY ? &s->command : NULL;
}
void sv_spells_input_sent(SvSpellsInput *s)
{
    if (s) {
        s->command_pending = false;
        s->view.stage = SV_SPELL_CLOSED;
        s->view.cancelled = false;
        touch(s);
    }
}
static void put16(unsigned char *p, int16_t value)
{
    uint16_t u = (uint16_t)value;
    p[0] = (unsigned char)(u >> 8);
    p[1] = (unsigned char)u;
}
SvOutput sv_spell_command_encode(const SvSpellCommand *command, void *output, size_t capacity)
{
    if (!command)
        return (SvOutput){SV_INVALID, 0};
    size_t length = command->server_reply ? 5 : command->ghost ? 3 : 11;
    if (capacity < length)
        return (SvOutput){SV_OUTPUT_TOO_SMALL, length};
    if (!output)
        return (SvOutput){SV_INVALID, 0};
    unsigned char *b = output;
    if (command->server_reply) {
        b[0] = 79;
        put16(b + 1, command->book);
        put16(b + 3, command->spell);
    } else if (command->ghost) {
        b[0] = 113;
        put16(b + 1, command->spell);
    } else {
        b[0] = 155;
        b[1] = command->mkey;
        put16(b + 2, command->book);
        put16(b + 4, command->spell);
        b[6] = (unsigned char)command->dir;
        put16(b + 7, command->item);
        put16(b + 9, command->aux);
    }
    return (SvOutput){SV_OK, length};
}
