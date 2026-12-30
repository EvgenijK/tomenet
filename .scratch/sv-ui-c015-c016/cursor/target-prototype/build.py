#!/usr/bin/env python3
"""Throwaway aiming cursor proposals G1/G2/G3. No production writes.

Build: python3 <this file>. View: python3 <this file> --serve.
"""
from pathlib import Path
from base64 import b64encode
from math import sin, cos, radians
from html import escape
import subprocess
import sys

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
DEFS = '''<defs>
<linearGradient id="steel" x1="0" y1="0" x2="1" y2=".35"><stop stop-color="#eff0e1"/><stop offset=".3" stop-color="#c8cfbf"/><stop offset=".55" stop-color="#879681"/><stop offset="1" stop-color="#c4cdba"/></linearGradient>
<linearGradient id="ring" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#e9eddd"/><stop offset=".3" stop-color="#bec9b5"/><stop offset=".62" stop-color="#768a75"/><stop offset="1" stop-color="#d6decc"/></linearGradient>
</defs>'''


def rotations(art):
    return ''.join(f'<g transform="rotate({a} 20 20)">{art}</g>' for a in (0, 90, 180, 270))


g1 = rotations('''<path d="M18.3 5.5 Q20 4.7 21.7 5.5 L21.45 11 Q21.2 13 20 15 Q18.8 13 18.55 11 Z" fill="url(#steel)" stroke="#304537" stroke-width=".65" stroke-linejoin="round"/>
<path d="M18.8 6 Q19.3 5.7 19.65 5.75 L19.7 13.6 Q19.1 12 19 10.7 Z" fill="#eef0df"/>
<path d="M20.35 5.75 Q21.05 5.7 21.2 6 L21 10.7 Q20.9 12 20.3 13.6 Z" fill="#7e917a" opacity=".65"/>''')


def point(radius, angle):
    return (20 + radius*cos(radians(angle)), 20 + radius*sin(radians(angle)))


g2 = ''
for start in (15, 105, 195, 285):
    x, y = point(10.3, start)
    ex, ey = point(10.3, start+60)
    d = f'M{x:.3f} {y:.3f} A10.3 10.3 0 0 1 {ex:.3f} {ey:.3f}'
    g2 += f'<path d="{d}" fill="none" stroke="#304537" stroke-width="4.1" stroke-linecap="butt"/>'
    g2 += f'<path d="{d}" fill="none" stroke="url(#ring)" stroke-width="2.7" stroke-linecap="butt"/>'
g2 += rotations('''<path d="M19.35 4.8 H20.65 V10.7 L20 12.6 L19.35 10.7 Z" fill="#d6dfcc" stroke="#304537" stroke-width=".5"/>''')

g3 = rotations('''<path d="M7 15 V8 Q7 7 8 7 H15 V10 H10 V15 Z" fill="url(#steel)" stroke="#304537" stroke-width=".65" stroke-linejoin="round"/>
<path d="M7.65 14.2 V8.2 Q7.65 7.65 8.2 7.65 H14.2" fill="none" stroke="#f0f1e2" stroke-width=".45"/>
<path d="M10 14.5 V10 H14.5" fill="none" stroke="#72886f" stroke-width=".4"/>''')

VARIANTS = [
    ('G1', 'Открытый прицел', 'Четыре кованых острия; свободный центр.', g1),
    ('G2', 'Разомкнутое кольцо', 'Кольцо и четыре метки направления.', g2),
    ('G3', 'Угловые скобы', 'Крупнее зона обзора, квадратный силуэт.', g3),
]


def render(source, output, size=None):
    args = ['rsvg-convert', str(source), '-o', str(output)]
    if size:
        args += ['-w', str(size), '-h', str(size)]
    subprocess.run(args, check=True)


for key, title, _, art in VARIANTS:
    path = OUT / f'{key.lower()}.svg'
    path.write_text(f'''<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV target prototype — {key}: {title}</title><desc>Forged steel aiming pointer, transparent centre, hotspot 20,20. Not a cell highlight or production asset.</desc>{DEFS}{art}</svg>''')
    for size in (32, 40, 48, 240):
        render(path, OUT / f'{key.lower()}-{size}.png', size)


def uri(path):
    kind = 'jpeg' if path.suffix == '.jpg' else 'png'
    return f'data:image/{kind};base64,'+b64encode(path.read_bytes()).decode()


capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
parts = ['''<svg xmlns="http://www.w3.org/2000/svg" width="1040" height="920"><rect width="1040" height="920" fill="#0b130e"/>
<style>text{font-family:DejaVu Sans,sans-serif;fill:#dedfcf;font-size:13px}.sub{fill:#c9af66;font-size:12px}.small{fill:#aebaa3;font-size:11px}</style>
<text x="24" y="38" style="font-size:27px">TomeNET SV / выбор цели</text>
<text x="24" y="65" class="sub">Кованая сталь · прозрачный центр · hotspot строго в центре</text>''']


def image(key, size, x, y):
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="{uri(OUT / (key.lower()+f"-{size}.png"))}"/>')


for i, (key, title, description, _) in enumerate(VARIANTS):
    x = 16+i*342
    parts.append(f'<rect x="{x}" y="86" width="326" height="775" fill="#111b14" stroke="#3e4b34"/>')
    parts.append(f'<text x="{x+14}" y="118" style="font-size:19px">{key} · {title}</text>')
    parts.append(f'<text x="{x+14}" y="142" class="small">{description}</text>')
    image(key, 240, x+43, 157)
    parts.append(f'<text x="{x+14}" y="408" class="small">Увеличено ×6; ниже — PNG 1:1</text>')
    for row, bg in enumerate(('#040a06', '#e1e2d5')):
        y = 427 + row*89
        parts.append(f'<rect x="{x+14}" y="{y}" width="298" height="77" fill="{bg}" stroke="#3e4b34"/>')
        for j, size in enumerate((32,40,48)):
            px = x+35+j*94
            image(key, size, px, y+5)
            color = '#aebaa3' if row == 0 else '#344731'
            parts.append(f'<text x="{px+5}" y="{y+67}" style="font-size:11px;fill:{color}">{size} px</text>')
    parts.append(f'<text x="{x+14}" y="625" class="sub">Контраст на карте · 32 / 40 / 48 px</text>')
    parts.append(f'<svg x="{x+14}" y="641" width="298" height="130" viewBox="780 594 298 130"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
    for size, hx, hy in ((32,48,48),(40,143,80),(48,247,46)):
        image(key, size, x+14+hx-size/2, 641+hy-size/2)
    note = {'G1':'Рекомендую: меньше закрывает карту.', 'G2':'Более заметная масса, больше перекрытие.', 'G3':'Подчёркивает область; похож на рамку.'}[key]
    parts.append(f'<text x="{x+14}" y="809" class="small">{note}</text>')
    parts.append(f'<text x="{x+14}" y="835" class="small">Центр прозрачен во всех размерах.</text>')
parts.append('''<text x="24" y="890" class="small">Карта — historical HTML capture + наложенные PNG. Это курсор мыши, а не рамка выбранной клетки.</text>
<text x="24" y="911" class="sub">Реальные размеры при масштабе просмотра 100%. В клиент не встроено; состояния доступности цели не показаны.</text></svg>''')
sheet = OUT / 'presentation.svg'
sheet.write_text(''.join(parts))
render(sheet, OUT / 'presentation.png')

panels = ''
for key, title, description, _ in VARIANTS:
    panels += f'''<section data-key="{key}" hidden><h1>{key} · {title}</h1><p>{description}</p><img width="240" height="240" src="{key.lower()}-240.png" alt="Увеличенный прицел"/><div class="map" style="cursor:url('{key.lower()}-32.png') 16 16,crosshair;background-image:url('{uri(capture)}')"></div><p class="note">Над картой — PNG 32 px, hotspot 16,16. Страница не отправляет игровые команды.</p></section>'''
buttons = ''.join(f'<button data-variant="{key}">{key}</button>' for key,*_ in VARIANTS)
html = '''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV — прототип выбора цели</title>
<style>*{box-sizing:border-box}body{background:#0b130e;color:#dedfcf;font:16px system-ui;margin:0;padding:28px 24px 100px}main{max-width:800px;margin:auto}h1{font-size:28px;font-weight:500}p{color:#aebaa3}.note{font-size:13px}.map{width:100%;height:270px;background-position:-660px -510px;background-repeat:no-repeat;border:1px solid #6c754d}nav{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;align-items:center;gap:9px;background:#dbdece;color:#15271c;padding:10px;border-radius:12px;white-space:nowrap}button{border:1px solid #768367;padding:9px 14px;background:transparent;cursor:pointer}button[aria-pressed=true]{background:#5b4725;color:#f2dfad}#state{font-size:13px;padding:0 8px}</style>
<main><p>ПРОТОТИП · Курсор выбора цели · Только сравнение формы</p>''' + panels + '''</main><nav><button id="prev">←</button>''' + buttons + '''<button id="next">→</button><span id="state"></span></nav>
<script>const keys=['G1','G2','G3'];let current='G1';function show(k){current=keys.includes(k)?k:'G1';document.querySelectorAll('[data-key]').forEach(p=>p.hidden=p.dataset.key!==current);document.querySelectorAll('[data-variant]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.variant===current));const u=new URL(location.href);u.searchParams.set('variant',current);history.replaceState(null,'',u);document.querySelector('#state').textContent=current+' · 32 px · центр';}function step(n){show(keys[(keys.indexOf(current)+n+3)%3])}document.querySelectorAll('[data-variant]').forEach(b=>b.onclick=()=>show(b.dataset.variant));document.querySelector('#prev').onclick=()=>step(-1);document.querySelector('#next').onclick=()=>step(1);document.addEventListener('keydown',e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();step(e.key==='ArrowLeft'?-1:1)}});show(new URLSearchParams(location.search).get('variant'));</script></html>'''
(OUT / 'prototype.html').write_text(html)
print(OUT / 'presentation.png')
if '--serve' in sys.argv:
    import http.server
    from functools import partial
    print('Open http://localhost:8768/prototype.html?variant=G1')
    http.server.ThreadingHTTPServer(('127.0.0.1',8768),partial(http.server.SimpleHTTPRequestHandler,directory=str(OUT))).serve_forever()
