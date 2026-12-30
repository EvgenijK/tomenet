#!/usr/bin/env python3
"""Compare G3 with and without the four G2 direction marks. Scratch only."""
from pathlib import Path
from base64 import b64encode
from copy import deepcopy
import subprocess
import xml.etree.ElementTree as ET

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = '{http://www.w3.org/2000/svg}'
ET.register_namespace('', NS[1:-1])
base = ET.parse(OUT.parent/'target-prototype/g3.svg').getroot()
marked = deepcopy(base)
marked.find(NS+'title').text = 'TomeNET SV target — G3-B: corners and direction marks'
source = ET.parse(OUT.parent/'target-prototype/g2.svg').getroot()
# G2 places its four direction marks inside rotated groups; the ring is separate.
for group in source.findall(NS+'g'):
    marked.append(deepcopy(group))
forms = {'g3-a': base, 'g3-b': marked}


def raster(source, target, size=None):
    args = ['rsvg-convert', str(source), '-o', str(target)]
    if size:
        args += ['-w', str(size), '-h', str(size)]
    subprocess.run(args, check=True)


for key, root in forms.items():
    svg = OUT/f'{key}.svg'
    ET.ElementTree(root).write(svg, encoding='unicode')
    for size in (32, 40, 48, 240):
        raster(svg, OUT/f'{key}-{size}.png', size)


def uri(path):
    mime = 'jpeg' if path.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(path.read_bytes()).decode()


parts = ['''<svg xmlns="http://www.w3.org/2000/svg" width="720" height="892"><rect width="720" height="892" fill="#0b130e"/>
<style>text{font-family:DejaVu Sans,sans-serif;fill:#dedfcf;font-size:13px}.sub{fill:#c9af66;font-size:12px}.small{fill:#aebaa3;font-size:11px}</style>
<text x="24" y="38" style="font-size:26px">TomeNET SV / варианты G3</text>
<text x="24" y="65" class="sub">Угловые скобы · четыре метки как у G2 · прозрачный центр</text>''']


def png(key, size, x, y):
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="{uri(OUT/f"{key}-{size}.png")}"/>')


capture = ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i, (key, title, subtitle) in enumerate([
    ('g3-a', 'G3-A · исходные скобы', 'Без дополнительных меток'),
    ('g3-b', 'G3-B · скобы с метками', 'Добавлены четыре чёрточки из G2'),
]):
    x = 16+i*352
    parts.append(f'<rect x="{x}" y="86" width="336" height="744" fill="#111b14" stroke="#3e4b34"/>')
    parts.append(f'<text x="{x+14}" y="118" style="font-size:19px">{title}</text>')
    parts.append(f'<text x="{x+14}" y="142" class="small">{subtitle}</text>')
    png(key,240,x+48,154)
    parts.append(f'<text x="{x+14}" y="404" class="small">Увеличено ×6; ниже — PNG 1:1</text>')
    for row,bg in enumerate(('#040a06','#e1e2d5')):
        y=422+row*88
        parts.append(f'<rect x="{x+14}" y="{y}" width="308" height="77" fill="{bg}" stroke="#3e4b34"/>')
        for j,size in enumerate((32,40,48)):
            px=x+38+j*97
            png(key,size,px,y+5)
            color='#aebaa3' if row==0 else '#344731'
            parts.append(f'<text x="{px+5}" y="{y+67}" style="font-size:11px;fill:{color}">{size} px</text>')
    parts.append(f'<text x="{x+14}" y="617" class="sub">На карте · 32 / 40 / 48 px</text>')
    parts.append(f'<svg x="{x+19}" y="633" width="298" height="130" viewBox="780 594 298 130"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
    for size,hx,hy in ((32,48,48),(40,143,80),(48,247,46)):
        png(key,size,x+19+hx-size/2,633+hy-size/2)
    parts.append(f'<text x="{x+14}" y="802" class="small">Hotspot — центр; угловые скобы сохранены.</text>')
parts.append('''<text x="24" y="858" class="small">Малые PNG 1:1 при 100% просмотра. Карта — historical HTML capture.</text>
<text x="24" y="880" class="sub">В клиент пока не встроено. Слева G3 без изменений, справа дополнительный вариант.</text></svg>''')
sheet=OUT/'presentation.svg'
sheet.write_text(''.join(parts))
raster(sheet,OUT/'presentation.png')
print(OUT/'presentation.png')
