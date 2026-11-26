#!/usr/bin/env python3
"""N1: stronger red steel and a continuous, bevelled prohibition emblem.
Run: python3 .scratch/sv-ui-c015-c016/cursor/unavailable-n1-crimson/build.py
"""
from base64 import b64encode
import json
from math import sqrt
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)
SOURCE = OUT.parent / 'unavailable-n1-refined/n1-red.svg'
svg = ET.parse(SOURCE).getroot()
svg.find(f'{{{NS}}}title').text = 'TomeNET SV / N1 / crimson steel and forged prohibition emblem'
svg.find(f'{{{NS}}}desc').text = ('Stronger red N1 refinement. Continuous ring and diagonal with two '
    'transparent apertures, narrow bevels, dark contour. Hotspot(4,3); artwork only.')
defs = svg.find(f'{{{NS}}}defs')
palettes = {
    'face': ['#ffb39a', '#df6355', '#ef826c', '#b83d39', '#e96652'],
    'upper': ['#e9705b', '#bd433e', '#842f36', '#bf4a42', '#f9a47e'],
    'lower': ['#5d202b', '#922b32', '#ba3b36', '#e86a50'],
    'bevel': ['#8c302f', '#d27459', '#ffd7ac', '#fff0cc'],
    'groove': ['#f39677', '#8a302f', '#b8483b', '#ef9a78'],
}
for gid, colors in palettes.items():
    stops = defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]').findall(f'{{{NS}}}stop')
    assert len(stops) == len(colors)
    for stop, color in zip(stops, colors): stop.set('stop-color', color)
defs.remove(defs.find(f'{{{NS}}}linearGradient[@id="garnet"]'))
head = svg.find(f'{{{NS}}}g[@id="steel-head"]')
flats = {'silhouette': '#4c2027', 'lower-bevel': '#c45d49',
         'top-bevel': '#ffd0a3', 'ridge': '#ffe6be'}
for p in head:
    if p.attrib.get('id') in flats: p.set('fill', flats[p.attrib['id']])
    if p.attrib.get('id') == 'groove-edge': p.set('stroke', '#f6ba8f')

def gradient(gid, stops):
    g = ET.SubElement(defs, f'{{{NS}}}linearGradient', id=gid,
                      gradientUnits='userSpaceOnUse', x1='21', y1='20', x2='34', y2='36')
    for offset, color in stops:
        ET.SubElement(g, f'{{{NS}}}stop', offset=str(offset), **{'stop-color': color})

gradient('emblem-bevel', [(0, '#ffd2a4'), (.22, '#ef9779'), (.52, '#ae3e37'), (1, '#69212b')])
gradient('emblem-face', [(0, '#f17b61'), (.35, '#df493b'), (.68, '#c13131'), (1, '#94232e')])

def emblem(radius, aperture_radius, half_bar, cx=28, cy=28):
    """One connected face: circle minus two exact circular-segment apertures.

    Chords at perpendicular distance +/-half_bar form an integral 45-degree
    bar. Apertures meet the inner ring on the circle, with no overlapping caps.
    """
    d = f'M{cx-radius:.5f} {cy} a{radius} {radius} 0 1 0 {2*radius} 0 a{radius} {radius} 0 1 0 {-2*radius} 0 Z'
    length = sqrt(aperture_radius**2 - half_bar**2)
    for sign, sweep in ((1, 1), (-1, 0)):
        ax = cx + (-length - sign*half_bar)/sqrt(2)
        ay = cy + (-length + sign*half_bar)/sqrt(2)
        bx = cx + (length - sign*half_bar)/sqrt(2)
        by = cy + (length + sign*half_bar)/sqrt(2)
        d += (f' M{ax:.5f} {ay:.5f} L{bx:.5f} {by:.5f}'
              f' A{aperture_radius} {aperture_radius} 0 0 {sweep} {ax:.5f} {ay:.5f} Z')
    return d

svg.remove(svg.find(f'{{{NS}}}g[@id="unavailable-mark"]'))
mark = ET.SubElement(svg, f'{{{NS}}}g', id='unavailable-mark')
def path(pid, d, **attrs):
    return ET.SubElement(mark, f'{{{NS}}}path', {'id': pid, 'd': d,
                         **{k.replace('_', '-'): str(v) for k, v in attrs.items()}})

body = emblem(8.15, 5.25, 1.5)
face = emblem(7.56, 5.72, 1.03)
# A dark edge follows outer perimeter AND aperture edges. No opaque backing disc.
path('emblem-body', body, fill='url(#emblem-bevel)', fill_rule='evenodd',
     stroke='#211b18', stroke_width='.8', stroke_linejoin='round')
path('emblem-front', face, fill='url(#emblem-face)', fill_rule='evenodd')
TARGET = OUT / 'n1-crimson.svg'
ET.ElementTree(svg).write(TARGET, encoding='utf-8', xml_declaration=True)

def render(p, n=None):
    dst = p.with_name(f'{p.stem}-{n}.png') if n else p.with_suffix('.png')
    args = ['rsvg-convert', str(p), '-o', str(dst)]
    if n: args += ['-w', str(n), '-h', str(n)]
    subprocess.run(args, check=True)
    return dst

assert not svg.findall(f'.//{{{NS}}}image')
ids = [e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
assert len(ids) == len(set(ids))
previous_head = ET.parse(SOURCE).getroot().find(f'{{{NS}}}g[@id="steel-head"]')
assert [p.attrib['d'] for p in head] == [p.attrib['d'] for p in previous_head]
for e in svg.iter():
    for value in e.attrib.values():
        if value.startswith('url(#'): assert value[5:-1] in ids
report = {'hotspot40': [4, 3], 'pointer_geometry_unchanged': True,
          'emblem': {'centre': [28, 28], 'outer_radius': 8.15,
                     'aperture_radius': 5.25, 'bar_width': 3,
                     'construction': 'continuous compound paths; two transparent apertures'}, 'pngs': {}}
for n in (32, 40, 48, 64, 200):
    im = Image.open(render(TARGET, n)); alpha = im.getchannel('A'); box = alpha.getbbox()
    assert im.mode == 'RGBA' and im.size == (n, n) and alpha.getextrema() == (0, 255)
    assert box and 0 < box[0] and 0 < box[1] and box[2] < n and box[3] < n
    # Inside either aperture the game is visible, not a dark medallion backing.
    if n >= 40:
        for xy in ((25, 30), (30, 25)):
            assert alpha.getpixel(tuple(round(v*n/40) for v in xy)) == 0
    report['pngs'][n] = {'hotspot': [round(n*.1), round(n*.075)], 'bounds': box}
(OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')

def uri(p):
    mime = 'jpeg' if p.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(p.read_bytes()).decode()
parts = [f'<svg xmlns="{NS}" width="1080" height="940"><rect width="1080" height="940" fill="#0c160f"/>']
def text(x, y, s, n=14, c='#dce1d4'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x, y, w, h, c):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def image(p, x, y, w, h=None):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" href="{uri(p)}"/>')
text(24, 36, 'N1 / насыщенный красный и цельный знак запрета', 25)
text(24, 65, 'Красные плоскости · узкие металлические фаски · точный круг и встроенная диагональ', 14, '#c7b174')
capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i, (prefix, title) in enumerate([(SOURCE.with_suffix(''), 'Было / красноватый N1'), (TARGET.with_suffix(''), 'Новый N1 / насыщенный красный')]):
    x = 20 + 530*i
    rect(x, 88, 510, 260, '#152019'); text(x+18, 120, title, 19, '#e8c687')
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
rect(20, 784, 1040, 94, '#152019')
text(38, 810, 'Знак запрета: единая форма обода и полосы, две прозрачные прорези.', 15, '#e8c687')
text(38, 837, 'Тёмный край поддерживает внешний и внутренний контуры; отдельная светлая дуга убрана.', 14)
text(38, 863, 'Геометрия стрелки и hotspot(4,3) сохранены.', 14)
text(24, 916, 'SVG + прозрачные PNG32/40/48/64 · исторический фон карты · версия для оценки', 13, '#aebba3')
(OUT / 'presentation.svg').write_text(''.join(parts) + '</svg>')
render(OUT / 'presentation.svg')
print(OUT / 'presentation.png')
