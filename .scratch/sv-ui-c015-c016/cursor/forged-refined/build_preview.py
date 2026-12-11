#!/usr/bin/env python3
"""Render editable arrow master, pixel-aligned sizes and a review sheet."""
from pathlib import Path
from base64 import b64encode
from html import escape
import json
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
NS='{http://www.w3.org/2000/svg}'
master=ET.parse(OUT/'forged-arrow.svg').getroot()
body=''.join(ET.tostring(e,encoding='unicode') for e in master if e.tag not in (NS+'title',NS+'desc'))
hotspots={32:(3,2),40:(4,3),48:(5,4)}
meta={}
for size,(hx,hy) in hotspots.items():
    scale=size/40
    dx,dy=hx-4*scale,hy-3*scale
    svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 {size} {size}"><g transform="translate({dx} {dy}) scale({scale})">{body}</g></svg>'
    dest=OUT/f'forged-arrow-{size}'
    dest.with_suffix('.svg').write_text(svg)
    subprocess.run(['rsvg-convert',str(dest.with_suffix('.svg')),'-o',str(dest.with_suffix('.png'))],check=True)
    meta[str(size)]={'canvas_px':[size,size],'proposed_hotspot_px':[hx,hy],'master_scale':scale,'optical_translation_px':[round(dx,3),round(dy,3)]}
(OUT/'sizes.json').write_text(json.dumps({'status':'design prototype; native cursor untested','sizes':meta},indent=2)+'\n')
subprocess.run(['rsvg-convert',str(OUT/'forged-arrow.svg'),'-w','640','-h','640','-o',str(OUT/'forged-arrow-hero.png')],check=True)

def data(p):
    mime='image/jpeg' if p.suffix=='.jpg' else 'image/png'
    return f'data:{mime};base64,{b64encode(p.read_bytes()).decode()}'
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="1460" viewBox="0 0 1200 1460">',
       '<rect width="1200" height="1460" fill="#0a100c"/>']
def rect(x,y,w,h,c,stroke='none'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def txt(x,y,s,size=13,c='#bfc9bb'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{c}">{escape(s)}</text>')
def img(x,y,w,h,p):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="{data(p)}"/>')
def pointer(size,x,y):img(x,y,size,size,OUT/f'forged-arrow-{size}.png')
txt(28,43,'TomeNET SV / Кованая стрелка',31,'#f1edda')
txt(29,74,'S1 · доведённая концепция · светлая сталь / бронзовое крепление',16,'#d5b76e')
txt(29,101,'Редактируемый вектор. Без blur, свечения и текстурного шума. Увеличение объясняет форму; ниже — реальные PNG.',12)
rect(28,126,1144,366,'#101a13','#4b4b31')
rect(46,144,344,330,'#060d09','#283c2b')
parts.append(f'<svg x="58" y="148" width="320" height="320" viewBox="0 0 40 40">{body}</svg>')
txt(421,168,'Сталь читается цельным объёмом',23,'#f1ead3')
for n,line in enumerate([
    'Одна светлая головка вместо вложенного тёмного треугольника.',
    'Чёткие плоскости, непрерывная кромка и неглубокий кованый паз.',
    'Бронза — одно крепление; хвост очищен от мелкой штриховки.',
    'NW-вершина построена заливкой: stroke не выступает перед hotspot.'
]):txt(422,204+n*29,line,13)
txt(422,344,'Исходный S1',12,'#d5b76e');txt(650,344,'Доведённый S1',12,'#d5b76e')
old=(OUT.parent/'stylized-arrows/s1-forged-arrow.svg').read_text()
oldroot=ET.fromstring(old)
# Isolate old gradient names to avoid any definition collisions with new master.
oldbody=''.join(ET.tostring(e,encoding='unicode') for e in oldroot)
for key in ['steel','gold','ivory','recess','silver','jade']:
    oldbody=oldbody.replace(f'id="{key}"',f'id="old-{key}"').replace(f'url(#{key})',f'url(#old-{key})')
parts.append(f'<svg x="432" y="355" width="80" height="80" viewBox="0 0 40 40">{oldbody}</svg>')
parts.append(f'<svg x="663" y="355" width="80" height="80" viewBox="0 0 40 40">{body}</svg>')
txt(529,404,'→',28,'#d4b56b')
txt(785,380,'Слева: 8×',12);txt(785,406,'Здесь: до / после 2×',12)
txt(422,461,'Единый pointer. Не оружие, не прицел и не текстовая каретка.',13,'#d5b76e')

sources={
 'login':(ROOT/'docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png',(590,355,210,112)),
 'character':(ROOT/'.scratch/sv-c012/browser-visual/html-character-final.jpg',(510,212,210,112)),
 'tiles':(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg',(810,610,210,112))}
for index,size in enumerate([32,40,48]):
    x=28+index*392
    txt(x+12,533,f'{size} × {size} px',24,'#f1ead3')
    txt(x+12,558,['Рекомендуемый обычный размер','Увеличенный размер','Крупный размер / 150% от 32'][index],12,'#d5b76e')
    for j,col in enumerate(['#050b07','#e0dfd1']):
        bx=x+j*184
        rect(bx,577,176,77,col,'#536047')
        pointer(size,bx+86-size/2,588+(48-size)/2)
    txt(x+12,677,f'100% · hotspot {hotspots[size]} · прозрачный PNG',11)
    for row,(ctx,title) in enumerate([
        ('login','Login · historical native capture'),
        ('character','Character · historical HTML capture'),
        ('tiles','Bree tiles · historical HTML capture'),
        ('ascii','ASCII · schematic, cell 12×18')
    ]):
        bx=x+75;by=720+row*154
        txt(x+12,by-13,title,12,'#d5b76e')
        rect(x,by,360,112,'#101a13','#334331')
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

rect(28,1345,1144,92,'#101a13','#4b4b31')
txt(44,1372,'Смотреть PNG-лист при 100%. Размеры 32 / 40 / 48 — canvas; изображения курсора вставлены без масштабирования.',12,'#e8e3cd')
txt(44,1397,'Исторические фрагменты + наложение концепта; это не live SDL capture. Native cursor, DPI и игровые клики не проверены.',12)
txt(44,1420,'Размер следует display scale, не map fit. Состояния text / wait и игровой map selector — отдельные задачи.',12,'#c7ac6a')
parts.append('</svg>')
(OUT/'review.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'):ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'review.svg'),'-o',str(OUT/'review.png')],check=True)
# Compact presentation: large material view plus true-size raster samples.
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="800" height="580" viewBox="0 0 800 580">',
       '<rect width="800" height="580" fill="#0b130e"/>']
rect(22,22,756,536,'#101a13','#4b4b31')
txt(46,67,'TomeNET SV',18,'#d5b76e')
txt(44,106,'Кованая стрелка',32,'#f1edda')
txt(46,135,'Светлая сталь · бронзовое крепление',14)
parts.append(f'<svg x="68" y="166" width="360" height="360" viewBox="0 0 40 40">{body}</svg>')
txt(476,206,'Реальный размер',16,'#e9e2ca')
for j,size in enumerate([32,40,48]):
    y=236+j*87
    rect(466,y,124,68,'#060d08','#334331')
    rect(602,y,124,68,'#e0dfd1','#536047')
    pointer(size,528-size/2,y+34-size/2)
    pointer(size,664-size/2,y+34-size/2)
    txt(737,y+39,str(size),12,'#d5b76e')
txt(476,522,'Концепт S1 · native не проверен',12,'#a5b7a0')
parts.append('</svg>')
(OUT/'presentation.svg').write_text(''.join(parts))
ET.parse(OUT/'presentation.svg')
subprocess.run(['rsvg-convert',str(OUT/'presentation.svg'),'-o',str(OUT/'presentation.png')],check=True)
print('Rendered master hero, 32/40/48 assets, SVG/PNG review; XML parsed.')
