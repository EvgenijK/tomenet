#!/usr/bin/env python3
"""Throwaway N1/N2/N3 unavailable cursor artwork and local preview.
Run: python3 .scratch/sv-ui-c015-c016/cursor/unavailable-prototype/build.py
"""
from base64 import b64encode
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)
NAMES = {'N1': 'Стрелка со знаком запрета', 'N2': 'Кованое кольцо', 'N3': 'Стрелка с крестом'}
HOTSPOTS = {'N1': (4, 3), 'N2': (20, 20), 'N3': (4, 3)}
BASE = ET.parse(OUT.parent / 'forged-head-vector/forged-head.svg').getroot()


def element(parent, tag, **attrs):
    return ET.SubElement(parent, f'{{{NS}}}{tag}', {k.replace('_', '-'): str(v) for k, v in attrs.items()})


def ring(parent, cx, cy, radius, stroke, width):
    return element(parent, 'path', d=f'M{cx-radius} {cy} a{radius} {radius} 0 1 0 {radius*2} 0 a{radius} {radius} 0 1 0 {-radius*2} 0',
                   fill='none', stroke=stroke, stroke_width=width)


def line(parent, d, stroke, width):
    return element(parent, 'path', d=d, fill='none', stroke=stroke, stroke_width=width, stroke_linecap='round', stroke_linejoin='round')


def render(path, n=None):
    target = path.with_name(f'{path.stem}-{n}.png') if n else path.with_suffix('.png')
    args = ['rsvg-convert', str(path), '-o', str(target)]
    if n:
        args += ['-w', str(n), '-h', str(n)]
    subprocess.run(args, check=True)
    return target


def uri(path):
    mime = 'jpeg' if path.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(path.read_bytes()).decode()


report = {'stage': 'concept, not selected or integrated', 'assets': {}}
for key, name in NAMES.items():
    svg = ET.Element(f'{{{NS}}}svg', width='40', height='40', viewBox='0 0 40 40')
    element(svg, 'title').text = f'TomeNET SV / {key} / {name}'
    element(svg, 'desc').text = 'Unavailable action cursor concept; hand-authored vector, no bitmap. Not a busy cursor.'
    defs = deepcopy(BASE.find(f'{{{NS}}}defs'))
    svg.append(defs)
    red = element(defs, 'linearGradient', id='garnet', x1='0', y1='0', x2='.75', y2='1')
    for off, color in [('0', '#f4b49a'), ('.25', '#d77c60'), ('.55', '#a84330'), ('1', '#743023')]:
        element(red, 'stop', offset=off, stop_color=color)
    steel = element(defs, 'linearGradient', id='ring-steel', x1='0', y1='0', x2='.85', y2='1')
    for off, color in [('0', '#f2f0df'), ('.35', '#b9c0b1'), ('.7', '#69786b'), ('1', '#d3d7c5')]:
        element(steel, 'stop', offset=off, stop_color=color)
    if key != 'N2':
        svg.append(deepcopy(BASE.find(f'{{{NS}}}g[@id="steel-head"]')))
    mark = element(svg, 'g', id='unavailable-mark')
    if key == 'N1':
        # The accepted pointer stays full size; a separate opaque badge covers its root.
        element(mark, 'path', d='M19.5 28 a8.5 8.5 0 1 0 17 0 a8.5 8.5 0 1 0 -17 0', fill='#122018')
        ring(mark, 28, 28, 6.9, '#122018', 4.1)
        ring(mark, 28, 28, 6.9, 'url(#garnet)', 2.6)
        line(mark, 'M23.1 23.1 L32.9 32.9', '#122018', 4.5)
        line(mark, 'M23.1 23.1 L32.9 32.9', 'url(#garnet)', 2.7)
        line(mark, 'M21.3 27.3 A6.7 6.7 0 0 1 27.3 21.3', '#f2c0a3', .45)
        line(mark, 'M23.25 22.9 L33 32.65', '#efac8e', .4)
    elif key == 'N2':
        # Large negative centre: no opaque disc hides the target beneath this cursor.
        ring(mark, 20, 20, 12.5, '#122018', 6)
        ring(mark, 20, 20, 12.5, 'url(#ring-steel)', 3.9)
        ring(mark, 20, 20, 12.5, '#953d2d', 1.5)
        line(mark, 'M11.2 11.2 L28.8 28.8', '#122018', 6.1)
        line(mark, 'M11.2 11.2 L28.8 28.8', 'url(#garnet)', 4)
        line(mark, 'M11.1 10.4 L29.3 28.6', '#f0b99b', .65)
        line(mark, 'M7.6 18.6 A12.45 12.45 0 0 1 18.6 7.6', '#faf3de', .55)
    else:
        # Open X without a backing disc, less coverage but more ambiguous meaning.
        cross = 'M22.3 23 L33.3 34 M33.3 23 L22.3 34'
        line(mark, cross, '#122018', 5.5)
        line(mark, cross, 'url(#garnet)', 3.1)
        line(mark, 'M22.2 22.55 L33.35 33.7 M33.1 22.55 L22 33.7', '#e7a587', .45)
    path = OUT / f'{key.lower()}.svg'
    ET.ElementTree(svg).write(path, encoding='utf-8', xml_declaration=True)
    assert not svg.findall(f'.//{{{NS}}}image')
    ids = [e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
    assert len(ids) == len(set(ids))
    report['assets'][key] = {'hotspot40': HOTSPOTS[key], 'pngs': {}}
    for n in (32, 40, 48, 64, 200):
        png = render(path, n)
        im = Image.open(png)
        assert im.mode == 'RGBA' and im.size == (n, n)
        alpha = im.getchannel('A'); bounds = alpha.getbbox()
        assert alpha.getextrema() == (0, 255)
        assert bounds and 0 < bounds[0] and 0 < bounds[1] and bounds[2] < n and bounds[3] < n
        report['assets'][key]['pngs'][n] = {'bounds': bounds, 'hotspot': [round(v*n/40) for v in HOTSPOTS[key]]}
(OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')

parts = [f'<svg xmlns="{NS}" width="1120" height="940"><rect width="1120" height="940" fill="#0c160f"/>']
def text(x, y, value, size=14, color='#dce1d4'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{color}">{value}</text>')
def rect(x, y, w, h, color):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{color}" stroke="#384936"/>')
def image(path, x, y, w, h=None):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" href="{uri(path)}"/>')
text(24, 36, 'Недоступное действие / три варианта курсора', 26)
text(24, 65, 'Выбранная сталь + тёплый красный акцент · тёмный край · без свечения', 15, '#c7b174')
capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i, (key, name) in enumerate(NAMES.items()):
    x = 20 + i*365
    rect(x, 88, 350, 274, '#152019')
    text(x+15, 120, key, 24, '#e8c687')
    text(x+15, 146, name, 16)
    image(OUT / f'{key.lower()}-200.png', x+75, 150, 200)
    text(x+15, 387, 'Реальный размер: 32 / 40 / 48 px', 14, '#c7b174')
    for row, bg in enumerate(('#07110a', '#e0e3d6', '#698065', None)):
        y = 405 + row*95
        if bg:
            rect(x, y, 350, 82, bg)
        else:
            parts.append(f'<svg x="{x}" y="{y}" width="350" height="82" viewBox="780 594 350 82">')
            image(capture, 0, 0, 1932, 1208); parts.append('</svg>')
        for j, n in enumerate((32, 40, 48)):
            px = x+38+j*108
            image(OUT / f'{key.lower()}-{n}.png', px, y+4, n)
            text(px, y+70, str(n), 11, '#283d2c' if row == 1 else '#e0e6d4')
    notes = {
        'N1': ['Сохраняет точку на кончике стрелки.', 'Запрет отделён от самого указателя.'],
        'N2': ['Самый крупный и явный знак запрета.', 'Точка действия переходит в центр.'],
        'N3': ['Компактнее кольца, меньше перекрывает.', 'Может читаться как ошибка / отмена.'],
    }
    for j, note in enumerate(notes[key]): text(x+12, 823+j*25, note, 13)
text(24, 894, 'Предпочтителен N1: сохраняет узнаваемую стрелку и явно обозначает запрет.', 16, '#e8c687')
text(24, 923, 'Дизайн-концепты · исторический фон карты · штатные состояния клиента пока не менялись', 13, '#aebba3')
(OUT / 'presentation.svg').write_text(''.join(parts) + '</svg>')
render(OUT / 'presentation.svg')

# Self-contained local UI study, no server and no game mutations.
data = {key: {'uri': uri(OUT / f'{key.lower()}-32.png'), 'name': name,
              'hotspot': report['assets'][key]['pngs'][32]['hotspot']} for key, name in NAMES.items()}
html = '''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / unavailable cursor prototype</title>
<style>*{box-sizing:border-box}body{margin:0;padding:28px 28px 110px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{line-height:1.5;max-width:960px}.note{color:#c7b174}.samples{display:grid;grid-template-columns:repeat(3,1fr);gap:16px}.sample{height:240px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}.hero{display:flex;align-items:center;gap:32px;margin-top:24px}.hero img{width:200px;height:200px}.switch{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;gap:20px;align-items:center;padding:10px 18px;border-radius:30px;background:#d8ddc9;color:#18291c}button{font:inherit;padding:8px 14px}output{min-width:270px;text-align:center}</style>
<h1>Прототип курсора недоступного действия</h1><p class="note">N1 / N2 / N3: стрелка со знаком запрета, отдельное кольцо, стрелка с крестом. Наведите мышь на фоновые области ниже. Это локальное сравнение artwork, состояние игры не меняется.</p>
<div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><div class="hero"><img alt="Выбранный курсор крупно"><p class="state"></p></div>
<div class="switch"><button id="prev" aria-label="Предыдущий вариант">←</button><output></output><button id="next" aria-label="Следующий вариант">→</button></div>
<script>const data=__DATA__,keys=Object.keys(data);let v=new URL(location).searchParams.get('variant')||'N1';if(!data[v])v='N1';
function show(){const d=data[v];document.querySelector('output').textContent=v+' · '+d.name;document.querySelector('.state').textContent=v+' · 32 px · hotspot('+d.hotspot.join(',')+') · только визуальный прототип';document.querySelector('.hero img').src=d.uri;document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+d.uri+'") '+d.hotspot.join(' ')+',not-allowed');}
function change(n){v=keys[(keys.indexOf(v)+n+keys.length)%keys.length];const u=new URL(location);u.searchParams.set('variant',v);history.replaceState(null,'',u);show();}document.querySelector('#prev').onclick=()=>change(-1);document.querySelector('#next').onclick=()=>change(1);onkeydown=e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();change(e.key==='ArrowLeft'?-1:1);}};show();</script></html>'''
(OUT / 'prototype.html').write_text(html.replace('__DATA__', json.dumps(data, ensure_ascii=False)))
print(OUT / 'presentation.png')
