from audit import scan

sample = r'''
// msg_print(Ind, "Ignore");
msg_format(Ind, format("Player %s, ", p), "argument");
/* msg_print(i, "ignored"); */
msg_print(Ind, tr("ui.exit", "Exit"));
prt("Hello, " /* comment */ "world)", 0, 0);
c_put_str(COLOUR, format("Hello %s", name), 0, 0);
msg_print(Ind, "\377y%s");
msg_format(Ind, "\375\377%c[%s] %s", attr, name, message);
msg_print(Ind, user_input);
msg_print_near_site(y, x, &wpos, Ind, TRUE, "Another message.");
msg_composed(i, "msg.test", (struct locale_args){.name = name}, format("Hello %s", name));
'''
assert list(scan(sample)) == [
    (3, 'msg_format', 'Player %s,'),
    (6, 'prt', 'Hello, world)'),
    (7, 'c_put_str', 'Hello %s'),
    (11, 'msg_print_near_site', 'Another message.'),
]
print('i18n audit lexer OK')

conditional = """
#if 0 /* retired */
msg_print(i,"Old");
#ifdef OPTIONAL
msg_print(i,"Also old");
#endif
#elif FEATURE
msg_print(i,"Optional");
#else
msg_print(i,"Default");
#endif
#if 1
msg_print(i,"Active");
#else
msg_print(i,"Removed");
#endif
"""
assert list(scan(conditional)) == [(8,'msg_print','Optional'),(10,'msg_print','Default'),(13,'msg_print','Active')]
lua = r"""
-- msg_print(i, "ignored")
msg_print(i, 'Hello '..name.."!") -- comment
msg_print(i, format("Level %d", level))
msg_print(i, [[one -- two]])
msg_print(i, user_text)
spell_notice(i, "spell.test", "", "Ignored")
"""
assert list(scan(lua, lua=True)) == [(3,'msg_print','Hello !'),(4,'msg_print','Level %d'),(5,'msg_print','one -- two')]
print('i18n conditional branches and Lua OK')
assert not list(scan('--[[ retired\nmsg_print(i,"obsolete")\n]]', lua=True))
assert list(scan('''/* disabled directive
#if 0
*/
#if 0 /* feature */ || ON
msg_print(i, "URL http://foo");
#endif
''')) == [(5, 'msg_print', 'URL http://foo')]

assert not list(scan(r'Term_putstr(2, y, -1, 0, macro_example(key, tr("ui.test","AFK"), 33, ":/afk\\r"));'))
assert list(scan(r'Term_putstr(2, y, -1, 0, macro_example(key, "Untranslated", 33, ":/afk\\r"));')) == [(1, 'Term_putstr', 'Untranslated')]
