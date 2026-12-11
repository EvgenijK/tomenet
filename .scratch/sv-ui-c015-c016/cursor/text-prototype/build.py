#!/usr/bin/env python3
"""Throwaway text-cursor design: three shapes, ?variant=T1/T2/T3 switcher.

Build: python3 <this file>. Build and view: python3 <this file> --serve.
Uses local librsvg only; does not modify the client.
"""
from pathlib import Path
from base64 import b64encode
from html import escape
import subprocess
import sys

OUT = Path(__file__).resolve().parent
VARIANTS = [
    ('T1', 'Кованая скоба', 'Знакомая I-форма, широкие скошенные торцы.',
     'M13 6 L27 6 L27 9 L23 10 L22 11 L22 29 L23 30 L27 31 L27 34 L13 34 L13 31 L17 30 L18 29 L18 11 L17 10 L13 9 Z',
     'M14 7 L26 7 L26 8 L22 9 L21 11 L21 29 L22 31 L26 32 L26 33 L14 33 L14 32 L18 31 L19 29 L19 11 L18 9 L14 8 Z'),
    ('T2', 'Расщеплённые торцы', 'Узкий стержень, открытые угловые плечи.',
     'M12 5 L16 5 L20 9 L24 5 L28 5 L28 9 L25 9 L22 12 L22 28 L25 31 L28 31 L28 35 L24 35 L20 31 L16 35 L12 35 L12 31 L15 31 L18 28 L18 12 L15 9 L12 9 Z',
     'M13 6 L15.6 6 L20 10.5 L24.4 6 L27 6 L27 8 L24.5 8 L21 11.5 L21 28.5 L24.5 32 L27 32 L27 34 L24.4 34 L20 29.5 L15.6 34 L13 34 L13 32 L15.5 32 L19 28.5 L19 11.5 L15.5 8 L13 8 Z'),
    ('T3', 'Кованое веретено', 'Ромбовидные торцы, тонкий центр.',
     'M20 4 L28 9 L22 13 L22 27 L28 31 L20 36 L12 31 L18 27 L18 13 L12 9 Z',
     'M20 5.3 L26.1 9 L21 12.4 L21 27.6 L26.1 31 L20 34.7 L13.9 31 L19 27.6 L19 12.4 L13.9 9 Z'),
]

DEFS = '''<defs>
<linearGradient id="metal" x1="0" y1="0" x2="1" y2=".2">
<stop stop-color="#f4f2e6"/><stop offset=".25" stop-color="#b7bbb0"/>
<stop offset=".48" stop-color="#e2e2d7"/><stop offset=".68" stop-color="#747f75"/>
<stop offset="1" stop-color="#aeb9aa"/></linearGradient>
<linearGradient id="end" x1="0" y1="0" x2=".3" y2="1">
<stop stop-color="#ebece0"/><stop offset=".48" stop-color="#a8b2a2"/>
<stop offset="1" stop-color="#57695b"/></linearGradient>
</defs>'''


def raster(svg, png, size=None):
    args = ['rsvg-convert', str(svg), '-o', str(png)]
    if size:
        args.extend(['-w', str(size), '-h', str(size)])
    subprocess.run(args, check=True)


for key, title, description, outline, inset in VARIANTS:
    doc = f'''<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40">
<title>TomeNET SV text prototype — {key}: {title}</title>
<desc>Editable vector proposal. Forged steel, hotspot 20,20; not integrated.</desc>
{DEFS}
<path id="outline" d="{outline}" fill="#29372e"/>
<path id="metal-face" d="{inset}" fill="url(#metal)"/>
<path d="M19 13 L20 12 L20 28 L19 27 Z" fill="#edf0df" opacity=".8"/>
<path d="M20.5 13 L21 13 L21 27 L20.5 28 Z" fill="#65765f"/>
</svg>'''
    p = OUT / f'{key.lower()}.svg'
    p.write_text(doc)
    for size in (32, 40, 48, 240):
        raster(p, OUT / f'{key.lower()}-{size}.png', size)


def uri(path):
    return 'data:image/png;base64,' + b64encode(path.read_bytes()).decode()


parts = ['''<svg xmlns="http://www.w3.org/2000/svg" width="1060" height="820">
<rect width="1060" height="820" fill="#0b130e"/>
<style>text{font-family:DejaVu Sans,sans-serif;fill:#dddcca;font-size:14px}.sub{fill:#c5a75d;font-size:12px}.small{fill:#aab6a1;font-size:11px}</style>
<text x="24" y="38" style="font-size:26px">TomeNET SV / текстовый курсор</text>
<text x="24" y="65" class="sub">Три формы кованой стали · hotspot в центре · прототипы для выбора</text>''']
for i, (key, title, description, _, _) in enumerate(VARIANTS):
    x = 16 + i * 348
    parts.extend([
        f'<rect x="{x}" y="86" width="332" height="690" fill="#111b14" stroke="#39452f"/>',
        f'<text x="{x+14}" y="116" style="font-size:19px">{key} · {title}</text>',
        f'<text x="{x+14}" y="140" class="small">{description}</text>',
        f'<image x="{x+46}" y="153" width="240" height="240" href="{uri(OUT / (key.lower()+"-240.png"))}"/>',
        f'<text x="{x+14}" y="400" class="small">Увеличено ×6; ниже — реальные PNG</text>',
    ])
    for row, (bg, stroke, color) in enumerate([
        ('#050b07', '#37452e', '#dddcca'),
        ('#dbddcf', '#87917c', '#26372b'),
    ]):
        y = 418 + row * 97
        parts.append(f'<rect x="{x+14}" y="{y}" width="304" height="80" fill="{bg}" stroke="{stroke}"/>')
        for col, size in enumerate((32, 40, 48)):
            px = x + 40 + col * 94
            parts.append(f'<image x="{px}" y="{y+8}" width="{size}" height="{size}" href="{uri(OUT / (key.lower()+f"-{size}.png"))}"/>')
            parts.append(f'<text x="{px+4}" y="{y+70}" style="fill:{color};font-size:11px">{size} px</text>')
    parts.extend([
        f'<text x="{x+14}" y="638" class="sub">Схема поля, размер курсора 40 px</text>',
        f'<rect x="{x+14}" y="654" width="304" height="48" rx="2" fill="#070f09" stroke="#b18b43"/>',
        f'<text x="{x+28}" y="684" style="font-family:monospace;font-size:19px">FarPal</text>',
        f'<image x="{x+78}" y="658" width="40" height="40" href="{uri(OUT / (key.lower()+"-40.png"))}"/>',
        f'<text x="{x+14}" y="737" class="small">'+('Рекомендую: быстрее узнаётся как ввод.' if key == 'T1' else 'Альтернатива для сравнения формы.')+'</text>',
    ])
parts.append('<text x="24" y="805" class="small">32 / 40 / 48 px при 100% просмотра. Статические наложения; в клиент ещё не встроено.</text></svg>')
sheet = OUT / 'presentation.svg'
sheet.write_text(''.join(parts))
raster(sheet, OUT / 'presentation.png')

buttons = ''.join(f'<button data-variant="{key}">{key}</button>' for key, *_ in VARIANTS)
panels = ''
for key, title, desc, *_ in VARIANTS:
    panels += f'''<section data-key="{key}" hidden><h1>{key} · {title}</h1><p>{desc}</p>
<img class="hero" src="{key.lower()}-240.png" alt="Увеличенный курсор"/>
<div class="examples">{''.join(f'<div class="sample"><img width="{size}" height="{size}" src="{key.lower()}-{size}.png"/><small>{size} px</small></div>' for size in (32,40,48))}</div>
<label>Имя персонажа<input style="cursor:url('{key.lower()}-32.png') 16 16,text" value="FarPal" spellcheck="false"/></label>
<p class="note">Наведи на поле: браузерный PNG-курсор 32 px. Hotspot — центр. Это прототип, не native SDL.</p></section>'''
html = '''<!doctype html><html lang="ru"><meta charset="utf-8"><title>Прототип текстового курсора SV</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#0b130e;color:#dddcca;font:16px system-ui;min-height:100vh;padding:28px 24px 110px}
main{max-width:740px;margin:auto}h1{font-size:28px;font-weight:500}p,small{color:#b6bda7}.hero{display:block;margin:auto;width:240px;height:240px}
.examples{display:flex;gap:40px;margin:24px 0;padding:20px;background:#040a06;border:1px solid #35452d}.sample{width:90px;display:flex;align-items:center;justify-content:space-between}
label{display:block;color:#c5a75d}input{display:block;width:100%;margin:10px 0;padding:15px;background:#070f09;border:1px solid #ae8c48;color:#dddcca;font:20px monospace;outline-offset:3px}
.note{font-size:13px}nav{position:fixed;bottom:22px;left:50%;transform:translateX(-50%);display:flex;align-items:center;gap:8px;white-space:nowrap;padding:10px;background:#d7dacb;color:#16231a;border-radius:12px}
button{padding:9px 14px;border:1px solid #6b795d;background:transparent;color:inherit;cursor:pointer}button[aria-pressed=true]{background:#624b23;color:#f6e5bd}#state{padding:0 8px;font-size:13px}
</style><main><p>ПРОТОТИП · Только выбор формы · Сталь как у утверждённой стрелки</p>''' + panels + '''</main><nav><button id="prev">←</button>''' + buttons + '''<button id="next">→</button><span id="state"></span></nav>
<script>
const keys=['T1','T2','T3'];let current='T1';
function show(key){current=keys.includes(key)?key:'T1';document.querySelectorAll('[data-key]').forEach(p=>p.hidden=p.dataset.key!==current);document.querySelectorAll('[data-variant]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.variant===current));const url=new URL(location.href);url.searchParams.set('variant',current);history.replaceState(null,'',url);document.querySelector('#state').textContent=current+' · PNG 32 px · hotspot 16,16';}
function step(n){show(keys[(keys.indexOf(current)+n+keys.length)%keys.length])}
document.querySelectorAll('[data-variant]').forEach(b=>b.onclick=()=>show(b.dataset.variant));document.querySelector('#prev').onclick=()=>step(-1);document.querySelector('#next').onclick=()=>step(1);
document.addEventListener('keydown',e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();step(e.key==='ArrowLeft'?-1:1)}});show(new URLSearchParams(location.search).get('variant'));
</script></html>'''
(OUT / 'prototype.html').write_text(html)
print('Rendered T1/T2/T3 SVG, PNG and comparison. Prototype: '+str(OUT / 'prototype.html'))
if '--serve' in sys.argv:
    import http.server
    from functools import partial
    print('Open http://localhost:8767/prototype.html?variant=T1')
    http.server.ThreadingHTTPServer(('127.0.0.1', 8767), partial(http.server.SimpleHTTPRequestHandler, directory=str(OUT))).serve_forever()
