"""Brighter H2: editable white-steel SVG, PNG exports and comparison."""
from pathlib import Path
from copy import deepcopy
import subprocess
import xml.etree.ElementTree as ET

OUT = Path(__file__).resolve().parent
NS = '{http://www.w3.org/2000/svg}'
ET.register_namespace('', NS[1:-1])
base = ET.parse(OUT.parent / 'forged-head-vector/forged-head.svg').getroot()
previous = ET.parse(OUT.parent / 'interactive-h2-refined/h2-b-maximum.svg').getroot()
bright = deepcopy(previous)

def get(root, ident):
    return next(e for e in root.iter() if e.get('id') == ident)

palettes = {
    'face': ['#ffffff', '#ffffff', '#ffffff', '#fafcff', '#ffffff'],
    'upper': ['#ffffff', '#f8fbff', '#ffffff', '#ffffff', '#ffffff'],
    'lower': ['#a0afbb', '#dce5eb', '#f6faff', '#ffffff'],
    'bevel': ['#f4f9ff', '#ffffff', '#ffffff', '#ffffff'],
    'groove': ['#ffffff', '#a3b3bf', '#d9e5ed', '#ffffff'],
}
for ident, colors in palettes.items():
    for stop, color in zip(get(bright, ident), colors):
        stop.set('stop-color', color)
get(bright, 'ridge').set('fill', '#ffffff')
get(bright, 'top-bevel').set('fill', '#ffffff')
get(bright, 'lower-bevel').set('fill', '#f9fcff')
get(bright, 'groove-edge').set('stroke', '#ffffff')
for path in get(bright, 'contrast-edge'):
    path.set('stroke-width', '.9')
    path.set('stroke', '#20303a')
# Quiet grain becomes distracting on white metal; keep only the broad facets.
bright.remove(get(bright, 'steel-grain'))
get(bright, 'steel-head').append(ET.fromstring(
    '<path xmlns="http://www.w3.org/2000/svg" id="facet-seam" '
    'd="M16.85 17.25 L28.6 17.9" fill="none" stroke="#8297a7" '
    'stroke-width=".15"/>'))
bright.find(NS + 'title').text = 'TomeNET SV — H2-C, bright white steel'
bright.find(NS + 'desc').text = '2026-11-26. Brighter interactive proposal. White upper faces, silver lower face, thin dark edge. Same outline and NW apex. Vector paths and gradients; no glow or animation.'

def render(name, root, sizes=(32, 40, 48)):
    path = OUT / f'{name}.svg'
    ET.ElementTree(root).write(path, encoding='unicode')
    ET.parse(path)
    for size in sizes:
        subprocess.run(['rsvg-convert', str(path), '-w', str(size), '-h', str(size), '-o', str(OUT / f'{name}-{size}.png')], check=True)

render('h2-c-white-steel', bright)
forms = [('default', base), ('h2-b', previous), ('h2-c', bright)]
pieces = ['<svg xmlns="http://www.w3.org/2000/svg" width="900" height="590" viewBox="0 0 900 590">', '<rect width="900" height="590" fill="#0a120d"/>']

def text(x, y, value, size=14, color='#dedfce'):
    pieces.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{color}">{value}</text>')

def art(key, root, x, y, size):
    markup = ''.join(ET.tostring(e, encoding='unicode') for e in root if e.tag not in (NS+'title', NS+'desc'))
    for ident in sorted([e.get('id') for e in root.iter() if e.get('id')], key=len, reverse=True):
        markup = markup.replace(f'id="{ident}"', f'id="{key}-{ident}"').replace(f'url(#{ident})', f'url(#{key}-{ident})')
    pieces.append(f'<svg x="{x}" y="{y}" width="{size}" height="{size}" viewBox="0 0 40 40">{markup}</svg>')

text(24, 40, 'TomeNET SV / H2 — белая сталь', 28)
text(24, 69, 'Больше светлой площади · светлее нижняя грань · тоньше тёмная кромка', 14, '#d4b96a')
for i, (key, root) in enumerate(forms):
    x = 18 + i * 294
    pieces.append(f'<rect x="{x}" y="90" width="276" height="458" fill="#111c14" stroke="#424e37"/>')
    text(x+14, 120, ['DEFAULT', 'ПРЕЖНИЙ H2-B', 'НОВЫЙ H2-C'][i], 19)
    art(key+'-hero', root, x+12, 140, 250)
    for row, color in enumerate(('#030b06', '#dfdfd0')):
        y = 394 + row*70
        pieces.append(f'<rect x="{x+12}" y="{y}" width="252" height="60" fill="{color}" stroke="#45513b"/>')
        for j, size in enumerate((32,40,48)):
            px = x + 23 + j*81
            art(f'{key}-r{row}-{size}', root, px, y+3, size)
            text(px+size, y+48, str(size), 10, '#a0ad96' if row==0 else '#4c5f4c')
text(24, 576, '32 / 40 / 48 px при 100% просмотра. Форма и остриё сохранены; в клиент пока не встроен.', 12, '#abb9a4')
pieces.append('</svg>')
sheet = OUT / 'presentation.svg'
sheet.write_text(''.join(pieces))
ET.parse(sheet)
subprocess.run(['rsvg-convert', str(sheet), '-o', str(OUT/'presentation.png')], check=True)
print('Rendered H2-C SVG, transparent 32/40/48 PNG and comparison.')
