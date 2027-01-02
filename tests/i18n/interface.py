"""Check static menu rows, including colour codes and translated hotkey labels."""
import ast
import pathlib
import re

def dictionary(lang):
    path = pathlib.Path('lib/locale', lang, 'ui.tsv')
    return dict(line.split('\t', 1) for line in path.read_text().splitlines() if '\t' in line)

en, ru = dictionary('en'), dictionary('ru')
regions = ('social', 'wizard', 'knowledge', 'power', 'window', 'macro', 'autoins', 'tiles', 'palette')
literal = r'"(?:[^"\\]|\\.)*"'
translate = re.compile(r'\btr\("(ui\.(?:' + '|'.join(regions) + r')\.[a-z0-9._]+)", (' + literal + r')\)')
display = re.compile(r'Term_putstr\(\s*(\d+), [^,]+, -1, [^,]+, (?:format\()?(' + literal + r')')
rows = set()
for file in ('c-cmd', 'c-util', 'nclient', 'c-spell'):
    source = pathlib.Path('src/client', file + '.c').read_text()
    for key, fallback in translate.findall(source):
        assert en[key] == ast.literal_eval(fallback), key
        assert ru[key].count('\\') == en[key].count('\\'), key
    for line in source.splitlines():
        match = display.search(translate.sub('"%s"', line))
        slots = translate.findall(line)
        if not slots or not match:
            continue
        template = ast.literal_eval(match[2])
        if template.count('%s') != len(slots) or '%' in template.replace('%s', '').replace('%%', ''):
            continue  # Numeric or variable-width arguments need a runtime test.
        text = template % tuple(ru[key] for key, _ in slots)
        width = len(re.sub(r'\xff.', '', text))
        col = int(match[1])
        edge = 40 if slots[0][0].startswith('ui.knowledge.') and col == 5 else 80
        assert width + col <= edge, (file, col, width, text)
        rows.add(text)
assert len(rows) > 60
print('i18n static UI rows and literal macro escapes OK:', len(rows))

# The right column consists of canonical macro syntax. Each translation must
# leave a separator before the example and fit the original 80-cell terminal.
example = re.compile(r"Term_putstr\((\d+), [^,]+, -1, [^,]+, macro_example\('.', .*?, (\d+), (" + literal + r")\)\)")
examples = set()
for line in pathlib.Path('src/client/c-util.c').read_text().splitlines():
    match = example.search(line)
    if not match:
        continue
    (key, _), = translate.findall(line)
    col, width, action = int(match[1]), int(match[2]), ast.literal_eval(match[3])
    assert len(ru[key]) < width and len(en[key]) < width, key
    assert col + 3 + width + len(action) <= 80, (key, action)
    examples.add(action)
assert {r':/rec\r', r'\e)*tf-', r'\e)S0', r'\e)x0', r':/dis Fa\r'} <= examples
print('i18n macro action columns OK:', len(examples))

# The server uses columns 2 and 3 of both tables in PKT_TITLE.
tables = pathlib.Path('src/server/tables.c').read_text()
names = set()
for table in ('player_title', 'player_title_special'):
    body = tables.split('cptr ' + table + '[', 1)[1].split('\n};', 1)[0]
    for line in body.splitlines():
        if line.strip().startswith('{"'):
            names.update(re.findall(r'"([^"]*)"', line)[2:4])

def ranks(lang):
    path = pathlib.Path('lib/locale', lang, 'events.tsv')
    return dict(x.split('\t', 1) for x in path.read_text().splitlines() if x.startswith('rank.'))

a, b = ranks('en'), ranks('ru')
assert set(a.values()) == names and set(a) == set(b)
assert all(0 < len(name) <= 12 for name in b.values())
print('i18n short class ranks OK:', len(names))
