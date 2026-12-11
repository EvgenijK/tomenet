#define _POSIX_C_SOURCE 200809L
#include "input/spells.h"
#include "app.h"
#include "lua/gameplay.h"
#include "protocol/spells-update.h"
#include "protocol/server-request.h"
#include "session/session.h"
#include "settings/preferences.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static SvSkills *skills;
static SvItems *items;
static SvSpells *metadata;
static SvSpellContext context;
static SvSpellsInput input;
static unsigned choice_sequence;
static void skill(int id, int mkey, uint32_t flags, int tval)
{
    SvSkillUpdate u = {.kind = SV_SKILL_METADATA, .id = id};
    u.skill.father = -1;
    u.skill.mkey = mkey;
    u.skill.static_flags = flags;
    u.skill.tval = (unsigned char)tval;
    strcpy(u.skill.name, "Test ability");
    assert(sv_skills_apply(skills, &u) == SV_OK);
    u.kind = SV_SKILL_STATE;
    u.skill.value = 1000;
    assert(sv_skills_apply(skills, &u) == SV_OK);
}
static void item(int slot, int tval, int sval, bool is_mushroom)
{
    SvItemUpdate u = {.kind = SV_ITEM_SLOT, .slot = slot};
    u.item.available = true;
    u.item.count = 1;
    u.item.tval = (unsigned char)tval;
    u.item.sval = (unsigned char)sval;
    u.item.is_mushroom = is_mushroom;
    strcpy(u.item.name, "Test item");
    assert(sv_items_apply(items, &u) == SV_OK);
}
static void open_ability_mode(int id, bool macro)
{
    const SvSkill *s = sv_skills_get(skills, id);
    SvSkillChoice choice = {.kind = SV_SKILL_CHOICE_SELECTED,
                            .generation = 1,
                            .sequence = ++choice_sequence,
                            .id = id,
                            .mkey = s->mkey};
    assert(sv_spells_input_open(&input, &context, &choice, macro) == SV_OK);
}
static void open_ability(int id)
{
    open_ability_mode(id, false);
}
static const SvSpellCommand *command(void)
{
    const SvSpellCommand *command = sv_spells_input_command(&input);
    assert(command);
    return command;
}
static void metadata_cases(void)
{
    unsigned char packet[] = {48, 0, 0, 0, 1, 0, 0, 0,   2,   0,   0, 0,
                              4,  0, 7, 0, 0, 0, 0, 255, 'w', 'A', 0, 173};
    SvSpellUpdate out = {.kind = SV_SPELL_METADATA_TECHNIQUES, .melee = 0xabcdef};
    for (size_t split = 0; split < sizeof(packet) - 1; ++split) {
        SvSpellUpdate before = out;
        size_t consumed = 123;
        assert(sv_spell_packet_decode(packet, split, &out, &consumed) == SV_WAITING);
        assert(consumed == 0 && !memcmp(&before, &out, sizeof(out)));
    }
    size_t consumed;
    assert(sv_spell_packet_decode(packet, sizeof(packet), &out, &consumed) == SV_OK &&
           consumed == sizeof(packet) - 1);
    assert(out.realm == 7 && out.powers[2] == 4 && (unsigned char)out.text[0] == 255);
    assert(sv_spells_apply(metadata, &out) == SV_OK);
    assert(!memcmp(sv_spells_line(metadata, 7, 0, 0), "\377wA", 4));
    unsigned char powers[] = {139, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 4, 0x80, 0, 0, 0, 173};
    for (size_t n = 0; n < 17; ++n)
        assert(sv_spell_packet_decode(powers, n, &out, &consumed) == SV_WAITING);
    assert(sv_spell_packet_decode(powers, sizeof(powers), &out, &consumed) == SV_OK && consumed == 17);
    assert(sv_spells_apply(metadata, &out) == SV_OK && sv_spells_powers(metadata, 3) == 0x80000000U);
    assert(sv_spell_packet_decode(packet, sizeof(packet), &out, &consumed) == SV_OK);
    assert(sv_spells_apply(metadata, &out) == SV_OK && sv_spells_powers(metadata, 3) == 0x80000000U);
    unsigned char techniques[] = {173, 0x80, 0, 0, 8, 0, 0, 0, 1};
    for (size_t n = 0; n < 9; ++n)
        assert(sv_spell_packet_decode(techniques, n, &out, &consumed) == SV_WAITING);
    assert(sv_spell_packet_decode(techniques, 9, &out, &consumed) == SV_OK && consumed == 9);
    assert(sv_spells_apply(metadata, &out) == SV_OK && sv_spells_techniques(metadata, false) == 0x80000008U);
    packet[14] = 17;
    assert(sv_spell_packet_decode(packet, sizeof(packet), &out, &consumed) == SV_DECODE_ERROR);
    SvSpellCommand wire = {
        .mkey = 12, .book = (int16_t)0xffff, .spell = (int16_t)0x8000, .dir = -1, .item = -1, .aux = 99};
    unsigned char bytes[16] = {0};
    assert(sv_spell_command_encode(&wire, bytes, 10).result == SV_OUTPUT_TOO_SMALL);
    assert(sv_spell_command_encode(&wire, bytes, sizeof(bytes)).size == 11);
    const unsigned char expected[] = {155, 12, 255, 255, 128, 0, 255, 255, 255, 0, 99};
    assert(!memcmp(bytes, expected, sizeof(expected)));
    wire.ghost = true;
    wire.spell = 65;
    assert(sv_spell_command_encode(&wire, bytes, sizeof(bytes)).size == 3 && bytes[0] == 113 &&
           bytes[2] == 65);
}
static void server_spell_wire(void)
{
    const int version[6] = {4,9,4,0,0,0};
    const unsigned char bytes[] = {79,255,255,255,255,173};
    SvServerRequest request = {.item=1234}; size_t consumed;
    for(size_t split=0;split<5;++split) {
        SvServerRequest before=request;
        assert(sv_server_request_decode(version,bytes,split,&request,&consumed)==SV_WAITING);
        assert(!consumed&&!memcmp(&before,&request,sizeof(request)));
    }
    assert(sv_server_request_decode(version,bytes,sizeof(bytes),&request,&consumed)==SV_OK&&consumed==5);
    assert(request.kind==SV_REQUEST_SPELL&&request.item==-1);
    SvSession *session=sv_session_create();assert(session);
    SvChange change={.kind=SV_CHANGE_KEY_REQUEST,.request=request};
    assert(sv_session_apply(session,&change).result==SV_OK);
    uint64_t first=sv_session_spell_request(session).sequence;
    change.request.item=6;
    assert(sv_session_apply(session,&change).result==SV_OK&&!sv_session_request(session).pending);
    assert(sv_session_spell_request(session).item==-1);
    assert(sv_session_complete_spell_request(session,first+1)==SV_STALE);
    assert(sv_session_complete_spell_request(session,first)==SV_OK);
    assert(sv_session_spell_request(session).item==6);
    assert(sv_session_complete_spell_request(session,sv_session_spell_request(session).sequence)==SV_OK);
    assert(!sv_session_spell_request(session).pending);
    sv_session_destroy(session);
    SvSpellCommand reply={.server_reply=true,.book=6,.spell=-1};
    unsigned char out[5];
    assert(sv_spell_command_encode(&reply,out,4).result==SV_OUTPUT_TOO_SMALL);
    assert(sv_spell_command_encode(&reply,out,sizeof(out)).size==5);
    const unsigned char expected[]={79,0,6,255,255};
    assert(!memcmp(out,expected,sizeof(expected)));
}
static void generic_and_techniques(void)
{
    skill(1, 8, 0xc0000000U, 80);
    item(1, 80, 0, false);
    assert(sv_spells_input_use(&input,&context,1,1,false)==SV_OK&&input.view.stage==SV_SPELL_DIRECTION);
    assert(sv_spells_input_direction(&input,&context,5,false)==SV_OK&&command()->book==1);
    open_ability(1);
    assert(input.view.stage == SV_SPELL_ITEM && input.item_policy.bag == -1);
    SvItemSelector selector = {0};
    sv_item_selector_begin(&selector, items, input.item_policy, 1, true);
    assert(selector.outcome == SV_ITEM_SELECT_PENDING && selector.view.source == SV_ITEM_SOURCE_INVENTORY);
    sv_item_selector_reset(&selector);
    assert(sv_spells_input_item(&input, &context, 1, false) == SV_OK &&
           input.view.stage == SV_SPELL_DIRECTION);
    assert(sv_spells_input_direction(&input, &context, 5, false) == SV_OK && command()->book == 1 &&
           command()->dir == 5);
    sv_spells_input_sent(&input);
    assert(!sv_spells_input_command(&input));
    for (int dir = 10; dir <= 11; ++dir) {
        open_ability(1);
        assert(sv_spells_input_item(&input, &context, 1, false) == SV_OK);
        assert(sv_spells_input_direction(&input, &context, dir, false) == SV_OK && command()->dir == dir);
        unsigned char wire[11];
        assert(sv_spell_command_encode(command(), wire, sizeof(wire)).result == SV_OK && wire[6] == dir);
        sv_spells_input_sent(&input);
    }
    open_ability(1);
    assert(sv_spells_input_item(&input, &context, 1, false) == SV_OK);
    assert(sv_spells_input_direction(&input, &context, 5, false) == SV_OK && command());
    item(1, 80, 0, false);
    sv_spells_input_sync(&input, &context);
    assert(input.view.stage == SV_SPELL_CLOSED && !sv_spells_input_command(&input));
    open_ability(1);
    assert(sv_spells_input_item(&input, &context, -1, true) == SV_OK && !sv_spells_input_command(&input));
    skill(12, 8, 0x80000000U, 80);
    assert(sv_spells_input_use(&input,&context,12,1,false)==SV_OK&&input.view.stage==SV_SPELL_DIRECTION);
    assert(sv_spells_input_direction(&input,&context,6,false)==SV_OK&&command()->book==1);
    assert(sv_spells_input_use(&input,&context,127,1,false)==SV_OK&&input.view.stage==SV_SPELL_CLOSED&&
           strstr(input.view.notice,"no longer available")&&!sv_spells_input_command(&input));
    skill(2, 5, 0x08000000U, 0);
    open_ability(2);
    assert(input.view.row_count == 2 && input.view.rows[1].id == 31);
    sv_spells_input_move(&input, 100);
    assert(input.view.selected == 1);
    sv_spells_input_move(&input, 1);
    assert(input.view.selected == 1);
    sv_spells_input_move(&input, -100);
    assert(input.view.selected == 0);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    sv_text_begin(&input.editor, "Not a technique", 79, false);
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_RECOVERED);
    assert(sv_spells_input_pick(&input, &context, 1, false) == SV_OK && command()->spell == 31);
    skill(3, 13, 0x08000000U, 0);
    open_ability(3);
    assert(sv_spells_input_key(&input, &context, '-') == SV_OK && command()->book == -1);
    open_ability(3);
    context.generation = 2;
    sv_spells_input_sync(&input, &context);
    assert(input.view.stage == SV_SPELL_CLOSED && !sv_spells_input_command(&input));
    context.generation = 1;
}
static void mimic_and_breath(void)
{
    skill(4, 3, 0x08000000U, 0);
    open_ability(4);
    assert(input.view.row_count == 8); /* Four fixed + three legacy + RF0 high bit. */
    assert(sv_spells_input_pick(&input, &context, 2, false) == SV_OK && input.view.stage == SV_SPELL_TEXT);
    sv_spells_input_text(&input, "-1");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_CANCEL) == SV_OK && command()->spell == 32767);
    open_ability(4);
    assert(sv_spells_input_pick(&input, &context, 3, false) == SV_OK && input.view.row_count == 8);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_CANCEL) == SV_OK &&
           input.view.stage == SV_SPELL_CLOSED);
    open_ability(4);
    assert(sv_spells_input_pick(&input, &context, 3, false) == SV_OK);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    sv_spells_input_text(&input, "water");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_OK && command()->spell == 25000 &&
           command()->dir == 8);
    context.safe_macros = true;
    context.macro_active = true;
    open_ability_mode(4, true);
    assert(sv_spells_input_key(&input, &context, 'Z') == SV_OK && input.view.stage == SV_SPELL_CLOSED &&
           input.flush_macro);
    open_ability_mode(4, true);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    sv_spells_input_text(&input, "not an available power");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_OK &&
           input.view.stage == SV_SPELL_CLOSED && input.flush_macro);
    context.macro_active = false;
    open_ability_mode(4, true);
    assert(sv_spells_input_key(&input, &context, 'Z') == SV_RECOVERED && input.view.stage == SV_SPELL_LIST &&
           !input.flush_macro);
    context.macro_active = true;
    context.safe_macros = false;
    open_ability_mode(4, true);
    assert(sv_spells_input_key(&input, &context, 'Z') == SV_RECOVERED && input.view.stage == SV_SPELL_LIST &&
           !input.flush_macro);
    context.safe_macros = true;
    open_ability_mode(4, true);
    assert(sv_spells_input_pick(&input, &context, 3, false) == SV_OK && input.view.step == 1);
    assert(sv_spells_input_key(&input, &context, 'Z') == SV_RECOVERED && input.view.stage == SV_SPELL_LIST &&
           !input.flush_macro);
    context.safe_macros = context.macro_active = false;
    skill(5, 19, 0x08000000U, 0);
    context.trait = 6;
    open_ability(5);
    assert(input.view.row_count == 7);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_CANCEL) == SV_OK &&
           input.view.stage == SV_SPELL_LIST);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    sv_spells_input_text(&input, "confusion");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_OK && command()->book == 7);
    open_ability(5);
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK);
    sv_spells_input_text(&input, "chaos");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_OK && command()->book == 11);
    skill(6, 18, 0x08000000U, 0);
    open_ability(6);
    assert(sv_spells_input_direction(&input, &context, 0, true) == SV_OK && !sv_spells_input_command(&input));
}
static void trap_and_mycorrhiza(void)
{
    skill(7, 10, 0x08000000U, 0);
    item(2, 46, 99, false);
    item(3, 35, 0, false);
    assert(sv_spells_input_use_trap(&input,&context,2,false)==SV_OK&&
           input.view.stage==SV_SPELL_ITEM&&input.view.book_slot==2);
    assert(sv_spells_input_item(&input,&context,3,false)==SV_OK&&command()->mkey==10&&command()->book==2);
    open_ability(7);
    assert(sv_spells_input_item(&input, &context, 2, false) == SV_OK && input.view.stage == SV_SPELL_ITEM);
    assert(!input.item_policy.tval && !input.item_policy.filter && strstr(input.view.notice, "Unknown"));
    assert(sv_spells_input_item(&input, &context, 3, false) == SV_OK && command()->book == 2 &&
           command()->spell == 3);
    item(2, 46, 6, false);
    item(4, 47, 0, false);
    open_ability(7);
    assert(sv_spells_input_item(&input, &context, 2, false) == SV_OK);
    assert(sv_spells_input_item(&input, &context, 3, false) == SV_INVALID);
    assert(sv_spells_input_item(&input, &context, 4, false) == SV_OK && command()->spell == 4);
    item(4, 47, 0, false);
    sv_spells_input_sync(&input, &context);
    assert(input.view.stage == SV_SPELL_CLOSED && !sv_spells_input_command(&input));
    skill(8, 20, 0x08000000U, 0);
    item(5, 80, 255, true);
    open_ability(8);
    assert(sv_spells_input_item(&input, &context, 5, false) == SV_OK && command()->mkey == 20 &&
           command()->item == 5);
    skill(9, 21, 0x08000000U, 0);
    open_ability(9);
    assert(command()->mkey == 20 && command()->item == -1);
}
static bool read_item(void *unused, int slot, SvLuaGameItem *out)
{
    (void)unused;
    const SvItem *i = sv_spells_input_book(&input, slot);
    if (!i)
        i = sv_items_find(items, slot);
    if (!i || !i->available)
        return false;
    *out = (SvLuaGameItem){
        .tval = i->tval, .sval = i->sval, .pval = i->pval, .number = i->count, .weight = i->weight};
    for (int n = 0; n < 9; ++n)
        out->xtra[n] = i->xtra[n];
    return true;
}
static void book_spell(int spell)
{
    SvItemUpdate u = {.kind = SV_ITEM_SLOT, .slot = 0};
    u.item.available = true;
    u.item.count = 1;
    u.item.tval = 111;
    u.item.sval = 100;
    u.item.xtra[0] = (int16_t)(spell + 1);
    strcpy(u.item.name, "Custom tome");
    assert(sv_items_apply(items, &u) == SV_OK);
}
static unsigned chat_accepted, chat_attempts;
static char chat_text[SV_SPELL_CHAT_CHUNKS][SV_SPELL_CHAT_BYTES];
static SvResult chat(void *unused, const char *line)
{
    (void)unused;
    assert(line && line[0] && strlen(line) < SV_SPELL_CHAT_BYTES);
    for (size_t n = 0; line[n]; ++n)
        if ((unsigned char)line[n] == 255) {
            assert(line[n + 1]);
            ++n;
        }
    ++chat_attempts;
    if (chat_attempts == 2)
        return SV_BACKPRESSURE;
    assert(chat_accepted < SV_SPELL_CHAT_CHUNKS);
    strcpy(chat_text[chat_accepted++], line);
    return SV_OK;
}
static void expect_chat_payload(const SvLuaGameChat *expected)
{
    size_t chunk = 0;
    for (size_t line = 0; line < expected->count; ++line) {
        const unsigned char *source = (const unsigned char *)expected->lines[line];
        size_t length = strlen((const char *)source), at = 0;
        unsigned char colour = 0;
        do {
            assert(chunk < chat_accepted);
            const unsigned char *out = (const unsigned char *)chat_text[chunk++];
            size_t p = 0, size = strlen((const char *)out);
            if (at && colour && source[at] != 255) {
                assert(out[0] == 255 && out[1] == colour);
                p = 2;
            }
            bool colon_seen = false;
            while (p < size) {
                assert(at < length);
                if (source[at] == 255) {
                    assert(at + 1 < length && p + 1 < size && out[p] == 255 && out[p + 1] == source[at + 1]);
                    colour = source[at + 1];
                    at += 2;
                    p += 2;
                    continue;
                }
                bool pair = source[at] == ':' && at + 1 < length && source[at + 1] == ':';
                if (source[at] == ':' && !colon_seen && !pair) {
                    assert(p + 1 < size && out[p] == ':' && out[p + 1] == ':');
                    ++p;
                }
                if (source[at] == ':')
                    colon_seen = true;
                size_t count = pair ? 2 : 1;
                assert(p + count <= size && !memcmp(out + p, source + at, count));
                p += count;
                at += count;
            }
        } while (at < length);
    }
    assert(chunk == chat_accepted);
}
static void long_spell_chat(SvLuaRuntime *lua)
{
    const char *names[] = {"GENOCIDE_I", "GENOCIDE_II"};
    for (size_t n = 0; n < 2; ++n) {
        long id;
        assert(sv_lua_number(lua, names[n], &id) == SV_LUA_OK);
        book_spell((int)id);
        assert(sv_spells_input_browse(&input, &context, 0) == SV_OK);
        SvLuaGameChat expected = {0};
        assert(sv_lua_game_chat(lua, (int)id, 0, &expected) == SV_LUA_OK);
        assert(expected.count >= 2 && strlen(expected.lines[1]) >= 256);
        chat_accepted = chat_attempts = 0;
        assert(sv_spells_input_pick(&input, &context, 0, true) == SV_OK && input.chat_count > 0 &&
               chat_accepted == 1);
        assert(sv_spells_input_flush_chat(&input, &context) == SV_OK && !input.chat_count);
        assert(chat_attempts == chat_accepted + 1 && chat_accepted > expected.count);
        expect_chat_payload(&expected);
    }
}
static void school_and_runes(const char *lib)
{
    SvLuaRuntime *lua = sv_lua_create("/tmp/sv-c024-no-user", lib, NULL, NULL);
    assert(lua);
    assert(sv_lua_init(lua).status == SV_LUA_OK);
    assert(sv_lua_open(lua, (SvLuaFeatures){0}).status == SV_LUA_OK);
    SvLuaGameSnapshot snapshot = {.generation = 1,
                                  .revision = 1,
                                  .player_available = true,
                                  .stats_available = true,
                                  .mana_available = true,
                                  .hp_available = true,
                                  .hp = 50,
                                  .maximum_hp = 100,
                                  .mana = 500,
                                  .read_item = read_item};
    for (int i = 0; i < 128; ++i) {
        snapshot.skills[i] = 50000;
        snapshot.skill_available[i] = true;
    }
    for (int i = 0; i < 6; ++i) {
        snapshot.stat_index[i] = 37;
        snapshot.stat_use[i] = 238;
    }
    assert(sv_lua_game_set(lua, &snapshot) == SV_LUA_OK);
    context.lua = lua;
    skill(10, 11, 0, 111);
    book_spell(0);
    SvItem stock = *sv_items_find(items, 0);
    assert(sv_item_ascii_symbol(&stock) == '?');
    SvItem glyph_book = stock;
    for (int sval = 19; sval <= 21; ++sval) {
        glyph_book.sval = sval;
        assert(sv_item_ascii_symbol(&glyph_book) == '*');
    }
    assert(sv_spells_input_browse_book(&input, &context, -3, &stock) == SV_OK && input.view.row_count == 1);
    assert(input.view.detail[0] && !strcmp(input.view.detail, input.view.rows[input.view.selected].detail));
    context.chat = chat;
    assert(sv_spells_input_pick(&input, &context, 0, true) == SV_OK && input.chat_count > 0 &&
           chat_accepted == 1);
    assert(sv_spells_input_flush_chat(&input, &context) == SV_OK && !input.chat_count);
    assert(chat_attempts == chat_accepted + 1 && chat_accepted >= 2);
    assert(input.view.detail[0] && !strcmp(input.view.detail, input.view.rows[input.view.selected].detail)); /* Browse uppercase only shares. */
    unsigned shared_before_local = chat_accepted;
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK &&
           input.view.detail[0] && !strcmp(input.view.detail, input.view.rows[input.view.selected].detail) &&
           !sv_spells_input_command(&input));
    assert(chat_accepted == shared_before_local);
    memset(stock.xtra, 0, sizeof(stock.xtra));
    assert(sv_spells_input_browse_book(&input, &context, -3, &stock) == SV_OK && input.view.store_examine &&
           input.view.stage == SV_SPELL_CLOSED);
    long_spell_chat(lua);
    book_spell(0);
    open_ability(10);
    assert(sv_spells_input_item(&input, &context, 0, false) == SV_OK && input.view.row_count == 1);
    assert(input.view.rows[0].metrics_available && input.view.rows[0].name[0]);
    SvItemUpdate second = {.kind = SV_ITEM_SLOT, .slot = 6, .item = *sv_items_find(items, 0)};
    strcpy(second.item.name, "Second real book");
    second.item.sval = 0; second.item.pval = 0;
    memset(second.item.xtra, 0, sizeof(second.item.xtra));
    assert(sv_items_apply(items, &second) == SV_OK);
    input.limit = 7;
    assert(sv_spells_input_book_pick(&input, &context, 6) == SV_OK && input.view.book_slot == 6 &&
           !strcmp(input.view.book_name, "Second real book") && input.limit == 7 &&
           !sv_spells_input_command(&input));
    assert(input.view.row_count > 1 && input.view.detail[0] &&
           !strcmp(input.view.detail, input.view.rows[0].detail));
    assert(sv_spells_input_pick(&input, &context, 0, true) == SV_OK && input.view.detail[0] &&
           !sv_spells_input_command(&input));
    sv_spells_input_move(&input, 1);
    assert(input.view.selected == 1 && input.view.detail[0] &&
           !strcmp(input.view.detail, input.view.rows[1].detail));
    assert(sv_spells_input_book_pick(&input, &context, 0) == SV_OK && input.view.book_slot == 0);
    input.limit = 0;
    assert(input.view.detail[0] && !strcmp(input.view.detail, input.view.rows[input.view.selected].detail));
    assert(sv_spells_input_pick(&input, &context, 0, true) == SV_OK && input.view.stage == SV_SPELL_LIST &&
           input.view.detail[0] && !strcmp(input.view.detail, input.view.rows[input.view.selected].detail) &&
           !sv_spells_input_command(&input));
    ++context.player_revision;
    sv_spells_input_sync(&input, &context);
    assert(input.view.detail[0] && input.view.selected == 0 &&
           !strcmp(input.view.detail, input.view.rows[0].detail));
    assert(sv_spells_input_key(&input, &context, '@') == SV_OK && input.view.searching_name &&
           input.view.row_count == 1 && input.view.book_slot == 0);
    sv_spells_input_text(&input, "No matching school spell");
    assert(sv_spells_input_edit(&input, &context, SV_EDIT_ACCEPT) == SV_RECOVERED);
    assert(!input.view.searching_name && input.view.stage == SV_SPELL_LIST &&
           input.view.detail[0] && input.view.selected == 0 &&
           !strcmp(input.view.detail, input.view.rows[0].detail));
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK &&
           input.view.stage == SV_SPELL_DIRECTION);
    assert(sv_spells_input_direction(&input, &context, 6, false) == SV_OK && command()->mkey == 11 &&
           command()->dir == 6);
    context.safe_macros = context.macro_active = true;
    open_ability_mode(10, true);
    assert(sv_spells_input_item(&input, &context, 0, false) == SV_OK);
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK &&
           input.view.stage == SV_SPELL_DIRECTION);
    assert(sv_spells_input_key(&input, &context, 27) == SV_OK && input.view.stage == SV_SPELL_CLOSED &&
           !input.flush_macro);
    context.safe_macros = context.macro_active = false;
    long identify, telekinesis;
    assert(sv_lua_number(lua, "STARIDENTIFY", &identify) == SV_LUA_OK);
    assert(sv_lua_number(lua, "TELEKINESIS", &telekinesis) == SV_LUA_OK);
    book_spell((int)identify);
    open_ability(10);
    assert(sv_spells_input_item(&input, &context, 0, false) == SV_OK);
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK && input.view.stage == SV_SPELL_CONFIRM);
    assert(sv_spells_input_cancel(&input, &context) == SV_OK && command()->aux == 0);
    book_spell((int)telekinesis);
    SvLuaGameSpell tk = {0};
    assert(sv_lua_game_spell(lua, (int)telekinesis, 0, 0, &tk) == SV_LUA_OK);
    open_ability(10);
    assert(sv_spells_input_item(&input, &context, 0, false) == SV_OK);
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK);
    if (tk.has_item) {
        assert(input.view.stage == SV_SPELL_ITEM);
        assert(sv_spells_input_item(&input, &context, -1, true) == SV_OK && command()->item == -1);
    } else {
        /* Current shipped TEMP1 guard chooses the server-owned PKT_ITEM path. */
        assert(input.view.stage == SV_SPELL_READY && command()->item == -1);
    }
    /* Server choose-only shares real Lua eligibility but never invokes cast
     * direction/extra/item callbacks, even for those spell families. */
    book_spell(0);
    assert(sv_spells_input_choose(&input,&context,0,false)==SV_OK&&input.view.choose_only&&
           input.view.fixed_book&&input.view.stage==SV_SPELL_LIST);
    assert(sv_spells_input_book_pick(&input,&context,6)==SV_INVALID&&input.view.book_slot==0);
    unsigned chats=chat_accepted;
    assert(sv_spells_input_pick(&input,&context,0,true)==SV_OK&&!sv_spells_input_command(&input)&&chat_accepted==chats);
    assert(sv_spells_input_key(&input,&context,'@')==SV_OK);
    char selected_name[SV_SPELL_NAME];snprintf(selected_name,sizeof(selected_name),"%s",input.view.rows[0].name);
    sv_spells_input_text(&input,selected_name);
    assert(sv_spells_input_edit(&input,&context,SV_EDIT_ACCEPT)==SV_OK&&command()->server_reply&&
           command()->book==0&&command()->spell==0&&input.view.stage==SV_SPELL_READY);
    unsigned char choice_wire[5];
    assert(sv_spell_command_encode(command(),choice_wire,sizeof(choice_wire)).size==5&&choice_wire[0]==79);
    assert(sv_spells_input_choose(&input,&context,-1,false)==SV_OK&&sv_spells_input_choosing_book(&input));
    assert(sv_spells_input_item(&input,&context,0,false)==SV_OK);
    input.limit=99;
    assert(sv_spells_input_pick(&input,&context,0,false)==SV_OK&&
           (uint16_t)command()->spell==(uint16_t)99000U);
    assert(sv_spells_input_choose(&input,&context,0,false)==SV_OK);
    assert(sv_spells_input_cancel(&input,&context)==SV_OK&&input.view.cancelled&&!sv_spells_input_command(&input));
    assert(sv_spells_input_choose(&input,&context,INT32_MAX,false)==SV_OK&&input.view.stage==SV_SPELL_CLOSED);
    assert(sv_spells_input_use(&input,&context,10,0,false)==SV_OK&&input.view.stage==SV_SPELL_LIST&&input.view.book_slot==0);
    assert(sv_spells_input_pick(&input,&context,0,false)==SV_OK&&input.view.stage==SV_SPELL_DIRECTION);
    skill(11, 12, 0x08000000U, 0);
    open_ability(11);
    assert(input.view.stage == SV_SPELL_LIST);
    assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK);
    uint32_t first = input.rune;
    assert(first && input.view.step == 1);
    assert(sv_spells_input_key(&input, &context, 8) == SV_OK && input.rune == 0 && input.view.step == 0);
    for (int step = 0; step < 4; ++step)
        assert(sv_spells_input_pick(&input, &context, 0, false) == SV_OK);
    assert(input.view.stage == SV_SPELL_DIRECTION && input.rune);
    assert(sv_spells_input_direction(&input, &context, 5, false) == SV_OK);
    assert((uint16_t)command()->book == (input.rune & 65535) &&
           (uint16_t)command()->spell == (input.rune >> 16));
    sv_spells_input_sent(&input);
    context.lua = NULL;
    sv_lua_destroy(lua);
}
static void chat_boundary_resource(const char *lib)
{
    char user[] = "/tmp/sv-c024-chat-XXXXXX", scripts[4096], from[4096], to[4096];
    assert(mkdtemp(user));
    assert(snprintf(scripts, sizeof(scripts), "%s/scpt", user) > 0 && !mkdir(scripts, 0700));
    assert(snprintf(from, sizeof(from), "%s/scpt/s_udun.lua", lib) > 0);
    assert(snprintf(to, sizeof(to), "%s/s_udun.lua", scripts) > 0);
    FILE *source = fopen(from, "rb"), *output = fopen(to, "wb");
    assert(source && output);
    char bytes[4096];
    size_t size;
    while ((size = fread(bytes, 1, sizeof(bytes), source)))
        assert(fwrite(bytes, 1, size, output) == size);
    assert(!ferror(source) && !fclose(source));
    /* Supported resource data changes only; the actual shipped formatter and
     * production prepare/sender path remain in use. First :: straddles the
     * wire boundary, a later literal colon becomes first in a new packet. */
    assert(fputs("\n__spell_desc[GENOCIDE_I] = {strrep(\"x\",252)..\": first colon "
                 "\"..strrep(\"y\",255)..\": second colon \"..strrep(\"z\",100)..\"\\255rred\"}\n",
                 output) >= 0);
    assert(!fclose(output));
    SvLuaRuntime *lua = sv_lua_create(user, lib, NULL, NULL);
    assert(lua);
    assert(sv_lua_open(lua, (SvLuaFeatures){0}).status == SV_LUA_OK);
    SvLuaGameSnapshot snapshot = {.generation = 1,
                                  .revision = 1,
                                  .player_available = true,
                                  .stats_available = true,
                                  .mana_available = true,
                                  .hp_available = true,
                                  .mana = 500,
                                  .hp = 50,
                                  .maximum_hp = 100,
                                  .read_item = read_item};
    for (int i = 0; i < 128; ++i) {
        snapshot.skills[i] = 50000;
        snapshot.skill_available[i] = true;
    }
    for (int i = 0; i < 6; ++i) {
        snapshot.stat_index[i] = 37;
        snapshot.stat_use[i] = 238;
    }
    assert(sv_lua_game_set(lua, &snapshot) == SV_LUA_OK);
    context.lua = lua;
    context.chat = chat;
    long id;
    assert(sv_lua_number(lua, "GENOCIDE_I", &id) == SV_LUA_OK);
    book_spell((int)id);
    assert(sv_spells_input_browse(&input, &context, 0) == SV_OK);
    SvLuaGameChat expected = {0};
    assert(sv_lua_game_chat(lua, (int)id, 0, &expected) == SV_LUA_OK);
    chat_accepted = chat_attempts = 0;
    assert(sv_spells_input_pick(&input, &context, 0, true) == SV_OK && input.chat_count > 0);
    assert(sv_spells_input_flush_chat(&input, &context) == SV_OK && !input.chat_count);
    assert(chat_attempts == chat_accepted + 1);
    expect_chat_payload(&expected);
    sv_lua_destroy(lua);
    context.lua = NULL;
    assert(!unlink(to) && !rmdir(scripts) && !rmdir(user));
}
static void app_word(unsigned char **at, unsigned value)
{
    *(*at)++ = (unsigned char)(value >> 8);
    *(*at)++ = (unsigned char)value;
}
static void app_number(unsigned char **at, uint32_t value)
{
    *(*at)++ = (unsigned char)(value >> 24);
    *(*at)++ = (unsigned char)(value >> 16);
    app_word(at, value);
}
static void app_feed(SvApp *app, const void *bytes, size_t size)
{
    SvResult received = sv_app_receive(app, sv_app_view(app).generation, bytes, size);
    if (received != SV_OK)
        fprintf(stderr, "receive type%u size%zu result%d active%d reason%d\n", *(const unsigned char *)bytes,
                size, received, sv_app_view(app).active, sv_app_view(app).reason);
    assert(received == SV_OK);
    SvStep step = sv_app_step(app, 256);
    if (step.result != SV_OK && step.result != SV_WAITING)
        fprintf(stderr, "app ingress: result=%d processed=%zu\n", step.result, step.processed);
    assert((step.result == SV_OK || step.result == SV_WAITING) && step.processed > 0);
}
static void app_key(SvApp *app, unsigned char key)
{
    SvResult result = sv_app_physical(app, sv_app_view(app).generation, &key, 1);
    if (result != SV_OK)
        fprintf(stderr, "app key %u: result=%d stage=%d notice=%s\n", key, result,
                sv_app_spells_view(app)->stage, sv_app_view(app).notice);
    assert(result == SV_OK);
}
static void app_tome(SvApp *app, int spell_id)
{
    unsigned char bytes[128], *at = bytes;
    *at++ = 175;
    *at++ = 'a';
    *at++ = 1;
    app_word(&at, 10);
    app_word(&at, 1);
    *at++ = 111;
    *at++ = 100;
    app_word(&at, 0);
    app_word(&at, 0);
    for (int i = 0; i < 9; ++i)
        app_word(&at, i == 0 ? (unsigned)spell_id + 1 : 0);
    memcpy(at, "C024 tome", 10);
    at += 10;
    *at++ = 0;
    app_feed(app, bytes, (size_t)(at - bytes));
}
static void app_expect_spell(SvApp *app, int spell_id, int dir, int aux)
{
    unsigned char bytes[64], expected[] = {155,
                                           11,
                                           0,
                                           0,
                                           (unsigned char)(spell_id >> 8),
                                           (unsigned char)spell_id,
                                           (unsigned char)dir,
                                           255,
                                           255,
                                           (unsigned char)(aux >> 8),
                                           (unsigned char)aux};
    SvOutput output = sv_app_take_output(app, sv_app_view(app).generation, bytes, sizeof(bytes));
    assert(output.result == SV_OK && output.size == sizeof(expected));
    assert(!memcmp(bytes, expected, sizeof(expected)));
    output = sv_app_take_output(app, sv_app_view(app).generation, bytes, sizeof(bytes));
    assert(!output.size);
}
static void app_prf_cast(SvApp *app, SvLuaRuntime *lua, const char *user)
{
    char directory[4096], path[4096];
    assert(snprintf(directory, sizeof(directory), "%s/user", user) > 0 && !mkdir(directory, 0700));
    assert(snprintf(path, sizeof(path), "%s/c024-cast.prf", directory) > 0);
    FILE *fixture = fopen(path, "wb");
    assert(fixture);
    assert(fputs("A:\\e\\em@Cast a spell\\r@Manathrust III\\r6\nP:V\n"
                 "A:\\e\\em@Cast a spell\\r@Manathrust III\\r\\e\\eG\nP:C\n"
                 "A:\\e\\emaaa6\nP:Y\n",
                 fixture) >= 0 &&
           !fclose(fixture));
    long spell;
    assert(sv_lua_number(lua, "MANATHRUST_III", &spell) == SV_LUA_OK);
    app_tome(app, (int)spell);
    uint64_t generation = sv_app_view(app).generation;
    for (int rogue = 0; rogue < 2; ++rogue) {
        SvSettingsOptions options;
        sv_settings_options_defaults(&options);
        assert(sv_settings_option_set(&options, "rogue_like_commands", rogue));
        assert(sv_settings_option_set(&options, "safe_macros", !rogue));
        SvPreferences *preferences = sv_preferences_create(user, NULL, &options);
        assert(preferences);
        SvPreferenceContext loading = sv_preferences_default_context();
        loading.in_game = true;
        assert(sv_preferences_load(preferences, SV_OPTION_SHARED, "c024-cast.prf", SV_PREF_EXPLICIT, &loading)
                   .status == SV_PREF_CLEAN);
        size_t cursor = 0;
        assert(sv_app_keymap_preferences(app, preferences, &cursor, false) == SV_OK);
        assert(sv_app_set_input_preferences(app, generation, preferences) == SV_OK);
        /* One physical trigger expands the production PRF through C023's
         * name selector, C024's global spell name and direction child. */
        app_key(app, 'V');
        assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED);
        app_expect_spell(app, (int)spell, 6, 0);
        for (int tick = 0; tick < 2; ++tick) {
            SvStep step = sv_app_step(app, 256);
            assert(step.result == SV_OK || step.result == SV_WAITING);
            unsigned char output[64];
            assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
        }
        /* The combined book surface retains all three explicit choices:
         * ability, book and spell. No initial source is implicitly consumed. */
        app_key(app, 'Y');
        assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED);
        app_expect_spell(app, (int)spell, 6, 0);
        /* Cancelling the required direction does not use the school owner's
         * book/spell safe flush. The bounded Escape->Skills tail survives. */
        app_key(app, 'C');
        assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED &&
               sv_app_skills_view(app)->surface == SV_SKILLS_TREE);
        unsigned char cancelled_output[64];
        assert(!sv_app_take_output(app, generation, cancelled_output, sizeof(cancelled_output)).size);
        app_key(app, 27);
        assert(sv_app_set_input_preferences(app, generation, NULL) == SV_OK);
        sv_preferences_destroy(preferences);
    }
    assert(!unlink(path) && !rmdir(directory));
    puts("C024 PRF: actual m/@ability/@school/direction and cancel-to-Skills tail, normal safe-on / rogue "
         "safe-off PASS");
}
static void app_item_overlay(const char *user, const char *lib)
{
    char from[4096], to[4096], line[2048];
    assert(snprintf(from, sizeof(from), "%s/scpt/s_convey.lua", lib) > 0);
    assert(snprintf(to, sizeof(to), "%s/scpt/s_convey.lua", user) > 0);
    FILE *source = fopen(from, "rb"), *output = fopen(to, "wb");
    assert(source && output);
    bool changed = false;
    while (fgets(line, sizeof(line), source)) {
        if (strstr(line, "if (def_hack(\"TEMP1\", nil) == 0) then")) {
            assert(fputs("if 1 then -- exercise actual alternate shipped callback form\n", output) >= 0);
            changed = true;
        } else
            assert(fputs(line, output) >= 0);
    }
    assert(changed && !ferror(source) && !fclose(source) && !fclose(output));
}
static void app_school_integration(const char *lib)
{
    char user[] = "/tmp/sv-c024-app-XXXXXX", scripts[4096];
    assert(mkdtemp(user));
    assert(snprintf(scripts, sizeof(scripts), "%s/scpt", user) > 0 && !mkdir(scripts, 0700));
    SvLuaRuntime *lua = sv_lua_create(user, lib, NULL, NULL);
    assert(lua);
    assert(sv_lua_open(lua, (SvLuaFeatures){0}).status == SV_LUA_OK);
    long identify;
    assert(sv_lua_number(lua, "STARIDENTIFY", &identify) == SV_LUA_OK);
    SvApp *app = sv_app_create((SvAlertSink){0});
    const int version[] = {4, 9, 4, 0, 0, 0};
    assert(app && sv_app_open(app, version) == SV_OK);
    uint64_t generation = sv_app_view(app).generation;
    assert(sv_app_set_lua_gameplay(app, lua) == SV_OK);
    uint32_t flags[] = {0, 8, 0, 0};
    assert(sv_app_set_server_flags(app, generation, flags) == SV_OK);
    SvContactSetup setup = {.race_count = 1, .class_count = 1, .trait_count = 1};
    assert(sv_app_set_character_setup(app, generation, &setup) == SV_OK);
    const unsigned char identity[] = {26, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 'T', 0};
    app_feed(app, identity, sizeof(identity));
    const unsigned char spell_metadata[] = {48, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 4, 0, 7, 0, 0, 0, 0, 'G', 0};
    const unsigned char power_metadata[] = {139, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 4, 128, 0, 0, 0};
    const unsigned char technique_metadata[] = {173, 0, 0, 0, 8, 0, 0, 0, 1};
    app_feed(app, spell_metadata, sizeof(spell_metadata));
    app_feed(app, power_metadata, sizeof(power_metadata));
    app_feed(app, technique_metadata, sizeof(technique_metadata));
    assert(!strcmp(sv_spells_line(sv_app_spells(app), 7, 0, 0), "G") &&
           sv_spells_powers(sv_app_spells(app), 3) == UINT32_C(0x80000000) &&
           sv_spells_techniques(sv_app_spells(app), false) == 8);
    const unsigned char experience[] = {22, 0, 50, 0, 50, 0, 50, 0, 0, 0, 0, 0,
                                        0,  0, 0,  0, 0,  0, 0,  0, 0, 0, 0};
    app_feed(app, experience, sizeof(experience));
    const unsigned char mana[] = {25, 3, 232, 3, 232}, hp[] = {24, 0, 100, 0, 50, 0};
    app_feed(app, mana, sizeof(mana));
    app_feed(app, hp, sizeof(hp));
    for (int i = 0; i < 6; ++i) {
        unsigned char stats[] = {28, (unsigned char)i, 0, 238, 0, 238, 0, 37, 0, 238, 0, 0};
        app_feed(app, stats, sizeof(stats));
    }
    unsigned char packet[8192], *at = packet;
    *at++ = 154;
    app_word(&at, 10);
    app_word(&at, 65535);
    app_word(&at, 1);
    app_word(&at, 11);
    app_number(&at, 0);
    *at++ = 111;
    const char strings[] = "School casting\0Spell casting\0Cast a spell\0";
    memcpy(at, strings, sizeof(strings) - 1);
    at += sizeof(strings) - 1;
    app_feed(app, packet, (size_t)(at - packet));
    for (int id = 0; id < 128; ++id) {
        at = packet;
        *at++ = 65;
        app_number(&at, (unsigned)id);
        app_number(&at, 50000);
        app_number(&at, 0);
        app_number(&at, 0);
        *at++ = 0;
        app_number(&at, id == 10 ? 11 : 0);
        app_feed(app, packet, (size_t)(at - packet));
    }
    app_tome(app, 0);
    app_key(app, 'm');
    assert(sv_app_skills_view(app)->surface == SV_SKILLS_ABILITIES);
    app_key(app, 'a');
    assert(sv_app_spells_choosing_book(app));
    app_key(app, '#');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_TEXT);
    assert(sv_app_spells_text(app, generation, "7") == SV_OK);
    assert(sv_app_spells_edit(app, generation, SV_EDIT_ACCEPT) == SV_OK);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_ITEM);
    /* The source pane must select the first book through the production API
     * while the legacy keyboard book step still owns the interaction. */
    assert(sv_app_spells_book_pick(app, generation, 0) == SV_OK);
    assert(!sv_app_spells_choosing_book(app));
    assert(sv_app_view(app).item_selector.phase == SV_ITEM_SELECT_CLOSED);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_LIST);
    const SvSpellView *view = sv_app_spells_view(app);
    assert(view->row_count == 1 && view->rows[0].id == 0 && view->rows[0].metrics_available && view->rows[0].schools[0]);
    int fail = view->rows[0].fail;
    const unsigned char stunned[] = {45, 0, 1};
    app_feed(app, stunned, sizeof(stunned));
    view = sv_app_spells_view(app);
    assert(view->rows[0].fail == fail + 15);
    app_key(app, 'A');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_LIST);
    unsigned char output[64];
    assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
    app_key(app, 'a');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_DIRECTION);
    app_key(app, '6');
    app_expect_spell(app, 0, 6, 7);
    app_prf_cast(app, lua, user);
    app_tome(app, (int)identify);
    app_key(app, 'm');
    app_key(app, 'a');
    assert(sv_app_item_select_slot(app, generation, 0) == SV_OK);
    app_key(app, '@');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_TEXT);
    assert(sv_app_spells_text(app, generation, "Greater Identify") == SV_OK);
    assert(sv_app_spells_edit(app, generation, SV_EDIT_ACCEPT) == SV_OK);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_CONFIRM);
    app_key(app, 27);
    app_expect_spell(app, (int)identify, -1, 0);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED);
    /* A runtime reload invalidates the displayed identities before another
     * key can reinterpret a stale row or emit its activation. */
    app_key(app, 'm');
    app_key(app, 'a');
    assert(sv_app_item_select_slot(app, generation, 0) == SV_OK);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_LIST);
    uint64_t epoch = sv_lua_revision(lua);
    assert(sv_lua_reload(lua, (SvLuaFeatures){0}).status == SV_LUA_OK && sv_lua_revision(lua) != epoch);
    SvStep refreshed = sv_app_step(app, 256);
    assert(refreshed.result == SV_OK || refreshed.result == SV_WAITING);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED);
    assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
    app_key(app, 27); /* Leave restored Abilities before the next gameplay entry. */
    app_item_overlay(user, lib);
    assert(sv_lua_reload(lua, (SvLuaFeatures){0}).status == SV_LUA_OK);
    long telekinesis;
    assert(sv_lua_number(lua, "TELEKINESIS", &telekinesis) == SV_LUA_OK);
    app_tome(app, (int)telekinesis);
    app_key(app, 'm');
    app_key(app, 'a');
    assert(sv_app_item_select_slot(app, generation, 0) == SV_OK);
    app_key(app, 'a');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_ITEM);
    /* The callback's item search owns @; it must not restart spell search. */
    assert(!sv_app_spells_choosing_book(app));
    app_key(app, '@');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_ITEM &&
           sv_app_view(app).item_selector.phase == SV_ITEM_SELECT_NAME);
    app_key(app, 27);
    assert(sv_app_view(app).item_selector.phase == SV_ITEM_SELECT_PICK);
    app_key(app, 27);
    app_expect_spell(app, (int)telekinesis, -1, 0);
    assert(sv_app_spells_view(app)->stage == SV_SPELL_CLOSED);
    /* A supported resource data override supplies an unsupported extra form
     * on the real directed spell. A failed protected callback is a local
     * interaction error after direction completion, never a session failure. */
    char mana_source[4096], mana_overlay[4096], copy_bytes[4096];
    assert(snprintf(mana_source, sizeof(mana_source), "%s/scpt/s_mana.lua", lib) > 0);
    assert(snprintf(mana_overlay, sizeof(mana_overlay), "%s/scpt/s_mana.lua", user) > 0);
    FILE *source = fopen(mana_source, "rb"), *destination = fopen(mana_overlay, "wb");
    assert(source && destination);
    size_t count;
    while ((count = fread(copy_bytes, 1, sizeof(copy_bytes), source)))
        assert(fwrite(copy_bytes, 1, count, destination) == count);
    assert(!ferror(source) && !fclose(source));
    assert(fputs("\n__tmp_spells[MANATHRUST_I].extra = {}\n", destination) >= 0 && !fclose(destination));
    assert(sv_lua_reload(lua, (SvLuaFeatures){0}).status == SV_LUA_OK);
    long directed;
    assert(sv_lua_number(lua, "MANATHRUST_I", &directed) == SV_LUA_OK);
    app_tome(app, (int)directed);
    app_key(app, 'm');
    app_key(app, 'a');
    assert(sv_app_item_select_slot(app, generation, 0) == SV_OK);
    app_key(app, 'a');
    assert(sv_app_spells_view(app)->stage == SV_SPELL_DIRECTION);
    app_key(app, '6');
    assert(sv_app_view(app).active && sv_app_spells_view(app)->stage == SV_SPELL_CLOSED &&
           strstr(sv_app_view(app).notice, "unavailable"));
    assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
    SvStep local_error = sv_app_step(app, 256);
    assert(local_error.result == SV_OK || local_error.result == SV_WAITING);
    assert(sv_app_view(app).active && !sv_app_take_output(app, generation, output, sizeof(output)).size);
    assert(!unlink(mana_overlay));
    /* The actual r_info name index excludes pets/joke records. Numeric form
     * IDs remain accepted and the server owns their gameplay eligibility. */
    app_key(app, 27);
    at = packet;
    *at++ = 154;
    app_word(&at, 10);
    app_word(&at, 65535);
    app_word(&at, 1);
    app_word(&at, 3);
    app_number(&at, 0x08000000U);
    *at++ = 0;
    const char mimic_strings[] = "Mimicry\0Mimicry\0Mimicry\0";
    memcpy(at, mimic_strings, sizeof(mimic_strings) - 1);
    at += sizeof(mimic_strings) - 1;
    app_feed(app, packet, (size_t)(at - packet));
    at = packet;
    *at++ = 65;
    app_number(&at, 10);
    app_number(&at, 50000);
    app_number(&at, 0);
    app_number(&at, 0);
    *at++ = 0;
    app_number(&at, 3);
    app_feed(app, packet, (size_t)(at - packet));
    assert(sv_app_set_spell_library(app, lib) == SV_OK);
    const char *names[] = {"Meneldor the Swift", "Martti Ihrasaari"};
    for (size_t n = 0; n < 2; ++n) {
        app_key(app, 'm');
        app_key(app, 'a');
        app_key(app, 'c');
        assert(sv_app_spells_view(app)->stage == SV_SPELL_TEXT);
        assert(sv_app_spells_text(app, generation, names[n]) == SV_OK);
        assert(sv_app_spells_edit(app, generation, SV_EDIT_ACCEPT) == SV_OK);
        assert(sv_app_view(app).active && sv_app_spells_view(app)->stage == SV_SPELL_CLOSED &&
               strstr(sv_app_view(app).notice, "Form not found"));
        assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
        app_key(app, 27);
    }
    const char *accepted_forms[] = {"384", "Sparrow"};
    const int accepted_codes[] = {20384, 20003};
    for (size_t n = 0; n < 2; ++n) {
        app_key(app, 'm');
        app_key(app, 'a');
        app_key(app, 'c');
        assert(sv_app_spells_text(app, generation, accepted_forms[n]) == SV_OK);
        assert(sv_app_spells_edit(app, generation, SV_EDIT_ACCEPT) == SV_OK);
        unsigned char expected[] = {
            155, 3, 0, 0, (unsigned char)(accepted_codes[n] >> 8), (unsigned char)accepted_codes[n], 0,
            0,   0, 0, 0};
        SvOutput form = sv_app_take_output(app, generation, output, sizeof(output));
        assert(form.result == SV_OK && form.size == sizeof(expected) &&
               !memcmp(output, expected, sizeof(expected)));
        assert(!sv_app_take_output(app, generation, output, sizeof(output)).size);
    }
    app_tome(app,0);
    app_key(app,'m');app_key(app,'a');
    const unsigned char server_choice[]={79,0,0,0,0};
    app_feed(app,server_choice,sizeof(server_choice));
    assert(!sv_app_spells_view(app)->choose_only); /* Busy owner defers request. */
    app_key(app,27);app_key(app,27);
    SvStep resumed=sv_app_step(app,256);
    assert(resumed.result==SV_OK||resumed.result==SV_WAITING);
    assert(sv_app_spells_view(app)->choose_only&&sv_app_spells_view(app)->fixed_book);
    app_key(app,'A');
    assert(!sv_app_take_output(app,generation,output,sizeof(output)).size);
    app_key(app,'a');
    SvOutput selected=sv_app_take_output(app,generation,output,sizeof(output));
    const unsigned char reply[]={79,0,0,0,0};
    assert(selected.result==SV_OK&&selected.size==sizeof(reply)&&!memcmp(output,reply,sizeof(reply)));
    app_feed(app,server_choice,sizeof(server_choice));
    app_key(app,27);
    assert(sv_app_spells_view(app)->stage==SV_SPELL_CLOSED&&
           !sv_app_take_output(app,generation,output,sizeof(output)).size);
    assert(sv_app_destroy(app) == SV_OK);
    sv_lua_destroy(lua);
    char overlay[4096];
    assert(snprintf(overlay, sizeof(overlay), "%s/s_convey.lua", scripts) > 0);
    assert(!unlink(overlay) && !rmdir(scripts) && !rmdir(user));
    puts("C024 app: wire models -> Abilities -> school #/list/name/extra0/item-1, live stun and reload PASS");
}
#include "form-macros.inc"

int main(int argc, char **argv)
{
    skills = sv_skills_create();
    items = sv_items_create();
    metadata = sv_spells_create();
    assert(skills && items && metadata);
    context = (SvSpellContext){.generation = 1,
                               .skills = skills,
                               .items = items,
                               .spells = metadata,
                               .version = {4, 9, 4, 0, 0, 0},
                               .show_lists = true};
    metadata_cases();
    server_spell_wire();
    generic_and_techniques();
    mimic_and_breath();
    trap_and_mycorrhiza();
    school_and_runes(argc > 1 ? argv[1] : "lib");
    chat_boundary_resource(argc > 1 ? argv[1] : "lib");
    app_school_integration(argc > 1 ? argv[1] : "lib");
    form_macro_integration();
    sv_spells_destroy(metadata);
    sv_items_destroy(items);
    sv_skills_destroy(skills);
    puts("C024 production metadata, dispatch, wire, identity, cancel, school callbacks and runecraft PASS");
    return 0;
}
