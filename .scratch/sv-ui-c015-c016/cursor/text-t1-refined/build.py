#!/usr/bin/env python3
"""Editable T1 refinement, scratch only. Requires rsvg-convert."""
from pathlib import Path
from base64 import b64encode
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
def render(p,n=None):
    target=p.with_suffix('.png') if n is None else p.with_name(f'{p.stem}-{n}.png')
    args=['rsvg-convert',str(p),'-o',str(target)]
    if n: args+=['-w',str(n),'-h',str(n)]
    subprocess.run(args,check=True)

svg='''<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40">
<title>TomeNET SV — T1 refined forged text pointer</title>
<desc>Single I-shaped steel pointer. Canvas40, central hotspot20,20. Prototype, not a text caret or production asset.</desc>
<defs>
 <linearGradient id="shaft" gradientUnits="userSpaceOnUse" x1="18.4" y1="0" x2="21.6" y2="0">
  <stop stop-color="#6b796e"/><stop offset=".19" stop-color="#e9eadd"/><stop offset=".42" stop-color="#f5f3e7"/><stop offset=".58" stop-color="#c2c9ba"/><stop offset=".8" stop-color="#849184"/><stop offset="1" stop-color="#4d6053"/>
 </linearGradient>
 <linearGradient id="cap" gradientUnits="userSpaceOnUse" x1="13" y1="0" x2="27" y2="2">
  <stop stop-color="#bac3b4"/><stop offset=".24" stop-color="#ecebdd"/><stop offset=".52" stop-color="#c3cabe"/><stop offset=".77" stop-color="#919e90"/><stop offset="1" stop-color="#d4d9cb"/>
 </linearGradient>
 <linearGradient id="shoulder" x1="0" y1="0" x2="1" y2=".6">
  <stop stop-color="#e5e8d8"/><stop offset=".45" stop-color="#b8c2b2"/><stop offset="1" stop-color="#637769"/>
 </linearGradient>
 <linearGradient id="edge" x1="0" y1="0" x2="0" y2="1">
  <stop stop-color="#bac3b1"/><stop offset=".4" stop-color="#82917e"/><stop offset="1" stop-color="#4f6355"/>
 </linearGradient>
</defs>
<path id="silhouette" d="M13.6 6 L26.4 6 L27 6.6 L27 8.9 L23.15 9.9 L21.6 11.4 L21.6 28.6 L23.15 30.1 L27 31.1 L27 33.4 L26.4 34 L13.6 34 L13 33.4 L13 31.1 L16.85 30.1 L18.4 28.6 L18.4 11.4 L16.85 9.9 L13 8.9 L13 6.6 Z" fill="#2e4035"/>
<path id="shaft-face" d="M18.8 10.95 L21.2 10.95 L21.2 29.05 L18.8 29.05 Z" fill="url(#shaft)"/>
<path id="shaft-left-bevel" d="M18.75 11.25 L19.15 11.4 L19.15 28.6 L18.75 28.75 Z" fill="#e3e7d7"/>
<path id="shaft-right-bevel" d="M20.85 11.4 L21.25 11.25 L21.25 28.75 L20.85 28.6 Z" fill="#687d6a"/>
<g id="upper-terminal">
 <path id="top-front" d="M13.7 6.5 L26.3 6.5 L26.5 6.75 L26.5 8.3 L22.65 9.35 L20 9.95 L17.35 9.35 L13.5 8.3 L13.5 6.75 Z" fill="url(#cap)"/>
 <path id="top-lip" d="M13.7 6.5 L26.3 6.5 L26.5 6.75 L13.5 6.75 Z" fill="#f4f2e4"/>
 <path id="top-left-shoulder" d="M13.5 8.3 L17.35 9.35 L20 9.95 L19.15 11.6 L18.75 11.25 L17.05 9.55 L13.5 8.6 Z" fill="url(#shoulder)"/>
 <path id="top-right-shoulder" d="M20 9.95 L22.65 9.35 L26.5 8.3 L26.5 8.6 L22.95 9.55 L21.25 11.25 L20.85 11.6 Z" fill="#62786a"/>
 <path id="top-left-ridge" d="M13.5 8.3 L17.35 9.35 L20 9.95 L19.85 10.18 L17.2 9.56 L13.5 8.56 Z" fill="#e5e7d9"/>
 <path id="top-right-end" d="M26.3 6.5 L26.5 6.75 L26.5 8.6 L26.12 8.36 Z" fill="#839380"/>
</g>
<g id="lower-terminal">
 <path id="bottom-left-shoulder" d="M18.75 28.75 L19.15 28.4 L20 30.05 L17.35 30.65 L13.5 31.7 L13.5 31.4 L17.05 30.45 Z" fill="url(#shoulder)"/>
 <path id="bottom-right-shoulder" d="M20.85 28.4 L21.25 28.75 L22.95 30.45 L26.5 31.4 L26.5 31.7 L22.65 30.65 L20 30.05 Z" fill="#81927e"/>
 <path id="bottom-front" d="M13.5 31.7 L17.35 30.65 L20 30.05 L22.65 30.65 L26.5 31.7 L26.5 33.25 L26.3 33.5 L13.7 33.5 L13.5 33.25 Z" fill="url(#cap)"/>
 <path id="bottom-ridge" d="M13.5 31.7 L17.35 30.65 L20 30.05 L22.65 30.65 L26.5 31.7 L26.5 31.94 L22.55 30.89 L20 30.32 L17.45 30.89 L13.5 31.94 Z" fill="#f1f0e2"/>
 <path id="bottom-bevel" d="M13.5 32.95 L26.5 32.95 L26.5 33.25 L26.3 33.5 L13.7 33.5 L13.5 33.25 Z" fill="url(#edge)"/>
 <path id="bottom-left-end" d="M13.5 31.7 L13.83 31.62 L13.83 32.95 L13.5 33.25 Z" fill="#e4e7d6"/>
</g>
</svg>'''
(OUT/'t1-refined.svg').write_text(svg)
sources={'before':OUT.parent/'text-prototype/t1.svg','t1-refined':OUT/'t1-refined.svg','default':OUT.parent/'forged-head-vector/forged-head.svg','interactive':OUT.parent/'interactive-h2-warm/w2-amber-bronze.svg'}
for key,src in sources.items():
    if key!='t1-refined':(OUT/f'{key}.svg').write_text(src.read_text())
    for n in (32,40,48,240):render(OUT/f'{key}.svg',n)
def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="990" height="805"><rect width="990" height="805" fill="#0b130e"/>']
def text(x,y,s,n=14,col='#dedfcf'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{col}">{s}</text>')
def rect(x,y,w,h,fill):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" stroke="#3e4c36"/>')
def img(key,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{key}-{n}.png")}"/>')
text(24,38,'TomeNET SV / доводка текстового T1',27)
text(24,65,'Кованая сталь · центральный hotspot · одна выбранная I-форма',14,'#cfb66a')
for i,(key,label,note) in enumerate([('before','T1 · исходный черновик','Широкая рамка, плоские торцы'),('t1-refined','T1 · доведённый прототип','Тонкий край, скосы, светлая грань'),('default','Утверждённый default','Ориентир материала, не text state')]):
 x=16+i*326;rect(x,89,310,654,'#121c15');text(x+14,120,label,17);text(x+14,144,note,11,'#afbea7');img(key,240,x+35,150)
 text(x+14,391,'Увеличение ×6 · canvas 40 → 240',11,'#cfb66a')
 for row,bg in enumerate(('#040a06','#e2e2d6')):
  y=410+row*83;rect(x+14,y,282,74,bg)
  for j,n in enumerate((32,40,48)):
   px=x+30+j*88;img(key,n,px,y+5);text(px+7,y+64,str(n)+' px',10,'#a5b29a' if row==0 else '#344633')
 if key!='default':
  text(x+14,595,'Поверх текста · 32 / 40 / 48 px',11,'#cfb66a')
  for row,bg in enumerate(('#061009','#e2e2d6')):
   y=608+row*54;rect(x+14,y,282,48,bg)
   for j,n in enumerate((32,40,48)):
    px=x+24+j*91
    text(px,y+29,'FarPal',14,'#dfe5d6' if row==0 else '#263b2b')
    img(key,n,px+29-n/2,y+24-n/2)
 else:
  text(x+14,595,'Утверждённый interactive · W2',11,'#cfb66a')
  for j,n in enumerate((32,40,48)):img('interactive',n,x+30+j*88,617)
  text(x+14,693,'Text остаётся сталью;',12);text(x+14,715,'бронза обозначает interactive.',12)
text(24,770,'Малые PNG — 1:1 при100% просмотра. Поля — схема; это mouse pointer, не текстовая каретка.',12,'#afbea7')
text(24,792,'Новый T1 пока не встроен в клиент. Hotspot32/40/48: (16,16) / (20,20) / (24,24).',12,'#cfb66a')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
for p in OUT.glob('*.svg'):ET.parse(p)
print(OUT/'presentation.png')
