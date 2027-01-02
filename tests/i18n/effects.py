"""Check actual bindings and placeholder parity across the effect catalogs."""
import re
from pathlib import Path


def effects(lang):
    rows = (Path('lib/locale') / lang / 'server.tsv').read_text(encoding='utf-8').splitlines()
    return dict(row.split('\t', 1) for row in rows if row.startswith('msg.fx.'))


def slots(pattern):
    return sorted(re.findall(r'\{\w+\}', pattern))


english, russian = effects('en'), effects('ru')
assert russian.keys() == english.keys()
for key in english:
    assert slots(english[key]) == slots(russian[key]), key

used = set()
for file in ('skills', 'xtra1', 'xtra2', 'spells1', 'spells2', 'cmd5', 'object1'):
    source = Path(f'src/server/{file}.c').read_text(encoding='utf-8')
    used.update(re.findall(r'"(msg\.fx\.[a-z0-9._]+)"', source))
assert used == english.keys(), used ^ english.keys()

for phase in ('gain', 'lose'):
    for number in ('one', 'many'):
        # No venom identity may be substituted before the item is known.
        assert slots(russian[f'msg.fx.brand.{phase}.unknown.{number}']) == ['{name}']
        assert slots(russian[f'msg.fx.brand.{phase}.venom.{number}']) == ['{extra}', '{name}']
print(f'i18n {len(used)} effect messages, references and arguments OK')
