#!/usr/bin/env python3
"""Technical resize with ImageMagick and SVG layout; no artistic bitmap edits."""
from pathlib import Path
from base64 import b64encode
from html import escape
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
source=OUT/'forged-realistic-source.png'
for size in (32,40,48):
    subprocess.run(['magick',str(source),'-filter','Lanczos','-resize',f'{size}x{size}',str(OUT/f'forged-realistic-{size}.png')],check=True)
def data(p):
    mime='image/jpeg' if p.suffix=='.jpg' else 'image/png'
    return f'data:{mime};base64,{b64encode(p.read_bytes()).decode()}'
parts=[]
def start(w,h):
    parts.clear()
    parts.extend([f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',f'<rect width="{w}" height="{h}" fill="#0a120d"/>'])
def rect(x,y,w,h,c,stroke='none'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def txt(x,y,s,size=13,c='#c1caba'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{c}">{escape(s)}</text>')
def img(x,y,w,h,p):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="{data(p)}"/>')
def pointer(size,x,y):img(x,y,size,size,OUT/f'forged-realistic-{size}.png')
def save(name):
    p=OUT/f'{name}.svg'
    p.write_text(''.join(parts)+'</svg>')
    ET.parse(p)
    subprocess.run(['rsvg-convert',str(p),'-o',str(OUT/f'{name}.png')],check=True)

start(900,700)
txt(30,46,'TomeNET SV / реалистичная кованая стрелка',27,'#f0ebd6')
txt(30,76,'Светлая обработанная сталь · естественные блики · бронза',14,'#d6b56a')
rect(24,99,414,420,'#0e1911','#405035');rect(462,99,414,420,'#0e1911','#405035')
txt(43,130,'Исходная S1 / вектор',16);txt(481,130,'Реалистичный материал / imagegen',16,'#e6cd8f')
img(40,143,380,380,OUT.parent/'forged-refined/forged-arrow-hero.png')
img(478,143,380,380,source)
txt(30,551,'Реальные PNG, 1:1 при100% просмотра',15,'#e8e1c8')
for i,size in enumerate((32,40,48)):
    x=30+i*290
    for j,col in enumerate(('#030905','#e1e0d3')):
        bx=x+j*132
        rect(bx,567,124,78,col,'#45543c')
        pointer(size,bx+62-size/2,606-size/2)
    txt(x+107,665,f'{size} px',13,'#d6b56a')
txt(30,689,'Микрофактура в малом размере становится тоном. Концепт; native cursor пока не проверен.',12)
save('presentation')

start(1200,1100)
txt(28,42,'TomeNET SV / реалистичный S1 — проверка масштаба',26,'#eee9d4')
txt(28,72,'Генерация материала: built-in imagegen. Ниже реальные downsample PNG, а не обещание читаемости по hero.',13,'#d5b76e')
hotspots={32:(3,2),40:(4,3),48:(5,4)}
sources={
 'login':(ROOT/'docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png',(590,355,210,112)),
 'character':(ROOT/'.scratch/sv-c012/browser-visual/html-character-final.jpg',(510,212,210,112)),
 'tiles':(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg',(810,610,210,112))}
for index,size in enumerate((32,40,48)):
    x=28+index*392
    txt(x+12,121,f'{size} × {size} px',25,'#eee9d4')
    txt(x+12,146,['Меньше закрывает карту','Лучше читаются грани','Крупный / 150% от32'][index],12,'#d5b76e')
    for j,col in enumerate(('#030905','#e1e0d3')):
        bx=x+j*184
        rect(bx,165,176,92,col,'#45543c')
        pointer(size,bx+88-size/2,211-size/2)
    txt(x+12,281,f'Proposed hotspot {hotspots[size]} · native не проверен',11)
    for row,(ctx,title) in enumerate((('login','Login · historical native capture'),('character','Character · historical HTML capture'),('tiles','Bree tiles · historical HTML capture'),('ascii','ASCII · schematic, cell12×18'))):
        bx=x+75;by=330+row*158
        txt(x+12,by-13,title,12,'#d5b76e');rect(x,by,360,112,'#101a13','#334331')
        if ctx in sources:
            p,(cx,cy,cw,ch)=sources[ctx]
            parts.append(f'<svg x="{bx}" y="{by}" width="210" height="112" viewBox="{cx} {cy} {cw} {ch}"><image width="1932" height="1208" href="{data(p)}"/></svg>')
        else:
            rect(bx,by,210,112,'#020503')
            rows=['#######...^^^^...','...$....#.......','..D.....#..o....','......@....!....','...+....#.....~~']
            colors={'#':'#c2c5be','D':'#e82d2b','@':'#eeeadd','o':'#4ee655','$':'#c9aa4d','!':'#3fcfd2','~':'#3263ed','^':'#776338','+':'#bd912f','.':'#4c5d42'}
            for ry,r in enumerate(rows):
                for rx,ch in enumerate(r):
                    parts.append(f'<text x="{bx+9+rx*12}" y="{by+18+ry*18}" font-family="DejaVu Sans Mono" font-size="15" fill="{colors[ch]}">{escape(ch)}</text>')
        hx,hy=hotspots[size]
        pointer(size,bx+98-hx,by+49-hy)
rect(28,962,1144,112,'#101a13','#4b4b31')
txt(44,989,'Просмотр при100%. PNG вставлены1:1, crops1:1; курсор наложен в листе, не снят с SDL.',13,'#e8e3cd')
txt(44,1015,'32px: силуэт сохраняется, фактура сжимается в тон;40px лучше показывает грани. На светлой клетке край слабее вектора.',12)
txt(44,1041,'Предлагаемые hotspots сохранены как ориентиры. Точная raster/native привязка, DPI и игровые клики ещё не проверены.',12)
txt(44,1062,'Мышиный pointer отдельный от map target и каретки. Старый SVG и production не менялись.',12,'#c7ac6a')
save('review')
print('ImageMagick resized32/40/48; composed SVG/PNG presentation and review.')
