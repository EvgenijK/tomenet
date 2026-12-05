#!/usr/bin/env python3
"""Derive hover-only vector concepts without modifying the selected default."""
from pathlib import Path
from base64 import b64encode
from copy import deepcopy
from html import escape
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
SOURCE=OUT.parent/'forged-head-vector/forged-head.svg'
NS='{http://www.w3.org/2000/svg}'
ET.register_namespace('',NS[1:-1])
base=ET.parse(SOURCE).getroot()
accent_defs='''<defs xmlns="http://www.w3.org/2000/svg">
<linearGradient id="active-gold" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#fff1b1"/><stop offset=".4" stop-color="#e2bd45"/><stop offset=".65" stop-color="#c29b39"/><stop offset="1" stop-color="#f8df89"/></linearGradient>
<linearGradient id="active-ivory" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#fffced"/><stop offset=".6" stop-color="#edf0d9"/><stop offset="1" stop-color="#bac7ad"/></linearGradient>
</defs>'''
additions={
 'i1-gold-groove':'''<g xmlns="http://www.w3.org/2000/svg" id="interactive-accent" clip-path="url(#steel-clip)">
<path d="M8.2 9.6 L15.2 17.2 L10.6 24.1 L11.4 17.8Z" fill="#253c2b"/>
<path d="M9.4 11.9 L14.5 17.2 L11.5 22.6 L12.2 17.5Z" fill="url(#active-gold)"/>
<path d="M9.4 11.9 L14.5 17.2 L11.5 22.6" fill="none" stroke="#fff4c9" stroke-width=".45"/>
</g>''',
 'i2-ivory-brace':'''<g xmlns="http://www.w3.org/2000/svg" id="interactive-accent" clip-path="url(#steel-clip)">
<path d="M11.1 25 L16.8 17.9 L23.4 18.25 L16.3 20Z" fill="#253a2b"/>
<path d="M12.1 23.4 L17 18.7 L21.9 18.6 L16.5 19.5Z" fill="url(#active-ivory)"/>
</g>''',
 'i3-gold-inlay':'''<g xmlns="http://www.w3.org/2000/svg" id="interactive-accent" clip-path="url(#steel-clip)">
<path d="M13.2 10.5 L24.4 16.45 L17.2 16.25Z" fill="#263b2d"/>
<path d="M15.15 12.1 L22.4 15.85 L17.6 15.65Z" fill="url(#active-gold)"/>
<path d="M15.15 12.1 L18.3 14.7 L22.4 15.85 L17.6 15.65Z" fill="#f9e4a1"/>
<path d="M15.15 12.1 L22.4 15.85" fill="none" stroke="#fff5d2" stroke-width=".45"/>
</g>'''
}
names=['DEFAULT','I1 · Золотой паз','I2 · Светлая скоба','I3 · Золотая вставка']
subs=['Выбранная основа','Расширенный контрастный паз','Светлотный акцент нижней грани','Гранёная деталь верхней плоскости']
keys=['default']+list(additions)
for key in keys:
    root=deepcopy(base)
    if key!='default':
        root.append(ET.fromstring(accent_defs))
        if key=='i1-gold-groove':
            for parent in root.iter():
                for child in list(parent):
                    if child.get('id') in ('forged-groove','groove-edge'):parent.remove(child)
        root.append(ET.fromstring(additions[key]))
    for e in root.iter(NS+'title'):e.text=f'TomeNET SV cursor — {key}'
    for e in root.iter(NS+'desc'):e.text='Hover design concept. Fixed selected silhouette and NW tip. Paths and gradients only; native untested.'
    ET.ElementTree(root).write(OUT/f'{key}.svg',encoding='unicode')
    for size in (32,40,48):
        subprocess.run(['rsvg-convert',str(OUT/f'{key}.svg'),'-w',str(size),'-h',str(size),'-o',str(OUT/f'{key}-{size}.png')],check=True)

def uri(p):
    return f'data:image/{"jpeg" if p.suffix==".jpg" else "png"};base64,{b64encode(p.read_bytes()).decode()}'
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1440" height="1140" viewBox="0 0 1440 1140"><rect width="1440" height="1140" fill="#0b130e"/>']
def txt(x,y,s,size=13,color='#c2cbbd'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{color}">{escape(s)}</text>')
def rect(x,y,w,h,c,stroke='#43503b'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def png(key,size,x,y):
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="{uri(OUT/f"{key}-{size}.png")}"/>')
def hero(key,x,y):
    root=ET.parse(OUT/f'{key}.svg').getroot()
    art=''.join(ET.tostring(e,encoding='unicode') for e in root if e.tag not in (NS+'title',NS+'desc'))
    # Isolate definition IDs, including every url() link, per concept.
    ids=[e.get('id') for e in root.iter() if e.get('id')]
    for ident in sorted(ids,key=len,reverse=True):
        art=art.replace(f'id="{ident}"',f'id="{key}-{ident}"').replace(f'url(#{ident})',f'url(#{key}-{ident})')
    parts.append(f'<svg x="{x}" y="{y}" width="240" height="240" viewBox="0 0 40 40">{art}</svg>')
txt(24,40,'TomeNET SV / Interactive',29,'#f0ead6')
txt(24,69,'Только доступные кнопки, вкладки, ссылки и действия · неизменные силуэт, размер и NW-остриё',14,'#d4b86a')
txt(24,94,'Три варианта для выбора; остальные состояния не разрабатываются. Hover самого control — отдельный вопрос.',12)
for index,key in enumerate(keys):
    x=20+index*355
    rect(x,115,335,940,'#111b14')
    txt(x+16,148,names[index],20,'#f0ead6')
    txt(x+16,174,subs[index],11,'#d4b86a')
    rect(x+15,191,305,229,'#060d08','#2e412f')
    hero(key,x+47,191)
    txt(x+16,446,'32 / 40 / 48 px · PNG1:1',14,'#e5ddc5')
    for row,size in enumerate((32,40,48)):
        y=466+row*83
        for j,c in enumerate(('#040b06','#dfdfd0')):
            bx=x+16+j*148
            rect(bx,y,140,64,c)
            png(key,size,bx+70-size/2,y+32-size/2)
        txt(x+307,y+37,str(size),10,'#d4b86a')
    # Existing historical HTML crops, unmodified and displayed 1:1.
    for row,(name,file,cx,cy) in enumerate([
        ('Character · HTML capture','html-character-final.jpg',510,212),
        ('Bree tiles · HTML capture','html-wide-final.jpg',810,610)
    ]):
        y=754+row*155
        txt(x+16,y-12,name,12,'#d4b86a')
        p=ROOT/'.scratch/sv-c012/browser-visual'/file
        parts.append(f'<svg x="{x+61}" y="{y}" width="210" height="112" viewBox="{cx} {cy} 210 112"><image width="1932" height="1208" href="{uri(p)}"/></svg>')
        png(key,32,x+61+98-3,y+49-2)
    txt(x+16,1041,'32px · одинаковая точка острия',11)
rect(20,1074,1400,47,'#101a13')
txt(34,1093,'Capture исторические; cursor наложен для сравнения. Фон не доказывает, что конкретная точка кликабельна.',12)
txt(34,1112,'Карта не становится interactive целиком: состояние только для реально доступного действия. Native/DPI не проверены.',12,'#d4b86a')
parts.append('</svg>')
(OUT/'comparison.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'):ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'comparison.svg'),'-o',str(OUT/'comparison.png')],check=True)
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="565" viewBox="0 0 1000 565"><rect width="1000" height="565" fill="#0b130e"/>']
txt(24,40,'TomeNET SV / Interactive',28,'#f0ead6')
txt(24,68,'Default и три варианта наведения · та же стальная головка и точка выбора',13,'#d4b86a')
for index,key in enumerate(keys):
    x=18+index*248
    rect(x,88,232,441,'#111b14')
    txt(x+12,119,names[index],17,'#f0ead6')
    hero(key,x-2,130)
    for j,c in enumerate(('#040b06','#dfdfd0')):
        by=355+j*79
        rect(x+12,by,208,66,c)
        png(key,32,x+42,by+18)
        png(key,40,x+139,by+14)
        txt(x+78,by+37,'32',10,'#9aa48d' if j==0 else '#59654f')
        txt(x+183,by+37,'40',10,'#9aa48d' if j==0 else '#59654f')
txt(24,551,'PNG показаны1:1 при100% просмотра. Только варианты для выбора; native cursor ещё не проверен.',12)
parts.append('</svg>')
(OUT/'presentation.svg').write_text(''.join(parts))
ET.parse(OUT/'presentation.svg')
subprocess.run(['rsvg-convert',str(OUT/'presentation.svg'),'-o',str(OUT/'presentation.png')],check=True)
print('Rendered default and3 interactive SVGs, PNG32/40/48 and comparison.')
