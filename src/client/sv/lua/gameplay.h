#ifndef SV_LUA_GAMEPLAY_H
#define SV_LUA_GAMEPLAY_H
#include "lua/runtime.h"

enum { SV_LUA_GAME_SKILLS = 128, SV_LUA_GAME_TEXT = 2048,
       SV_LUA_GAME_ROWS = 8, SV_LUA_GAME_RUNES = 6, SV_LUA_GAME_CHAT_LINES = 8 };
typedef struct {
    int tval, sval, pval, xtra[9], weight, number;
} SvLuaGameItem;
typedef bool (*SvLuaGameReadItem)(void *, int slot, SvLuaGameItem *);
typedef struct {
    uint64_t generation, revision;
    int32_t skills[SV_LUA_GAME_SKILLS];
    bool skill_available[SV_LUA_GAME_SKILLS];
    bool player_available, stats_available, mana_available, hp_available;
    int race, class_id, level, mana, piety, stun, blind, confused, icky_wield;
    int antimagic, anti_magic, admin_dm, hp, maximum_hp;
    int stat_index[6], stat_use[6];
    SvLuaGameReadItem read_item;
    void *item_context;
} SvLuaGameSnapshot;
typedef struct {
    int id, level, cost, fail;
    bool usable, needs_direction, has_extra, has_item;
    bool numbers_available, eligibility_available, info_available;
    char name[128], schools[256], description[SV_LUA_GAME_TEXT], info[512];
} SvLuaGameSpell;
typedef struct {
    bool needed, default_yes;
    bool inventory, equipment, floor;
    int value;
    char prompt[256];
} SvLuaGamePrompt;
typedef struct {
    uint32_t bit;
    int level, cost, fail; /* Type level is the legacy effective ability. */
    bool numbers_available;
    int32_t skill; /* Fixed-point skill value; 1000 is one level. */
    bool skill_available;
    int required_level, dice, sides, damage, radius, duration;
    int cost_percent, fail_adjustment, damage_percent, radius_adjustment;
    int duration_percent, energy_percent;
    bool modifiers_available;
    char name[80], element[80], detail[512], info[512];
} SvLuaGameRuneRow;
typedef struct {
    bool done, needs_direction;
    uint32_t code;
    int selected_runes[2], selected_mode, selected_type; /* -1 means unset. */
    char selected_rune_names[2][80], selected_mode_name[80], selected_type_name[80];
    char element[80];
    size_t count;
    char prompt[256];
    SvLuaGameRuneRow runes[2][SV_LUA_GAME_RUNES];
    SvLuaGameRuneRow rows[SV_LUA_GAME_ROWS];
} SvLuaGameRune;
typedef struct {
    size_t count;
    char lines[SV_LUA_GAME_CHAT_LINES][SV_LUA_GAME_TEXT];
} SvLuaGameChat;
/* Snapshot values are copied. The item callback is borrowed until the next
 * set/clear; it must read the same live generation. No Lua pointer escapes. */
const char *sv_lua_game_diagnostic(const SvLuaRuntime *);
SvLuaStatus sv_lua_game_set(SvLuaRuntime *, const SvLuaGameSnapshot *);
SvLuaStatus sv_lua_game_cast_context(SvLuaRuntime *, int book_slot, int limit);
SvLuaStatus sv_lua_game_book(SvLuaRuntime *, int slot, int sval, int pval,
                            int *ids, size_t capacity, size_t *count);
SvLuaStatus sv_lua_game_spell_short_name(SvLuaRuntime *, int spell, char *out, size_t capacity);
SvLuaStatus sv_lua_game_spell(SvLuaRuntime *, int spell, int book_slot,
                             int limit, SvLuaGameSpell *);
/* Query suspends at the real confirmation callback. Resume executes it with
 * the caller's answer; FALSE remains value0, not cancellation of the cast. */
SvLuaStatus sv_lua_game_extra(SvLuaRuntime *, int spell, bool answered,
                             bool answer, SvLuaGamePrompt *);
SvLuaStatus sv_lua_game_item(SvLuaRuntime *, int spell, SvLuaGamePrompt *);
SvLuaStatus sv_lua_game_item_ok(SvLuaRuntime *, int spell, int slot, bool *);
SvLuaStatus sv_lua_game_mimic(SvLuaRuntime *, int bit_index, SvLuaGameSpell *);
SvLuaStatus sv_lua_game_rune(SvLuaRuntime *, uint32_t u, SvLuaGameRune *);
SvLuaStatus sv_lua_game_chat(SvLuaRuntime *, int spell, int book_slot,
                            SvLuaGameChat *);
/* Implements DISCRETE_SPELL_SYSTEM name/tier/priority selection in carried
 * and equipped slot order. Success with no match sets spell and book to -1. */
SvLuaStatus sv_lua_game_find(SvLuaRuntime *, const char *name, int limit,
                            int *spell, int *book);
/* Same production name/tier rules, restricted to a server-supplied book. */
SvLuaStatus sv_lua_game_find_book(SvLuaRuntime *, const char *name, int limit, int book_slot,
                                 int *spell, int *book);
#endif
