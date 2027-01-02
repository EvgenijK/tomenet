#include "i18n.h"
#include "lua.h"
#include "lualib.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int display(lua_State *L) {
	lua_pushstring(L, spell_display(lua_tostring(L, 1), lua_tostring(L, 2), lua_tonumber(L, 3)));
	return 1;
}

static int bitop(lua_State *L) {
	unsigned a = (unsigned)lua_tonumber(L, 1), b = (unsigned)lua_tonumber(L, 2);
	int op = lua_tonumber(L, 3);
	lua_pushnumber(L, op == 1 ? a | b : op == 2 ? a & b : a << (b & 31));
	return 1;
}

static void simulate_runes(lua_State *L, int localized) {
	lua_register(L, "bitop", bitop);
	assert(!lua_dostring(L,
		"function bor(a,b) return bitop(a,b,1) end "
		"function band(a,b) return bitop(a,b,2) end "
		"function bshl(a,b) return bitop(a,b,3) end "));
	assert(!lua_dofile(L, "lib/scpt/runecraft.lua"));
	assert(!lua_dostring(L,
		"player={cmp=50} function rspell_level() return 5 end "
		"function rspell_skill() return 5 end function rspell_ability() return 10 end "
		"function rspell_cost() return 2 end function rspell_failure() return 12 end "
		"function rspell_damage() return 2,6,8 end function rspell_radius() return 2 end "
		"function rspell_duration() return 4 end "
		"function rspell_sval() return LITE end "
		"assert(rspell_name(MDRT+BOLT)=='moderate light bolt') "
		"function c_prt(color,text,y,x) if y==13 then row=text end end "
		"rcraft_prt(0,1) rcraft_prt(R2,1) rcraft_prt(ENHA,1) rcraft_prt(MDRT,1) "
		"prompt=rcraft_com(0) "
		"assert(rspell_name(MDRT+BOLT)=='moderate light bolt')"));
	lua_getglobal(L, "prompt");
	assert(strstr(lua_tostring(L, -1), localized ? "Руна" : "Runes"));
	lua_getglobal(L, "row");
	const char *row = lua_tostring(L, -1);
	assert(row && strstr(row, localized ? "Стрела" : "bolt") && strstr(row, "2d6"));
	assert(strstr(row, localized ? "ур." : "dam"));
	assert(utf8_cells(row) <= 64);
}

static void simulate_book(int localized) {
	lua_State *L = lua_open(0);
	assert(L);
	lua_baselibopen(L);
	lua_strlibopen(L);
	if (localized) lua_register(L, "spell_display", display);
	assert(!lua_dofile(L, "lib/scpt/s_aux.lua"));
	assert(!lua_dostring(L,
		"function c_prt(color,text,y,x) row=text end "
		"function prt(text,y,x) header=text end "
		"function get_level() return 5 end function get_mana() return 4 end "
		"function is_ok_spell() return nil end function spell_chance() return 15 end "
		"function spell(s) return {name='Fire Bolt I'} end "
		"function school(s) return {name='Fire'} end "
		"school_book = {} __spell_school[1]={1} __spell_info[1]=function() return '2d6' end "
		"print_book2(0,-1,255,1) "
		"assert(spell(1).name=='Fire Bolt I')"));
	lua_getglobal(L, "row");
	const char *s = lua_tostring(L, -1);
	assert(s && strstr(s, localized ? "Огненная стрела I" : "Fire Bolt I"));
	assert(strstr(s, localized ? "Огонь" : "Fire"));
	assert(utf8_cells(s) == 59 && strstr(s, "15% 2d6"));
	lua_getglobal(L, "header");
	assert(strstr(lua_tostring(L, -1), localized ? "Школа" : "School"));
	assert(!lua_dostring(L,
		"function check_affect(s,n) if n ~= 'piety' then return 1 end end "
		"__spell_desc[1]={'Creates a globe of magical light.'} print_spell_desc(1,3)"));
	lua_getglobal(L, "row");
	assert(strstr(lua_tostring(L, -1), localized ? "сферу" : "globe"));
	simulate_runes(L, localized);
	lua_close(L);
}

int main(void) {
	i18n_set_language("ru");
	i18n_client_init("lib/");
	assert(!strcmp(spell_display("spell.name.", "Unknown", 0), "Unknown"));
	FILE *f = fopen("lib/locale/en/spells.tsv", "r");
	char buf[512];
	assert(f);
	while (fgets(buf, sizeof(buf), f)) {
		char *english = strchr(buf, '\t');
		assert(english);
		*english++ = 0;
		english[strcspn(english,"\r\n")] = 0;
		int width = !strncmp(buf,"spell.school.",13) ? 16 : !strncmp(buf,"spell.name.",11) ? 22 : 0;
		const char *translated = locale_event(LANG_RU, buf);
		assert(translated && utf8_cells(translated) <= (width ? width : 79));
		assert(!strcmp(spell_display("spell.", english, 0), translated));
		if (width) assert(utf8_cells(spell_display("spell.", english, width)) == width);
	}
	fclose(f);
	simulate_book(1);
	simulate_book(0);
	i18n_set_language("en");
	assert(!strcmp(spell_display("spell.name.", "Fire Bolt I", 0), "Fire Bolt I"));
	puts("i18n Lua books, columns, descriptions and fallback OK");
}
