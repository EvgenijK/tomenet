#!/usr/bin/env python3
"""Three busy cursor concepts; SVG frames, PNGs, GIF sheet and local preview.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-prototype/build.py
"""
from base64 import b64encode
from copy import deepcopy
import json
from math import cos, sin, pi
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)
COUNT, MS = 24, 80
NAMES = {'B1': 'Кованые песочные часы', 'B2': 'Кольцо с янтарной меткой', 'B3': 'Стрелка с кольцом ожидания'}
HOTSPOTS = {'B1': (20, 20), 'B2': (20, 20), 'B3': (4, 3)}
SIZES = (32, 40, 48, 64, 160)
BASE = ET.parse(OUT.parent / 'forged-head-vector/forged-head.svg').getroot()
DEFS = '''<defs>
<linearGradient id="steel" x1="0" y1="0" x2=".85" y2="1"><stop stop-color="#f1f0dd"/><stop offset=".3" stop-color="#b8c1b1"/><stop offset=".65" stop-color="#71816f"/><stop offset="1" stop-color="#b2bba5"/></linearGradient>
<linearGradient id="amber" x1="0" y1="0" x2=".75" y2="1"><stop stop-color="#ffe0a2"/><stop offset=".4" stop-color="#e3b565"/><stop offset=".75" stop-color="#bc8038"/><stop offset="1" stop-color="#85562a"/></linearGradient>
<linearGradient id="glass" x1="0" y1="0" x2="1" y2="0"><stop stop-color="#768f78" stop-opacity=".25"/><stop offset=".4" stop-color="#1d3023" stop-opacity=".7"/><stop offset="1" stop-color="#a9b8a1" stop-opacity=".2"/></linearGradient>
</defs>'''

def add(parent, tag, **attrs):
    return ET.SubElement(parent, f'{{{NS}}}{tag}', {k.replace('_', '-'): str(v) for k, v in attrs.items()})

def path(parent, d, **attrs): return add(parent, 'path', d=d, **attrs)

def arc(cx, cy, r, start, span):
    a, b = start*pi/180, (start+span)*pi/180
    return f'M{cx+r*cos(a):.5f} {cy+r*sin(a):.5f} A{r} {r} 0 {int(span>180)} 1 {cx+r*cos(b):.5f} {cy+r*sin(b):.5f}'

def ring(parent, cx, cy, r, width):
    d = f'M{cx-r} {cy} a{r} {r} 0 1 0 {2*r} 0 a{r} {r} 0 1 0 {-2*r} 0'
    path(parent, d, fill='none', stroke='#101b13', stroke_width=width+1.6)
    path(parent, d, fill='none', stroke='url(#steel)', stroke_width=width)

def moving_marker(parent, cx, cy, r, angle, width):
    d = arc(cx, cy, r, angle, 65)
    path(parent, d, fill='none', stroke='#152017', stroke_width=width+1.2, stroke_linecap='round')
    path(parent, d, fill='none', stroke='url(#amber)', stroke_width=width, stroke_linecap='round')
    a = (angle+65)*pi/180
    add(parent, 'circle', cx=f'{cx+r*cos(a):.5f}', cy=f'{cy+r*sin(a):.5f}', r=width*.28, fill='#ffdf9d')

def make_frame(key, index):
    phase = index/COUNT
    svg = ET.Element(f'{{{NS}}}svg', width='40', height='40', viewBox='0 0 40 40')
    add(svg, 'title').text = f'TomeNET SV / busy {key} / frame {index:02d}'
    add(svg, 'desc').text = 'Vector artwork study for blocking wait only; not a progress estimate. Not integrated into native client.'
    svg.append(ET.fromstring(DEFS.replace('<defs>', f'<defs xmlns="{NS}">', 1)))
    group = add(svg, 'g', id='busy-artwork')
    if key == 'B1':
        vessel = 'M12.5 10 C12.5 15.4 18 16.3 18.7 20 C18 23.7 12.5 24.6 12.5 30 H27.5 C27.5 24.6 22 23.7 21.3 20 C22 16.3 27.5 15.4 27.5 10 Z'
        path(group, vessel, fill='url(#glass)', stroke='#101b13', stroke_width='2.7', stroke_linejoin='round')
        # Separate continuous walls leave the neck and flowing sand visible.
        path(group, 'M12.5 10 C12.5 15.4 18 16.3 18.7 20 C18 23.7 12.5 24.6 12.5 30 M27.5 10 C27.5 15.4 22 16.3 21.3 20 C22 23.7 27.5 24.6 27.5 30',
             fill='none', stroke='url(#steel)', stroke_width='1.25', stroke_linecap='round')
        path(group, 'M14.6 13 H25.4 C24.3 15.2 21.2 16.4 20 18.6 C18.8 16.4 15.7 15.2 14.6 13 Z', fill='url(#amber)')
        path(group, 'M14.5 27.9 Q16.7 25.9 20 23.9 Q23.3 25.9 25.5 27.9 Z', fill='url(#amber)')
        # A repeating stream with fixed reservoirs conveys activity, not percentage.
        for offset in (0, .5):
            y = 19.1 + ((phase*3+offset) % 1)*4
            add(group, 'ellipse', cx='20', cy=f'{y:.4f}', rx='.39', ry='.6', fill='#f4cc83')
        for y in (7, 30):
            cap = f'M10.6 {y} H29.4 Q30 {y} 30 {y+.6} V{y+2.8} Q30 {y+3.3} 29.4 {y+3.3} H10.6 Q10 {y+3.3} 10 {y+2.8} V{y+.6} Q10 {y} 10.6 {y} Z'
            path(group, cap, fill='url(#steel)', stroke='#111d14', stroke_width='.9')
            path(group, f'M11 {y+.65} H29', fill='none', stroke='#e6e9d5', stroke_width='.38')
    elif key == 'B2':
        ring(group, 20, 20, 11.8, 2.55)
        # A second shallow inner edge gives the metal thickness, not extra symbols.
        path(group, arc(20, 20, 10.2, 38, 110), fill='none', stroke='#52664f', stroke_width='.65')
        moving_marker(group, 20, 20, 12, -90+phase*360, 3.1)
    else:
        defs = svg.find(f'{{{NS}}}defs')
        for child in BASE.find(f'{{{NS}}}defs'): defs.append(deepcopy(child))
        group.append(deepcopy(BASE.find(f'{{{NS}}}g[@id="steel-head"]')))
        ring(group, 28, 28, 6.55, 2)
        moving_marker(group, 28, 28, 6.55, -90+phase*360, 2.35)
    return svg

frames = {key: {n: [] for n in SIZES} for key in NAMES}
report = {'frames': COUNT, 'frame_ms': MS, 'loop_ms': COUNT*MS, 'native_animation': 'not implemented', 'assets': {}}
for key in NAMES:
    folder = OUT / key.lower(); folder.mkdir(parents=True, exist_ok=True)
    report['assets'][key] = {'hotspot40': HOTSPOTS[key], 'pngs': {}}
    for index in range(COUNT):
        svg = make_frame(key, index)
        ids = [e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
        assert len(ids) == len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
        for e in svg.iter():
            for value in e.attrib.values():
                if value.startswith('url(#'): assert value[5:-1] in ids
        source = folder / f'frame-{index:02d}.svg'
        ET.ElementTree(svg).write(source, encoding='utf-8', xml_declaration=True)
        if index == 0: ET.ElementTree(svg).write(OUT/f'{key.lower()}.svg', encoding='utf-8', xml_declaration=True)
        for n in SIZES:
            target = folder / f'frame-{index:02d}-{n}.png'
            subprocess.run(['rsvg-convert', str(source), '-w', str(n), '-h', str(n), '-o', str(target)], check=True)
            im = Image.open(target).convert('RGBA'); box = im.getchannel('A').getbbox()
            assert box and im.size == (n, n) and 0 < box[0] and 0 < box[1] and box[2] < n and box[3] < n
            frames[key][n].append(im)
            report['assets'][key]['pngs'][n] = {'hotspot': [round(v*n/40) for v in HOTSPOTS[key]], 'all_frames_have_margin': True}
        if key in ('B2', 'B3'):
            assert frames[key][40][-1].getpixel((20, 20) if key=='B2' else (28,28))[3] == 0
(OUT/'validation.json').write_text(json.dumps(report, indent=2)+'\n')

FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def font(n): return ImageFont.truetype(FONT, n)
def label(draw, xy, value, n=14, color='#dce1d4'): draw.text(xy, value, font=font(n), fill=color)

def save_gif(images, destination):
    # One palette from the full cycle keeps moving amber faces from banding
    # against a palette which only saw the initial marker orientation.
    samples=[]
    for im in images:
        sample=im.convert('RGB').copy();sample.thumbnail((320,320),Image.Resampling.NEAREST);samples.append(sample)
    atlas=Image.new('RGB',(max(im.width for im in samples),sum(im.height for im in samples)))
    y=0
    for im in samples: atlas.paste(im,(0,y));y+=im.height
    palette = atlas.quantize(colors=256)
    indexed = [im.convert('RGB').quantize(palette=palette, dither=Image.Dither.NONE) for im in images]
    indexed[0].save(destination, save_all=True, append_images=indexed[1:], duration=MS, loop=0, disposal=2, optimize=False)

capture = Image.open(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg').convert('RGB')
sheets = []
for index in range(COUNT):
    sheet = Image.new('RGB', (1110, 835), '#0c160f'); draw = ImageDraw.Draw(sheet)
    label(draw, (24, 16), 'Курсор ожидания / три варианта', 26)
    label(draw, (24, 54), 'Сталь и янтарь · анимация без оценки процента загрузки', 15, '#c7b174')
    for i, (key, name) in enumerate(NAMES.items()):
        x = 18+i*365
        draw.rectangle((x, 88, x+349, 310), fill='#152019', outline='#384936')
        label(draw, (x+14, 99), key+' / '+name, 16, '#e8c687')
        sheet.paste(frames[key][160][index], (x+95, 135), frames[key][160][index])
        label(draw, (x+14, 329), 'Реальный размер: 32 / 40 / 48 px', 14, '#c7b174')
        for row, color in enumerate(('#07110a', '#e0e3d6', '#698065', None)):
            y = 360+row*91
            if color: draw.rectangle((x, y, x+349, y+78), fill=color, outline='#384936')
            else: sheet.paste(capture.crop((780,594,1130,673)), (x,y))
            for j,n in enumerate((32,40,48)):
                px=x+35+j*108
                sheet.paste(frames[key][n][index], (px,y+4), frames[key][n][index])
                label(draw, (px,y+58), str(n)+' px', 10, '#283d2c' if row==1 else '#dce1d4')
        notes = {'B1': ['Классический символ ожидания.', 'Корпус неподвижен, песок движется.'],
                 'B2': ['Движение заметнее в 32 px.', 'Кольцо неподвижно, метка обходит его.'],
                 'B3': ['Сохраняет привычную стрелку.', 'Маленькую метку легче пропустить.']}[key]
        for j,line in enumerate(notes): label(draw,(x+10,737+j*24),line,13)
    label(draw,(24,803),'Концепты · фон карты исторический · только для блокирующего ожидания · native не подключён',12,'#aebba3')
    sheets.append(sheet)
sheets[0].save(OUT/'presentation.png')
save_gif(sheets, OUT/'presentation.gif')
for key in NAMES:
    for n in (40,160):
        sequence=[]
        for im in frames[key][n]:
            bg=Image.new('RGB',(n,n),'#152019');bg.paste(im,(0,0),im);sequence.append(bg)
        save_gif(sequence,OUT/f'{key.lower()}-{n}.gif')

def uri(p): return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
data = {key: {'name':name, 'hotspot':report['assets'][key]['pngs'][32]['hotspot'],
              'cursor':[uri(OUT/key.lower()/f'frame-{i:02d}-32.png') for i in range(COUNT)],
              'hero':[uri(OUT/key.lower()/f'frame-{i:02d}-160.png') for i in range(COUNT)]} for key,name in NAMES.items()}
html = '''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / busy cursor prototype</title>
<style>*{box-sizing:border-box}body{margin:0;padding:28px 28px 110px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{max-width:960px;line-height:1.5}.note{color:#c7b174}.samples{display:grid;grid-template-columns:repeat(3,1fr);gap:16px}.sample{height:240px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}.hero{display:flex;align-items:center;gap:32px;margin-top:24px}.hero img{width:160px;height:160px}.switch{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;gap:20px;align-items:center;padding:10px 18px;border-radius:30px;background:#d8ddc9;color:#18291c}button{font:inherit;padding:8px 14px}output{min-width:300px;text-align:center}</style>
<h1>Прототип курсора ожидания</h1><p class="note">Три формы одного состояния: блокирующее ожидание. Наведите мышь на фоновые области. Смена PNG через JavaScript — браузерный preview, не реализация native-анимации в игре.</p><div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><div class="hero"><img alt="Текущий вариант крупно"><p class="state"></p></div><div class="switch"><button id="prev">←</button><output></output><button id="next">→</button></div>
<script>const data=__DATA__,keys=Object.keys(data);let v=new URL(location).searchParams.get('variant')||'B1';if(!data[v])v='B1';let frame=0;Object.values(data).forEach(d=>[...d.cursor,...d.hero].forEach(src=>{const im=new Image();im.src=src;}));function show(){const d=data[v];document.querySelector('output').textContent=v+' · '+d.name;document.querySelector('.hero img').src=d.hero[frame];document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+d.cursor[frame]+'") '+d.hotspot.join(' ')+',wait');document.querySelector('.state').textContent=v+' · кадр '+(frame+1)+'/24 · 32 px · hotspot('+d.hotspot.join(',')+') · ожидание без процента';}function change(n){v=keys[(keys.indexOf(v)+n+keys.length)%keys.length];const u=new URL(location);u.searchParams.set('variant',v);history.replaceState(null,'',u);show();}document.querySelector('#prev').onclick=()=>change(-1);document.querySelector('#next').onclick=()=>change(1);onkeydown=e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();change(e.key==='ArrowLeft'?-1:1);}};setInterval(()=>{frame=(frame+1)%24;show();},80);show();</script></html>'''
(OUT/'prototype.html').write_text(html.replace('__DATA__',json.dumps(data,ensure_ascii=False)))
print(OUT/'presentation.gif')
