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

sources={'before':OUT.parent/'text-t1-refined/t1-refined.svg','t1-smooth':OUT/'t1-smooth.svg','default':OUT.parent/'forged-head-vector/forged-head.svg','interactive':OUT.parent/'interactive-h2-warm/w2-amber-bronze.svg'}
for key,src in sources.items():
    if key!='t1-smooth':(OUT/f'{key}.svg').write_text(src.read_text())
    for n in (32,40,48,240):render(OUT/f'{key}.svg',n)
def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="990" height="805"><rect width="990" height="805" fill="#0b130e"/>']
def text(x,y,s,n=14,col='#dedfcf'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{col}">{s}</text>')
def rect(x,y,w,h,fill):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" stroke="#3e4c36"/>')
def img(key,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{key}-{n}.png")}"/>')
text(24,38,'TomeNET SV / плавные переходы T1',27)
text(24,65,'Плавные плечи вместо треугольных граней · центральный hotspot',14,'#cfb66a')
for i,(key,label,note) in enumerate([('before','T1 · предыдущая версия','Угловатые грани у стержня'),('t1-smooth','T1 · плавный переход','Цельная сталь, кривые сопряжения'),('default','Утверждённый default','Ориентир материала, не text state')]):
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
