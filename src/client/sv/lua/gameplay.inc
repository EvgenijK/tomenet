/* C024: main-thread gameplay view over the real shipped Lua. The C adapter
 * owns prompts and copied values; no legacy player, inventory or Term exists. */
#include <strings.h>
#include <ctype.h>
/* Intentional SV-local copies of common/tables.c: retaining isolated linkage. */
static const unsigned char game_mag_fail[38] = {
    99,99,99,99,99,50,30,20,15,12,11,10,9,8,7,6,6,5,5,5,4,4,4,4,
    3,3,2,2,2,2,1,1,1,1,1,0,0,0
};
static const unsigned char game_mag_stat[38] = {
    0,0,0,1,1,1,2,2,3,3,4,4,5,6,7,8,9,10,11,12,13,14,16,18,
    21,24,27,30,33,36,39,42,45,48,51,54,57,60
};
unsigned sv_lua_game_level_flags(void);
static void game_field(lua_State *L, int table, const char *name)
{
    if (table < 0) table = lua_gettop(L) + table + 1;
    lua_pushstring(L, name); lua_rawget(L, table);
}
static void game_set_number(lua_State *L, const char *name, long value)
{ lua_pushstring(L, name); lua_pushnumber(L, value); lua_rawset(L, -3); }
static long game_constant(lua_State *L, const char *name)
{
    raw_global(L, name);
    if (lua_type(L, -1) != LUA_TNUMBER) lua_error(L, "Missing gameplay constant");
    long value = lua_tonumber(L, -1); lua_pop(L, 1); return value;
}
static void game_function(lua_State *L, const char *name)
{
    raw_global(L, name);
    if (!lua_isfunction(L, -1)) lua_error(L, "Missing gameplay function");
}
static long game_number_call(lua_State *L, const char *name, const long *args, int count)
{
    game_function(L, name);
    for (int i = 0; i < count; ++i) lua_pushnumber(L, args[i]);
    lua_rawcall(L, count, 1);
    if (lua_type(L, -1) != LUA_TNUMBER && !lua_isnil(L, -1))
        lua_error(L, "Invalid gameplay number");
    long result = lua_tonumber(L, -1); lua_pop(L, 1); return result;
}
static void game_copy(lua_State *L, char *out, size_t capacity)
{
    if (lua_type(L, -1) != LUA_TSTRING || lua_strlen(L, -1) >= capacity)
        lua_error(L, "Invalid or oversized gameplay text");
    memcpy(out, lua_tostring(L, -1), lua_strlen(L, -1) + 1);
}
static void game_append(lua_State *L, char *out, size_t capacity, const char *text, const char *separator)
{
    size_t size = strlen(out), extra = strlen(text), sep = size ? strlen(separator) : 0;
    if (size + sep + extra >= capacity) lua_error(L, "Gameplay text exceeds capacity");
    if (sep) memcpy(out + size, separator, sep);
    memcpy(out + size + sep, text, extra + 1);
}
static void game_spell_table(lua_State *L, int spell)
{
    SvLuaRuntime *r = owner(L);
    if (spell < 0 || (size_t)spell >= r->spell_count) lua_error(L, "Invalid gameplay spell identity");
    raw_global(L, "__tmp_spells");
    if (!lua_istable(L, -1)) lua_error(L, "Missing gameplay spell table");
    lua_rawgeti(L, -1, spell); lua_remove(L, -2);
    if (!lua_istable(L, -1)) lua_error(L, "Missing gameplay spell record");
}
static bool game_read_item(SvLuaRuntime *r, int slot, SvLuaGameItem *item)
{ return r->game_set && r->game.read_item && r->game.read_item(r->game.item_context, slot, item); }
static int game_inventory(lua_State *L)
{
    SvLuaRuntime *r = owner(L); SvLuaGameItem item;
    int slot = (int)luaL_check_number(L, 2);
    if (!game_read_item(r, slot, &item)) lua_error(L, "Gameplay inventory identity is unavailable");
    int which = (int)lua_tonumber(L, 3);
    lua_pushnumber(L, which == -1 ? item.sval : which == -2 ? item.pval :
        which >= 1 && which <= 9 ? item.xtra[which - 1] : 0);
    return 1;
}
static int game_sval(lua_State *L) { lua_settop(L, 2); lua_pushnumber(L, -1); return game_inventory(L); }
static int game_pval(lua_State *L) { lua_settop(L, 2); lua_pushnumber(L, -2); return game_inventory(L); }
static int game_school(lua_State *L)
{
    SvLuaRuntime *r = owner(L); long id = luaL_check_number(L, 1);
    if (id < 0 || (size_t)id >= r->school_count) lua_error(L, "Invalid gameplay school identity");
    lua_newtable(L); game_set_number(L, "skill", r->schools[id].skill);
    lua_pushstring(L, "name"); lua_pushstring(L, r->schools[id].name); lua_rawset(L, -3);
    return 1;
}
static long game_skill_scale(int32_t value,long scale)
{
    /* Preserve skills.c:48's early /10 truncation before scale multiplication. */
    return ((value/10)*(scale*100)/5000)/100;
}
/* Local adaptation of lua_bind.c:67, including exact integer rounding. */
static int game_level(lua_State *L)
{
    SvLuaRuntime *r = owner(L);
    int s = (int)luaL_check_number(L, 2);
    long lvl = luaL_check_number(L, 3), max = luaL_check_number(L, 4);
    long min = luaL_check_number(L, 5), bonus = luaL_check_number(L, 6);
    if (s < 0 || (size_t)s >= r->spell_count) lua_error(L, "Invalid level spell");
    int skill = (int)game_constant(L, "SKILL_SPELL");
    long step = game_constant(L, "SKILL_STEP"), maximum = game_constant(L, "SKILL_MAX");
    if (skill < 0 || skill >= SV_LUA_GAME_SKILLS || !r->game.skill_available[skill])
        lua_error(L, "Spell power skill is unavailable");
    long power = game_skill_scale(r->game.skills[skill],4000);
    long tmp = lvl - (r->spells[s].skill_level - 1) * (step / 10);
    unsigned flags = sv_lua_game_level_flags();
    if (flags & 1u) {
        if (tmp >= step / 10) {
            if (r->spells[s].spell_power) tmp += tmp * power / 10000;
            tmp += bonus;
        }
        if ((flags & 2u) && r->game_limit > 0 && tmp > r->game_limit * (step / 10))
            tmp = r->game_limit * (step / 10);
        tmp = tmp * (max * (step / 10)) / (maximum / 10);
        if (tmp < 0) tmp -= step / 10 - 1;
        lvl = tmp / (step / 10);
        if (lvl < min) lvl = min;
    } else {
        lvl = tmp * (max * (step / 10)) / (maximum / 10) / (step / 10);
        if (tmp < 0 && tmp % 100) --lvl;
        if (lvl < min) lvl = min;
        else if (lvl > 0) {
            tmp += bonus;
            lvl = tmp * (max * (step / 10)) / (maximum / 10) / (step / 10);
            if (r->spells[s].spell_power) lvl = lvl * (100 + power / 100) / 100;
        }
        if ((flags & 2u) && r->game_limit > 0 && lvl > r->game_limit) lvl = r->game_limit;
    }
    lua_pushnumber(L, lvl); return 1;
}
static int game_chance(lua_State *L)
{
    SvLuaRuntime *r = owner(L);
    long chance = luaL_check_number(L, 2), level = luaL_check_number(L, 3);
    long required = luaL_check_number(L, 4); int stat = (int)luaL_check_number(L, 7);
    if (!r->game.stats_available || stat < 0 || stat >= 6 ||
        r->game.stat_index[stat] < 0 || r->game.stat_index[stat] >= 38)
        lua_error(L, "Gameplay statistic is unavailable");
    int index = r->game.stat_index[stat];
    if (chance > 100) chance -= 256;
    chance -= 3 * (level - required);
    chance -= game_mag_stat[index] - 3;
    if (chance < 0) chance = 0;
    if (chance < game_mag_fail[index]) chance = game_mag_fail[index];
    if (r->game.stun > 50) chance += 25;
    else if (r->game.stun) chance += 15;
    if (r->game.icky_wield) chance += 15;
    if (chance > 95) chance = 95;
    lua_pushnumber(L, chance); return 1;
}
static int game_check(lua_State *L)
{
    SvLuaRuntime *r = owner(L); SvLuaGamePrompt *out = r->game_prompt;
    if (!out || out->needed) lua_error(L, "Unsupported nested gameplay prompt");
    const char *prompt = luaL_check_string(L, 1);
    if (!text_copy(out->prompt, sizeof(out->prompt), prompt)) lua_error(L, "Gameplay prompt is too long");
    out->needed = true; out->default_yes = lua_tonumber(L, 2) != 0;
    if (!r->game_answered) { r->game_pending = true; lua_error(L, "SV gameplay confirmation pending"); }
    lua_pushnumber(L, r->game_answer ? 1 : 0); return 1;
}
static int game_send_message(lua_State *L)
{
    SvLuaRuntime *r = owner(L);
    if (!r->game_chat || r->game_chat->count >= SV_LUA_GAME_CHAT_LINES)
        lua_error(L, "Gameplay chat output is unavailable or full");
    game_copy(L, r->game_chat->lines[r->game_chat->count], SV_LUA_GAME_TEXT);
    ++r->game_chat->count; return 0;
}
static void game_bind(lua_State *L)
{
    lua_register(L, "school", game_school);
    lua_register(L, "get_inven_sval", game_sval); lua_register(L, "get_inven_pval", game_pval);
    lua_register(L, "get_inven_xtra", game_inventory);
    lua_register(L, "lua_get_level", game_level); lua_register(L, "lua_spell_chance", game_chance);
    lua_register(L, "get_check2", game_check); lua_register(L, "get_check", game_check);
    lua_register(L, "Send_msg", game_send_message);
    lua_newtable(L);
    for (int i = 0; i < 38; ++i) { lua_pushnumber(L, game_mag_stat[i]); lua_rawseti(L, -2, i + 1); }
    lua_setglobal(L, "adj_mag_stat");
    lua_newtable(L);
    for (int i = 0; i < 38; ++i) { lua_pushnumber(L, game_mag_fail[i]); lua_rawseti(L, -2, i + 1); }
    lua_setglobal(L, "adj_mag_fail");
}
typedef struct {
    SvLuaRuntime *runtime;
    int spell, slot, sval, pval, limit;
    uint32_t u;
    int *ids; size_t capacity, *count;
    void *output;
    bool answered, answer;
} GameRequest;
typedef int (*GameOperation)(lua_State *);
static SvLuaStatus game_run(SvLuaRuntime *r, GameOperation operation, GameRequest *request)
{
    if (!sv_lua_ready(r) || !r->game_set) return SV_LUA_NOT_READY;
    int top = lua_gettop(r->state);
    r->game_call = true; r->game_pending = false;
    r->game_diagnostic[0] = 0;
    lua_pushcfunction(r->state, operation); lua_pushuserdata(r->state, request);
    int error = lua_call(r->state, 1, 0);
    lua_settop(r->state, top);
    bool pending = r->game_pending;
    r->game_call = r->game_pending = false;
    r->game_prompt = NULL; r->game_chat = NULL;
    return !error || pending ? SV_LUA_OK : SV_LUA_INVALID;
}
static GameRequest *game_request(lua_State *L) { return lua_touserdata(L, 1); }
static int game_set_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaRuntime *r = q->runtime;
    const SvLuaGameSnapshot *s = &r->game;
    lua_newtable(L);
    game_set_number(L, "prace", s->race); game_set_number(L, "pclass", s->class_id);
    game_set_number(L, "lev", s->level); game_set_number(L, "stun", s->stun);
    game_set_number(L, "blind", s->blind); game_set_number(L, "confused", s->confused);
    game_set_number(L, "icky_wield", s->icky_wield);
    /* These fields have no baseline receive assignment and remain zero unless
     * supplied explicitly by a session provider. They are not demo values. */
    game_set_number(L, "grace", s->piety); game_set_number(L, "antimagic", s->antimagic);
    game_set_number(L, "anti_magic", s->anti_magic); game_set_number(L, "admin_dm", s->admin_dm);
    if (s->mana_available) { game_set_number(L, "cmp", s->mana); game_set_number(L, "csp", s->mana); }
    if (s->hp_available) { game_set_number(L, "chp", s->hp); game_set_number(L, "mhp", s->maximum_hp); }
    lua_pushstring(L, "s_info"); lua_newtable(L);
    for (int i = 0; i < SV_LUA_GAME_SKILLS; ++i) if (s->skill_available[i]) {
        lua_newtable(L); game_set_number(L, "value", s->skills[i]); lua_rawseti(L, -2, i + 1);
    }
    lua_rawset(L, -3);
    const char *stat_names[] = {"stat_ind", "stat_use"};
    for (int k = 0; k < 2; ++k) {
        lua_pushstring(L, stat_names[k]); lua_newtable(L);
        if (s->stats_available) for (int i = 0; i < 6; ++i) {
            lua_pushnumber(L, k ? s->stat_use[i] : s->stat_index[i]); lua_rawseti(L, -2, i + 1);
        }
        lua_rawset(L, -3);
    }
    lua_pushvalue(L, -1); lua_setglobal(L, "player");
    lua_newtable(L); lua_pushvalue(L, -2); lua_rawseti(L, -2, 1);
    lua_pushvalue(L, -2); lua_rawseti(L, -2, 2); lua_setglobal(L, "Players_real");
    lua_pop(L, 1);
    global_number(L, "hack_force_spell_level", r->game_limit);
    global_number(L, "__cur_inven_slot", r->game_cast_slot);
    return 0;
}
SvLuaStatus sv_lua_game_set(SvLuaRuntime *r, const SvLuaGameSnapshot *snapshot)
{
    if (!r || !snapshot || !sv_lua_ready(r)) return SV_LUA_NOT_READY;
    if (!r->game_set || r->game.generation != snapshot->generation) {
        r->game_cast_slot = -1; r->game_cast_limit = r->game_limit = 0;
    }
    r->game = *snapshot; r->game_set = true;
    GameRequest q = {.runtime = r};
    SvLuaStatus result = game_run(r, game_set_operation, &q);
    if (result != SV_LUA_OK) r->game_set = false;
    return result;
}
static void game_context(SvLuaRuntime *r, int slot, int limit)
{
    r->game_limit = limit < 0 ? 0 : limit > 99 ? 99 : limit;
    global_number(r->state, "hack_force_spell_level", r->game_limit);
    global_number(r->state, "__cur_inven_slot", slot);
}
static int game_book_operation(lua_State *L)
{
    GameRequest *q = game_request(L);
    long args[] = {q->slot, q->sval};
    long count = game_number_call(L, "book_spells_num2", args, 2);
    if (count < 0 || (size_t)count > q->capacity) lua_error(L, "Book exceeds gameplay capacity");
    for (int i = 0; i < count; ++i) {
        long pick[] = {q->slot, q->sval, q->pval, i};
        q->ids[i] = (int)game_number_call(L, "spell_x2", pick, 4);
        if (q->ids[i] < 0 || (size_t)q->ids[i] >= q->runtime->spell_count)
            lua_error(L, "Invalid book spell identity");
    }
    *q->count = (size_t)count; return 0;
}
SvLuaStatus sv_lua_game_book(SvLuaRuntime *r, int slot, int sval, int pval,
                            int *ids, size_t capacity, size_t *count)
{
    if (!ids || !count) return SV_LUA_INVALID;
    *count = 0;
    GameRequest q = {.runtime=r,.slot=slot,.sval=sval,.pval=pval,.ids=ids,.capacity=capacity,.count=count};
    return game_run(r, game_book_operation, &q);
}
static int game_short_name_operation(lua_State *L)
{
    GameRequest *q = game_request(L);
    game_spell_table(L, q->spell);
    game_field(L, -1, "name2");
    game_copy(L, q->output, q->capacity);
    return 0;
}
SvLuaStatus sv_lua_game_spell_short_name(SvLuaRuntime *r, int spell, char *out, size_t capacity)
{
    if (!out || !capacity) return SV_LUA_INVALID;
    GameRequest q = {.runtime=r,.spell=spell,.output=out,.capacity=capacity};
    return game_run(r, game_short_name_operation, &q);
}
static bool game_affect(lua_State *L,int spell,const char *property,bool default_value)
{
    game_function(L,"check_affect");lua_pushnumber(L,spell);lua_pushstring(L,property);
    lua_pushnumber(L,default_value?1:0);lua_rawcall(L,3,1);
    bool result=lua_tonumber(L,-1)!=0;lua_pop(L,1);return result;
}
static void game_descriptions(lua_State *L, int spell, SvLuaGameSpell *out)
{
    game_spell_table(L, spell);
    game_field(L, -1, "desc");
    if (lua_type(L, -1) == LUA_TSTRING) game_copy(L, out->description, sizeof(out->description));
    else if (lua_istable(L, -1)) {
        for (int i = 1; ; ++i) {
            lua_rawgeti(L, -1, i);
            if (lua_isnil(L, -1)) { lua_pop(L, 1); break; }
            char line[SV_LUA_GAME_TEXT]; game_copy(L, line, sizeof(line));
            game_append(L, out->description, sizeof(out->description), line, "\n"); lua_pop(L, 1);
        }
    } else lua_error(L, "Invalid spell description");
    lua_pop(L, 1);
    game_field(L, -1, "extra"); out->has_extra = !lua_isnil(L, -1); lua_pop(L, 1);
    game_field(L, -1, "get_item"); out->has_item = !lua_isnil(L, -1); lua_pop(L, 1);
    lua_pop(L, 1);
    raw_global(L, "__spell_school"); lua_rawgeti(L, -1, spell);
    if (!lua_istable(L, -1)) lua_error(L, "Invalid spell schools");
    for (int i = 1; ; ++i) {
        lua_rawgeti(L, -1, i);
        if (lua_isnil(L, -1)) { lua_pop(L, 1); break; }
        int id = (int)lua_tonumber(L, -1); lua_pop(L, 1);
        SvLuaRuntime *r = owner(L);
        if (id < 0 || (size_t)id >= r->school_count) lua_error(L, "Invalid spell school");
        game_append(L, out->schools, sizeof(out->schools), r->schools[id].name, "/");
    }
    lua_pop(L, 2);
    if(game_affect(L,spell,"piety",false))
        game_append(L,out->description,sizeof(out->description),"It uses piety to cast.","\n");
    if(!game_affect(L,spell,"blind",true))
        game_append(L,out->description,sizeof(out->description),"It is castable even while blinded.","\n");
    if(!game_affect(L,spell,"confusion",true))
        game_append(L,out->description,sizeof(out->description),"It is castable even while confused.","\n");
}
static int game_spell_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaRuntime *r = q->runtime;
    SvLuaGameSpell *out = q->output;
    game_context(r, q->slot, q->limit);
    game_spell_table(L, q->spell); lua_pop(L, 1);
    out->id = q->spell;
    if (!text_copy(out->name, sizeof(out->name), r->spells[q->spell].name)) lua_error(L, "Spell name too long");
    game_descriptions(L, q->spell, out);
    if (!r->game.player_available) return 0;
    long ok[] = {0, q->spell};
    out->usable = game_number_call(L, "is_ok_spell", ok, 2) != 0;
    out->eligibility_available = true;
    long direction[] = {q->spell};
    out->needs_direction = game_number_call(L, "pre_exec_spell_dir", direction, 1) != 0;
    long level[] = {0, q->spell, 50, -50};
    out->level = (int)game_number_call(L, "get_level", level, 4);
    long params[] = {0, q->spell, q->slot};
    out->cost = (int)game_number_call(L, "get_mana", params, 3);
    if (r->game.stats_available) {
        out->fail = (int)game_number_call(L, "spell_chance", params, 3);
        out->numbers_available = true;
    }
    return 0;
}
static int game_info_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaGameSpell *out = q->output;
    game_context(q->runtime, q->slot, q->limit);
    raw_global(L, "__spell_info"); lua_rawgeti(L, -1, q->spell); lua_remove(L, -2);
    if (!lua_isfunction(L, -1)) lua_error(L, "Missing spell info");
    lua_rawcall(L, 0, 1); game_copy(L, out->info, sizeof(out->info)); lua_pop(L, 1);
    out->info_available = true; return 0;
}
SvLuaStatus sv_lua_game_spell(SvLuaRuntime *r, int spell, int slot, int limit, SvLuaGameSpell *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    GameRequest q = {.runtime=r,.spell=spell,.slot=slot,.limit=limit,.output=out};
    SvLuaStatus result = game_run(r, game_spell_operation, &q);
    if (result == SV_LUA_OK && out->eligibility_available)
        (void)game_run(r, game_info_operation, &q); /* Optional unavailable info remains explicit. */
    if (r && r->state) game_context(r, r->game_cast_slot, r->game_cast_limit);
    return result;
}
static int game_extra_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaRuntime *r = q->runtime;
    SvLuaGamePrompt *out = q->output;
    game_spell_table(L, q->spell); game_field(L, -1, "extra");
    if (lua_isnil(L, -1)) return 0;
    if (!lua_isfunction(L, -1)) lua_error(L, "Unsupported spell extra callback");
    game_context(r, r->game_cast_slot, r->game_cast_limit);
    r->game_prompt = out; r->game_answered = q->answered; r->game_answer = q->answer;
    lua_rawcall(L, 0, 1);
    if (lua_type(L, -1) != LUA_TNUMBER && !lua_isnil(L, -1)) lua_error(L, "Invalid extra result");
    out->value = (int)lua_tonumber(L, -1); return 0;
}
SvLuaStatus sv_lua_game_extra(SvLuaRuntime *r, int spell, bool answered, bool answer, SvLuaGamePrompt *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    GameRequest q = {.runtime=r,.spell=spell,.answered=answered,.answer=answer,.output=out};
    return game_run(r, game_extra_operation, &q);
}
static int game_item_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaGamePrompt *out = q->output;
    game_spell_table(L, q->spell); game_field(L, -1, "get_item");
    if (lua_isnil(L, -1)) return 0;
    if (!lua_istable(L, -1)) lua_error(L, "Unsupported spell item callback");
    out->needed = true;
    game_field(L, -1, "prompt"); game_copy(L, out->prompt, sizeof(out->prompt)); lua_pop(L, 1);
    game_field(L, -1, "inven"); out->inventory = lua_tonumber(L, -1) != 0; lua_pop(L, 1);
    game_field(L, -1, "equip"); out->equipment = lua_tonumber(L, -1) != 0; lua_pop(L, 1);
    game_field(L, -1, "floor"); out->floor = lua_tonumber(L, -1) != 0; lua_pop(L, 1);
    return 0;
}
SvLuaStatus sv_lua_game_item(SvLuaRuntime *r, int spell, SvLuaGamePrompt *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    GameRequest q = {.runtime=r,.spell=spell,.output=out};
    return game_run(r, game_item_operation, &q);
}
static int game_item_ok_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaGameItem item;
    if (!game_read_item(q->runtime, q->slot, &item)) lua_error(L, "Item callback identity is unavailable");
    game_context(q->runtime, q->runtime->game_cast_slot, q->runtime->game_cast_limit);
    game_spell_table(L, q->spell); game_field(L, -1, "get_item");
    if (!lua_istable(L, -1)) lua_error(L, "Missing item callback");
    game_field(L, -1, "get");
    if (lua_type(L, -1) == LUA_TNUMBER) *(bool *)q->output = item.tval == lua_tonumber(L, -1);
    else if (lua_isfunction(L, -1)) {
        lua_newtable(L); game_set_number(L, "tval", item.tval); game_set_number(L, "sval", item.sval);
        game_set_number(L, "pval", item.pval); game_set_number(L, "weight", item.weight);
        game_set_number(L, "number", item.number);
        lua_rawcall(L, 1, 1); *(bool *)q->output = lua_tonumber(L, -1) != 0;
    } else lua_error(L, "Unsupported spell item tester");
    return 0;
}
SvLuaStatus sv_lua_game_item_ok(SvLuaRuntime *r, int spell, int slot, bool *out)
{
    if (!out) return SV_LUA_INVALID;
    *out = false;
    GameRequest q = {.runtime=r,.spell=spell,.slot=slot,.output=out};
    return game_run(r, game_item_ok_operation, &q);
}
static int game_chat_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaRuntime *r = q->runtime;
    r->game_chat = q->output; game_context(r, q->slot, 0);
    game_function(L, "print_spell_chat"); lua_pushnumber(L, q->spell); lua_pushnumber(L, q->slot); lua_rawcall(L, 2, 0);
    game_function(L, "print_spell_desc_chat"); lua_pushnumber(L, q->spell); lua_rawcall(L, 1, 0);
    return 0;
}
SvLuaStatus sv_lua_game_chat(SvLuaRuntime *r, int spell, int slot, SvLuaGameChat *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    GameRequest q = {.runtime=r,.spell=spell,.slot=slot,.output=out};
    SvLuaStatus result = game_run(r, game_chat_operation, &q);
    if (result != SV_LUA_OK) out->count = 0;
    if (r && r->state) game_context(r, r->game_cast_slot, r->game_cast_limit);
    return result;
}
static void game_rune_entry(lua_State *L,const char *table,uint32_t key)
{
    raw_global(L,table);
    if(!lua_istable(L,-1))lua_error(L,"Missing rune grammar table");
    lua_pushnumber(L,(long)key);lua_rawget(L,-2);lua_remove(L,-2);
    if(!lua_istable(L,-1))lua_error(L,"Missing rune grammar entry");
}
static void game_rune_name(lua_State *L,const char *table,uint32_t key,char *out,size_t capacity)
{
    game_rune_entry(L,table,key);lua_rawgeti(L,-1,1);
    game_copy(L,out,capacity);lua_pop(L,2);
}
static int game_rune_index(lua_State *L,uint32_t bits,int maximum)
{
    if(!bits)return -1;
    if(bits&(bits-1))lua_error(L,"Rune component contains multiple choices");
    for(int i=0;i<maximum;++i)if(bits==(UINT32_C(1)<<i))return i;
    lua_error(L,"Rune component choice is out of range");return -1;
}
static void game_rune_composition(lua_State *L,GameRequest *q,SvLuaGameRune *out)
{
    out->code=q->u;
    out->selected_runes[0]=game_rune_index(L,q->u&255,SV_LUA_GAME_RUNES);
    out->selected_runes[1]=game_rune_index(L,(q->u>>8)&255,SV_LUA_GAME_RUNES);
    out->selected_mode=game_rune_index(L,(q->u>>16)&255,8);
    out->selected_type=game_rune_index(L,q->u>>24,7);
    for(int slot=0;slot<2;++slot)for(int i=0;i<SV_LUA_GAME_RUNES;++i) {
        SvLuaGameRuneRow *row=&out->runes[slot][i];
        uint32_t key=UINT32_C(1)<<i;row->bit=key<<(slot*8);
        game_rune_entry(L,"R",key);lua_rawgeti(L,-1,1);
        game_copy(L,row->name,sizeof(row->name));lua_pop(L,1);
        lua_rawgeti(L,-1,2);
        if(lua_type(L,-1)!=LUA_TNUMBER)lua_error(L,"Rune skill identity is unavailable");
        int skill=(int)lua_tonumber(L,-1);lua_pop(L,2);
        if(skill<0||skill>=SV_LUA_GAME_SKILLS)lua_error(L,"Rune skill identity is out of range");
        row->skill_available=q->runtime->game.skill_available[skill];
        if(row->skill_available)row->skill=q->runtime->game.skills[skill];
        if(slot==1&&out->selected_runes[0]>=0) {
            uint32_t element=(q->u&255)|key;
            game_rune_name(L,"P",element,row->element,sizeof(row->element));
        }
        if(out->selected_runes[slot]==i)
            text_copy(out->selected_rune_names[slot],sizeof(out->selected_rune_names[slot]),row->name);
    }
    if(out->selected_runes[0]>=0&&out->selected_runes[1]>=0)
        text_copy(out->element,sizeof(out->element),out->runes[1][out->selected_runes[1]].element);
    if(out->selected_mode>=0)
        game_rune_name(L,"M",q->u&UINT32_C(0x00ff0000),out->selected_mode_name,sizeof(out->selected_mode_name));
    if(out->selected_type>=0)
        game_rune_name(L,(q->u&UINT32_C(0x00100000))?"E":"T",q->u&UINT32_C(0xff000000),
            out->selected_type_name,sizeof(out->selected_type_name));
}
/* This is the shipped rcraft_prt Info formatting over typed, evaluated values.
 * It never parses rendered Lua/English text to recover numeric columns. */
static void game_rune_info(uint32_t code,SvLuaGameRuneRow *row)
{
    bool enhanced=(code&UINT32_C(0x00100000))!=0;
    switch(code&UINT32_C(0xff000000)) {
    case UINT32_C(0x01000000):
        snprintf(row->info,sizeof(row->info),"dam %dd%d",row->dice,row->sides);break;
    case UINT32_C(0x02000000):
        if(enhanced)snprintf(row->info,sizeof(row->info),"dam %d dur %d",row->damage,row->duration);
        else snprintf(row->info,sizeof(row->info),"dam %d rad %d dur %d",row->damage,row->radius,row->duration);
        break;
    case UINT32_C(0x04000000):
        snprintf(row->info,sizeof(row->info),"dam %d rad %d",row->damage,row->radius);break;
    case UINT32_C(0x08000000):
        snprintf(row->info,sizeof(row->info),"dam %d rad %d dur %d",row->damage,row->radius,row->duration);break;
    case UINT32_C(0x10000000):
        snprintf(row->info,sizeof(row->info),"dam %dd%d%s rad %d",row->dice,row->sides,enhanced?" (x3)":"",row->radius);break;
    case UINT32_C(0x20000000):
        if(enhanced)snprintf(row->info,sizeof(row->info),"dam %dd%d rad %d",row->dice,row->sides,row->radius);
        else snprintf(row->info,sizeof(row->info),"dam %d (x3) rad %d",row->damage,row->radius);
        break;
    case UINT32_C(0x40000000):
        if(enhanced)snprintf(row->info,sizeof(row->info),"dam %d dur %d backlash 20%%",row->damage,row->duration);
        else snprintf(row->info,sizeof(row->info),"dam %dd%d (x2) backlash 10%%",row->dice,row->sides);
        break;
    }
}
static int game_rune_numbers(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaGameRuneRow *row = q->output;
    long one[] = {(long)q->u}, skill[] = {0, (long)q->u};
    long required = game_number_call(L, "rspell_level", one, 1);
    row->required_level=(int)required;
    long value = game_number_call(L, "rspell_skill", skill, 2);
    long ability[] = {value, required};
    row->level = (int)game_number_call(L, "rspell_ability", ability, 2);
    long cost[] = {(long)q->u, value};
    row->cost = (int)game_number_call(L, "rspell_cost", cost, 2);
    if (!q->runtime->game.stats_available || !q->runtime->game.mana_available)
        lua_error(L, "Rune statistics are unavailable");
    game_function(L, "rspell_failure"); raw_global(L, "player");
    lua_pushnumber(L, (long)q->u); lua_pushnumber(L, row->level); lua_pushnumber(L, row->cost);
    lua_rawcall(L, 4, 1); row->fail = (int)lua_tonumber(L, -1); lua_pop(L, 1);
    game_function(L, "rspell_damage"); lua_pushnumber(L, (long)q->u); lua_pushnumber(L, value);
    lua_rawcall(L, 2, 3);
    long dice = lua_tonumber(L, -3), sides = lua_tonumber(L, -2), damage = lua_tonumber(L, -1);
    lua_pop(L, 3);
    long radius = game_number_call(L, "rspell_radius", cost, 2);
    long duration = game_number_call(L, "rspell_duration", cost, 2);
    row->dice=(int)dice;row->sides=(int)sides;row->damage=(int)damage;
    row->radius=(int)radius;row->duration=(int)duration;
    if((q->u&UINT32_C(0x40100000))==UINT32_C(0x40100000)&&
       q->runtime->game.mana>row->cost)row->damage=q->runtime->game.mana;
    game_rune_info(q->u,row);
    snprintf(row->detail, sizeof(row->detail), "Level %d  Cost %d  Fail %d%%  Damage %dd%d / %d  Radius %d  Duration %d",
        row->level, row->cost, row->fail, row->dice, row->sides, row->damage, row->radius, row->duration);
    row->numbers_available = true; return 0;
}
static int game_rune_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaGameRune *out = q->output;
    long args[] = {(long)q->u};
    game_rune_composition(L,q,out);
    out->done = game_number_call(L, "rcraft_end", args, 1) != 0;
    out->needs_direction = game_number_call(L, "rcraft_dir", args, 1) != 0;
    if (out->done) return 0;
    game_function(L, "rcraft_com"); lua_pushnumber(L, (long)q->u); lua_rawcall(L, 1, 1);
    game_copy(L, out->prompt, sizeof(out->prompt)); lua_pop(L, 1);
    long maximum = game_number_call(L, "rcraft_max", args, 1);
    if (maximum < 0 || maximum >= SV_LUA_GAME_ROWS) lua_error(L, "Invalid rune row count");
    out->count = (size_t)maximum + 1;
    for (size_t i = 0; i < out->count; ++i) {
        SvLuaGameRuneRow *row = &out->rows[i];
        long choose[] = {(long)q->u, (long)i};
        row->bit = (uint32_t)game_number_call(L, "rcraft_bit", choose, 2);
        bool type = (q->u & UINT32_C(0x00ff0000)) != 0;
        bool mode = !type && (q->u & UINT32_C(0x0000ff00)) != 0;
        const char *table = type ? (q->u & UINT32_C(0x00100000) ? "E" : "T") : mode ? "M" : "R";
        uint32_t key = type || mode ? row->bit : UINT32_C(1) << i;
        raw_global(L, table); lua_pushnumber(L, (long)key); lua_rawget(L, -2);
        if (!lua_istable(L, -1)) lua_error(L, "Missing rune grammar row");
        lua_rawgeti(L, -1, 1); game_copy(L, row->name, sizeof(row->name)); lua_pop(L, 1);
        if(!type&&!mode) {
            int slot=(q->u&255)?1:0;
            row->skill=out->runes[slot][i].skill;
            row->skill_available=out->runes[slot][i].skill_available;
            text_copy(row->element,sizeof(row->element),out->runes[slot][i].element);
        }
        if (mode) {
            long values[7];
            for (int j = 0; j < 7; ++j) {
                lua_rawgeti(L, -1, j + 2);
                if(lua_type(L,-1)!=LUA_TNUMBER)lua_error(L,"Rune mode coefficient is unavailable");
                values[j] = lua_tonumber(L, -1); lua_pop(L, 1);
            }
            row->level=(int)values[0];row->cost_percent=(int)values[1]*10;
            row->fail_adjustment=(int)values[2];row->damage_percent=(int)values[3]*10;
            row->radius_adjustment=(int)values[4];row->duration_percent=(int)values[5]*10;
            row->energy_percent=(int)values[6]*10;row->modifiers_available=true;
            snprintf(row->detail, sizeof(row->detail), "Level %+ld  Cost %ld%%  Fail %+ld%%  Damage %ld%%  Radius %+ld  Duration %ld%%  Energy %ld%%",
                values[0], values[1] * 10, values[2], values[3] * 10, values[4], values[5] * 10, values[6] * 10);
        }
        lua_pop(L, 2);
        if (type) {
            GameRequest numbers = {.runtime=q->runtime,.u=q->u | row->bit,.output=row};
            int top = lua_gettop(L);
            lua_pushcfunction(L, game_rune_numbers); lua_pushuserdata(L, &numbers);
            (void)lua_call(L, 1, 0); lua_settop(L, top);
        }
    }
    return 0;
}
SvLuaStatus sv_lua_game_rune(SvLuaRuntime *r, uint32_t u, SvLuaGameRune *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    out->selected_runes[0]=out->selected_runes[1]=out->selected_mode=out->selected_type=-1;
    GameRequest q = {.runtime=r,.u=u,.output=out};
    return game_run(r, game_rune_operation, &q);
}
static int game_mimic_operation(lua_State *L)
{
    GameRequest *q = game_request(L); SvLuaRuntime *r = q->runtime;
    SvLuaGameSpell *out = q->output;
    if (q->spell < 0 || q->spell >= 128) lua_error(L, "Invalid mimic power identity");
    int intelligence = r->game.stats_available ? r->game.stat_use[1] : 0;
    int dexterity = r->game.stats_available ? r->game.stat_use[3] : 0;
    long skill_id = game_constant(L, "SKILL_MIMIC");
    long scale = skill_id >= 0 && skill_id < SV_LUA_GAME_SKILLS && r->game.skill_available[skill_id] ?
        game_skill_scale(r->game.skills[skill_id],100) : 0;
    game_function(L, "get_monster_spell_info");
    long args[] = {-1, q->spell, intelligence, dexterity, scale};
    for (int i = 0; i < 5; ++i) lua_pushnumber(L, args[i]);
    lua_rawcall(L, 5, 1);
    char text[512]; game_copy(L, text, sizeof(text)); lua_pop(L, 1);
    char *dir = strstr(text, "_d"), *level = strstr(text, "_l"), *mana = strstr(text, "_m"), *fail = strstr(text, "_f");
    if (!dir || !level || !mana || !fail) lua_error(L, "Invalid mimic metadata");
    *dir = 0;
    if (!text_copy(out->name, sizeof(out->name), text)) lua_error(L, "Mimic name is too long");
    out->id=q->spell; out->needs_direction=atoi(dir+2)!=0;
    out->level=atoi(level+2); out->cost=atoi(mana+2); out->fail=atoi(fail+2);
    out->numbers_available=r->game.stats_available;
    out->info_available=true; return 0;
}
SvLuaStatus sv_lua_game_mimic(SvLuaRuntime *r, int bit_index, SvLuaGameSpell *out)
{
    if (!out) return SV_LUA_INVALID;
    memset(out, 0, sizeof(*out));
    GameRequest q={.runtime=r,.spell=bit_index,.output=out};
    return game_run(r,game_mimic_operation,&q);
}
static int game_tier(const char *text)
{
    static const char *const endings[] = {" I"," II"," III"," IV"," V"," VI"};
    size_t size = strlen(text);
    if (size < 4) return 0;
    for (int i = 0; i < 6; ++i) {
        size_t length = strlen(endings[i]);
        if (size >= length && !strcasecmp(text + size - length, endings[i])) return i + 1;
    }
    return 0;
}
static int game_priority_operation(lua_State *L)
{
    GameRequest *q=game_request(L);
    game_context(q->runtime,-1,q->limit);
    long args[]={0,q->spell};
    *(int *)q->output=(int)game_number_call(L,"is_ok_spell2",args,2);
    return 0;
}
static SvLuaStatus game_find(SvLuaRuntime *r, const char *name, int limit, int only_book,
                             int *spell, int *book)
{
    if (!name || strlen(name)>79 || !spell || !book || !sv_lua_ready(r) || !r->game_set)
        return SV_LUA_INVALID;
    *spell=*book=-1;
    bool exact=game_tier(name)!=0, found=false;
    int highest=0, maximum_level=0;
    /* DISCRETE_SPELL_SYSTEM + ALLOW_DUPLICATE_NAMES baseline order. */
    for (int slot=0;slot<38;++slot) {
        if (only_book >= 0 && slot != only_book) continue;
        SvLuaGameItem item;
        if (!game_read_item(r,slot,&item) || item.tval!=111 || item.number<=0) continue;
        int ids[64];size_t count;
        SvLuaStatus status=sv_lua_game_book(r,slot,item.sval,item.pval,ids,64,&count);
        if(status!=SV_LUA_OK)return status;
        for(size_t j=0;j<count;++j) {
            int id=ids[j]; const char *candidate=r->spells[id].name;
            int tier=game_tier(candidate);
            if(exact || !tier) {if(strcasecmp(name,candidate))continue;}
            else if(strncasecmp(name,candidate,strlen(name)))continue;
            SvLuaGameSpell value;
            status=sv_lua_game_spell(r,id,-1,limit,&value);
            if(status!=SV_LUA_OK)return status;
            if(!exact && tier && !found) {*book=slot;*spell=id;found=true;}
            if(!value.usable)continue;
            /* is_ok_spell2 incorporates script-owned priority. */
            int level=0;
            GameRequest priority={.runtime=r,.spell=id,.limit=limit,.output=&level};
            status=game_run(r,game_priority_operation,&priority);
            game_context(r,r->game_cast_slot,r->game_cast_limit);
            if(status!=SV_LUA_OK)return status;
            if(!exact && tier) {
                if(level>maximum_level && tier==highest) {maximum_level=level;*book=slot;*spell=id;}
                if(tier>highest) {*book=slot;*spell=id;highest=tier;}
            } else if(level>maximum_level) {maximum_level=level;*book=slot;*spell=id;found=true;}
        }
    }
    return SV_LUA_OK;
}

SvLuaStatus sv_lua_game_find(SvLuaRuntime *r, const char *name, int limit, int *spell, int *book)
{return game_find(r,name,limit,-1,spell,book);}
SvLuaStatus sv_lua_game_find_book(SvLuaRuntime *r, const char *name, int limit, int only_book,
                                int *spell, int *book)
{
    if (only_book < 0 || only_book >= 38) return SV_LUA_INVALID;
    return game_find(r,name,limit,only_book,spell,book);
}

static int game_cast_context_operation(lua_State *L)
{
    GameRequest *q=game_request(L);
    q->runtime->game_cast_slot=q->slot;
    q->runtime->game_cast_limit=q->limit<0?0:q->limit>99?99:q->limit;
    game_context(q->runtime,q->runtime->game_cast_slot,q->runtime->game_cast_limit);
    return 0;
}
SvLuaStatus sv_lua_game_cast_context(SvLuaRuntime *r,int slot,int limit)
{
    GameRequest q={.runtime=r,.slot=slot,.limit=limit};
    return game_run(r,game_cast_context_operation,&q);
}

const char *sv_lua_game_diagnostic(const SvLuaRuntime *r)
{ return r ? r->game_diagnostic : "Lua gameplay owner is unavailable"; }
