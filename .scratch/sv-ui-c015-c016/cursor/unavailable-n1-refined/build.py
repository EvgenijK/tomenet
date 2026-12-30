#!/usr/bin/env python3
"""Refine selected N1 with reddish forged steel; preserve pointer geometry.
Run: python3 .scratch/sv-ui-c015-c016/cursor/unavailable-n1-refined/build.py
"""
from base64 import b64encode
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)
source = OUT.parent / 'unavailable-prototype/n1.svg'
svg = ET.parse(source).getroot()
svg.find(f'{{{NS}}}title').text = 'TomeNET SV / N1 refined / reddish forged steel'
svg.find(f'{{{NS}}}desc').text = ('Selected N1 direction, reddish steel refinement. '
    'Original pointer geometry and hotspot(4,3) preserved. Artwork awaiting approval; not integrated.')
defs = svg.find(f'{{{NS}}}defs')

# Paint broad metallic planes; avoid a uniform red overlay or a texture trace.
PALETTES = {
    'face': ['#f3d4c8', '#c89289', '#e9b5a8', '#a76b68', '#e6b3a6'],
    'upper': ['#dcaa9c', '#b7847b', '#814e50', '#b57c73', '#f0cbb9'],
    'lower': ['#593a3c', '#86504d', '#ae7167', '#d29988'],
    'bevel': ['#844f4d', '#c38d7c', '#f2d2bd', '#fff1db'],
    'groove': ['#e5b3a0', '#8e5852', '#ad7064', '#e4b49c'],
    'garnet': ['#f2b49b', '#d37960', '#aa4535', '#77352c'],
}
for gid, colors in PALETTES.items():
    stops = defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]').findall(f'{{{NS}}}stop')
    assert len(stops) == len(colors)
    for stop, color in zip(stops, colors): stop.set('stop-color', color)
# Remove unused legacy definitions rather than carry unrelated artwork along.
for child in list(defs):
    if child.attrib.get('id') not in PALETTES: defs.remove(child)
head = svg.find(f'{{{NS}}}g[@id="steel-head"]')
FLATS = {'silhouette': '#452c2c', 'lower-bevel': '#b9806e',
         'top-bevel': '#f2c9b3', 'ridge': '#fff0d8'}
for path in head:
    pid = path.attrib.get('id')
    if pid in FLATS: path.set('fill', FLATS[pid])
    if pid == 'groove-edge': path.set('stroke', '#f5d1b9')
    if pid == 'silhouette':
        path.set('stroke', '#172019'); path.set('stroke-width', '.7'); path.set('stroke-linejoin', 'round')

old_mark = svg.find(f'{{{NS}}}g[@id="unavailable-mark"]')
svg.remove(old_mark)
mark = ET.SubElement(svg, f'{{{NS}}}g', id='unavailable-mark')
def path(d, **attrs):
    return ET.SubElement(mark, f'{{{NS}}}path', {'d': d, **{k.replace('_', '-'): str(v) for k, v in attrs.items()}})
ring = 'M21.1 28 a6.9 6.9 0 1 0 13.8 0 a6.9 6.9 0 1 0 -13.8 0'
slash = 'M23.1 23.1 L32.9 32.9'
path('M19.5 28 a8.5 8.5 0 1 0 17 0 a8.5 8.5 0 1 0 -17 0', fill='#152019')
# Both dark silhouettes precede both coloured faces, making the joint continuous.
path(ring, fill='none', stroke='#152019', stroke_width='4.1')
path(slash, fill='none', stroke='#152019', stroke_width='4.5', stroke_linecap='round')
path(ring, fill='none', stroke='url(#garnet)', stroke_width='2.7')
path(slash, fill='none', stroke='url(#garnet)', stroke_width='2.7', stroke_linecap='round')
path('M21.3 27.3 A6.7 6.7 0 0 1 27.3 21.3', fill='none', stroke='#f8d0ae', stroke_width='.4', stroke_linecap='round')
path('M23.25 22.9 L33 32.65', fill='none', stroke='#f3bd9e', stroke_width='.35', stroke_linecap='round')
target = OUT / 'n1-red.svg'
ET.ElementTree(svg).write(target, encoding='utf-8', xml_declaration=True)

def render(p, n=None):
    dst = p.with_name(f'{p.stem}-{n}.png') if n else p.with_suffix('.png')
    args = ['rsvg-convert', str(p), '-o', str(dst)]
    if n: args += ['-w', str(n), '-h', str(n)]
    subprocess.run(args, check=True)
    return dst

assert not svg.findall(f'.//{{{NS}}}image')
ids = [e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
assert len(ids) == len(set(ids))
original_head = ET.parse(source).getroot().find(f'{{{NS}}}g[@id="steel-head"]')
assert [p.attrib['d'] for p in head] == [p.attrib['d'] for p in original_head]
for e in svg.iter():
    for value in e.attrib.values():
        if value.startswith('url(#'): assert value[5:-1] in ids
report = {'hotspot40': [4, 3], 'head_geometry_unchanged': True, 'paths': len(svg.findall(f'.//{{{NS}}}path')), 'pngs': {}}
for n in (32, 40, 48, 64, 200):
    im = Image.open(render(target, n))
    alpha = im.getchannel('A'); box = alpha.getbbox()
    assert im.mode == 'RGBA' and im.size == (n, n) and alpha.getextrema() == (0, 255)
    assert box and 0 < box[0] and 0 < box[1] and box[2] < n and box[3] < n
    report['pngs'][n] = {'hotspot': [round(n*.1), round(n*.075)], 'bounds': box}
(OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')

def uri(p):
    mime = 'jpeg' if p.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(p.read_bytes()).decode()
parts = [f'<svg xmlns="{NS}" width="1080" height="870"><rect width="1080" height="870" fill="#0c160f"/>']
def text(x, y, s, n=14, c='#dce1d4'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x, y, w, h, c):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def image(p, x, y, w, h=None):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" href="{uri(p)}"/>')
text(24, 36, 'N1 / красноватая кованая стрелка', 26)
text(24, 65, 'Тёплые красные плоскости · светлые стальные кромки · тёмный внешний край', 15, '#c7b174')
capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i, (prefix, title) in enumerate([(source.with_suffix(''), 'Было / нейтральная сталь'), (target.with_suffix(''), 'N1 / красноватая сталь')]):
    x = 20 + 530*i
    rect(x, 88, 510, 260, '#152019'); text(x+18, 120, title, 20, '#e8c687')
    image(prefix.with_name(prefix.name+'-200.png'), x+155, 135, 200)
    text(x+18, 375, 'PNG 1:1 · 32 / 40 / 48 px', 15, '#c7b174')
    for row, bg in enumerate(('#07110a', '#e0e3d6', '#698065', None)):
        y = 393 + row*94
        if bg: rect(x, y, 510, 82, bg)
        else:
            parts.append(f'<svg x="{x}" y="{y}" width="510" height="82" viewBox="780 594 510 82">')
            image(capture, 0, 0, 1932, 1208); parts.append('</svg>')
        for j, n in enumerate((32, 40, 48)):
            px = x+62+j*164
            image(prefix.with_name(f'{prefix.name}-{n}.png'), px, y+4, n)
            text(px, y+69, str(n)+' px', 11, '#283d2c' if row == 1 else '#e0e6d4')
text(24, 802, 'Сохранены контур и точка действия (4,3). Кольцо и перемычка сопряжены без тёмных разрывов.', 14, '#e8c687')
text(24, 840, 'SVG + прозрачные PNG32/40/48/64 · исторический фон карты · версия для оценки', 13, '#aebba3')
(OUT / 'presentation.svg').write_text(''.join(parts) + '</svg>')
render(OUT / 'presentation.svg')
print(OUT / 'presentation.png')
