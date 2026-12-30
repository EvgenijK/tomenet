#!/usr/bin/env python3
"""Technical ImageMagick resize and editable SVG presentation layout."""
from pathlib import Path
from base64 import b64encode
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
source=OUT/'forged-head-source.png'
for size in (32,40,48):
    subprocess.run(['magick',str(source),'-filter','Lanczos','-resize',f'{size}x{size}',str(OUT/f'forged-head-{size}.png')],check=True)
def image(x,y,w,h,p):
    return f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="data:image/png;base64,{b64encode(p.read_bytes()).decode()}"/>'
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="820" height="600" viewBox="0 0 820 600">',
       '<rect width="820" height="600" fill="#0b130e"/>',
       '<rect x="22" y="22" width="776" height="556" fill="#101a13" stroke="#4b4b31"/>']
def txt(x,y,s,size=14,c='#c3ccbd'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{c}">{s}</text>')
txt(45,65,'TomeNET SV',18,'#d6bc7a')
txt(43,105,'Кованая стрелка — только сталь',29,'#f0ebd7')
txt(45,135,'Хвост, бронзовое крепление и заклёпка удалены',14)
parts.append(image(47,160,420,420,source))
txt(492,203,'Реальные PNG / 1:1',15,'#ece6d0')
for row,size in enumerate((32,40,48)):
    y=228+row*90
    for bx,col in ((486,'#040b06'),(628,'#e1e0d3')):
        parts.append(f'<rect x="{bx}" y="{y}" width="128" height="72" fill="{col}" stroke="#46563d"/>')
        parts.append(image(bx+64-size/2,y+36-size/2,size,size,OUT/f'forged-head-{size}.png'))
    txt(766,y+42,str(size),12,'#d6bc7a')
txt(492,534,'Смотреть при100% масштабе.',12)
txt(492,556,'Native cursor не проверен.',12,'#9fb19a')
parts.append('</svg>')
(OUT/'presentation.svg').write_text(''.join(parts))
ET.parse(OUT/'presentation.svg')
subprocess.run(['rsvg-convert',str(OUT/'presentation.svg'),'-o',str(OUT/'presentation.png')],check=True)
print('Rendered transparent32/40/48 and presentation.')
