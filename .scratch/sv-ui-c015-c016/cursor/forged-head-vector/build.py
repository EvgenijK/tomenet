"""Render the editable, bitmap-free cursor and its review sheet with librsvg."""
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent
DEFS = '''
<linearGradient id="face" x1="0" y1="0" x2="1" y2=".55">
 <stop stop-color="#f4f2e6"/><stop offset=".24" stop-color="#b7bbb0"/>
 <stop offset=".48" stop-color="#e2e2d7"/><stop offset=".72" stop-color="#91998e"/>
 <stop offset="1" stop-color="#e8e9df"/>
</linearGradient>
<linearGradient id="upper" x1=".25" y1="1" x2=".75" y2="0">
 <stop stop-color="#dfe1d6"/><stop offset=".18" stop-color="#b6bdb2"/>
 <stop offset=".48" stop-color="#747f75"/><stop offset=".76" stop-color="#b3bab0"/>
 <stop offset="1" stop-color="#f3f1e5"/>
</linearGradient>
<linearGradient id="lower" x1=".3" y1="0" x2=".7" y2="1">
 <stop stop-color="#384a40"/><stop offset=".47" stop-color="#647369"/>
 <stop offset=".82" stop-color="#8e998c"/><stop offset="1" stop-color="#b8c0b0"/>
</linearGradient>
<linearGradient id="bevel" x1="0" y1="0" x2="1" y2="0">
 <stop stop-color="#5d6b5e"/><stop offset=".45" stop-color="#9ba594"/>
 <stop offset=".82" stop-color="#e8e9d9"/><stop offset="1" stop-color="#fbf8e9"/>
</linearGradient>
<linearGradient id="groove" x1="0" y1="0" x2="1" y2="0">
 <stop stop-color="#d4d9c9"/><stop offset=".45" stop-color="#687867"/>
 <stop offset=".76" stop-color="#7a8977"/><stop offset="1" stop-color="#c0c8b7"/>
</linearGradient>
<clipPath id="steel-clip"><path d="M4 3 L29.95 18 L16.55 21.45 L8.15 29.9 Z"/></clipPath>
'''
BODY = '''
<g id="steel-head">
 <path id="silhouette" d="M4 3 L29.95 18 L16.55 21.45 L8.15 29.9 Z" fill="#35473c"/>
 <path id="left-plane" d="M4.12 3.2 L16.85 17.25 L16.35 21.15 L8.3 29.35 Z" fill="url(#face)"/>
 <path id="upper-plane" d="M4.12 3.2 L29.6 17.95 L16.85 17.25 Z" fill="url(#upper)"/>
 <path id="lower-plane" d="M16.85 17.25 L29.6 17.95 L16.4 21.2 L8.3 29.35 Z" fill="url(#lower)"/>
 <path id="left-bevel" d="M4.12 3.2 L8.3 29.35 L9.12 27.22 L5.18 6.4 Z" fill="url(#bevel)"/>
 <path id="lower-bevel" d="M8.3 29.35 L16.4 21.2 L29.6 17.95 L16.57 21.48 L8.15 29.9 Z" fill="#869382"/>
 <path id="top-bevel" d="M4.12 3.2 L29.6 17.95 L28.65 17.55 L5.13 4.23 Z" fill="#e9e9dc"/>
 <path id="ridge" d="M4.12 3.2 L16.85 17.25 L29.6 17.95 L16.7 17.49 L5.31 4.88 Z" fill="#f3f2e5"/>
 <path id="forged-groove" d="M8.4 9.45 C10.05 11.72 12.15 14.47 13.75 17.3 C13.96 17.95 12.69 19.8 11.58 21.28 C12.3 19.33 12.79 17.95 12.45 17.1 C11.51 14.61 9.88 11.59 8.4 9.45 Z" fill="url(#groove)"/>
 <path id="groove-edge" d="M8.4 9.45 C10.05 11.72 12.15 14.47 13.75 17.3 C13.96 17.95 12.69 19.8 11.58 21.28" fill="none" stroke="#e4e6d8" stroke-width=".09" opacity=".7"/>
</g>
'''
# Subtle, editable vector strokes; no raster texture, filters or linked assets.
TEXTURE = '<g id="steel-grain" clip-path="url(#steel-clip)" fill="none" stroke-linecap="round">'
for i in range(46):
    x = 5.4 + (i * 2.37) % 22
    y = 5.1 + (i * 3.13) % 24
    length = .35 + (i % 4) * .14
    TEXTURE += f'<path d="M{x:.3f} {y:.3f} l{length:.3f} {length*.66:.3f}" stroke="{["#f4f3e5", "#405245"][i%2]}" stroke-width=".045" opacity=".16"/>'
TEXTURE += '</g>'

def svg(width, height, body, viewbox='0 0 40 40'):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="{viewbox}"><title>TomeNET SV — forged steel arrow, head only</title><desc>Editable vector: paths and gradients only. No tail, bronze, embedded images or external resources. Native cursor not integrated.</desc><defs>{DEFS}</defs>{body}</svg>'

def save_render(name, content):
    path = ROOT / (name + '.svg')
    path.write_text(content)
    ET.parse(path)
    subprocess.run(['rsvg-convert', str(path), '-o', str(ROOT / (name + '.png'))], check=True)

ART = BODY + TEXTURE
save_render('forged-head', svg(40, 40, ART))
for size in (32, 40, 48):
    save_render(f'forged-head-{size}', svg(size, size, ART))
save_render('forged-head-large', svg(800, 800, ART))

def label(x, y, text, size=16, color='#dddccc'):
    return f'<text x="{x}" y="{y}" fill="{color}" font-family="DejaVu Sans, sans-serif" font-size="{size}">{text}</text>'

sheet = '<rect width="820" height="580" fill="#0a120d"/><rect x="22" y="22" width="776" height="536" fill="#101b13" stroke="#424832"/>'
sheet += label(45, 65, 'TomeNET SV', 18, '#d5b861')
sheet += label(45, 106, 'Кованая стрелка · вектор', 30)
sheet += label(45, 135, 'Стальные грани, выемка и паз · без хвоста', 14, '#b8c2b5')
sheet += f'<g transform="translate(43 157) scale(10)">{ART}</g>'
sheet += label(490, 199, 'Реальный размер / 100%', 16)
for index, size in enumerate((32, 40, 48)):
    y = 228 + index * 90
    for x, bg in ((486, '#050d08'), (628, '#dfdfd0')):
        sheet += f'<rect x="{x}" y="{y}" width="128" height="72" fill="{bg}" stroke="#4d5840"/>'
        sheet += f'<g transform="translate({x+48} {y+18}) scale({size/40})">{ART}</g>'
    sheet += label(766, y+42, str(size), 13, '#d5b861')
sheet += label(490, 520, 'SVG: редактируемые контуры и градиенты', 12, '#a5b39f')
save_render('presentation', svg(820, 580, sheet, '0 0 820 580'))
print('Rendered SVG master, 32/40/48 PNG exports, large view and presentation.')
