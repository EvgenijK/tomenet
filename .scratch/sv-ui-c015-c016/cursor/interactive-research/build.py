#!/usr/bin/env python3
"""Original vector explorations after hover research. No production changes."""
from pathlib import Path
from copy import deepcopy
from base64 import b64encode
from html import escape
import subprocess
import xml.etree.ElementTree as ET
OUT=Path(__file__).resolve().parent
NS='{http://www.w3.org/2000/svg}'
ET.register_namespace('',NS[1:-1])
base=ET.parse(OUT.parent/'forged-head-vector/forged-head.svg').getroot()
def locate(root,ident):return next(e for e in root.iter() if e.get('id')==ident)
forms={'default':deepcopy(base),'h1-control-feedback':deepcopy(base),'h2-bright-metal':deepcopy(base),'h3-action-seal':deepcopy(base)}
bright=forms['h2-bright-metal']
palettes={
 'face':['#fffde9','#e8edda','#fffce7','#c8d5bd','#fff9db'],
 'upper':['#eff1d9','#d4ddc6','#a9ba9e','#e4ead2','#fffce7'],
 'lower':['#607e64','#91ab8b','#c2d3b6','#ecf1d7'],
 'bevel':['#b3c3a8','#e4ead1','#fffce4','#fffef0'],
 'groove':['#edf0d8','#8a9f7e','#b1c3a0','#e6eccf']}
for ident,colors in palettes.items():
    for stop,color in zip(locate(bright,ident),colors):stop.set('stop-color',color)
locate(bright,'silhouette').set('fill','#243e2b')
locate(bright,'ridge').set('fill','#fffdeb')
locate(bright,'lower-bevel').set('fill','#e5edcd')
bright.append(ET.fromstring('<g xmlns="http://www.w3.org/2000/svg" clip-path="url(#steel-clip)"><path d="M4 3 L29.95 18 L16.55 21.45 L8.15 29.9 Z" fill="none" stroke="#2b4330" stroke-width="1.15" stroke-linejoin="round"/></g>'))
seal='''<g xmlns="http://www.w3.org/2000/svg" id="action-seal">
<path d="M27 24 L33 24 L36 27 L36 33 L33 36 L27 36 L24 33 L24 27Z" fill="#182a1c"/>
<path d="M27.5 25 L32.5 25 L35 27.5 L35 32.5 L32.5 35 L27.5 35 L25 32.5 L25 27.5Z" fill="#ba9742"/>
<path d="M27.5 25 L32.5 25 L35 27.5 L32.8 28.3 L27.2 28.3 L25 27.5Z" fill="#f1df9d"/>
<path d="M27.4 28.2 L32.6 28.2 L32.6 32.8 L27.4 32.8Z" fill="#344e31"/>
<path d="M28.5 29.2 L31.5 29.2 L31.5 31.7 L28.5 31.7Z" fill="#f6f0cc"/>
</g>'''
forms['h3-action-seal'].append(ET.fromstring(seal))
hand='''<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40">
<title>TomeNET SV — interactive pointing steel gauntlet</title>
<defs><linearGradient id="plate" x1="0" y1="0" x2="1" y2=".7"><stop stop-color="#fcfae8"/><stop offset=".42" stop-color="#c5d0c1"/><stop offset=".58" stop-color="#e9edda"/><stop offset="1" stop-color="#5e7966"/></linearGradient>
<linearGradient id="shade" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#9baa98"/><stop offset="1" stop-color="#344e3c"/></linearGradient></defs>
<path d="M4 3 Q3.2 3.8 4.5 6.5 L11.8 16.8 L12.6 18.5 L10.2 17.5 Q8.3 16.4 7.8 18.6 Q7.4 20 9 22.2 L14.3 28.2 L20.6 32.5 L24 36 L32.5 28.7 L28.1 25.4 L26.5 20.5 Q25.5 18.5 23.7 18.8 Q23.3 16.5 21.4 16.4 L19.6 16.8 Q18.9 14.5 17.2 14.3 L15.6 15.1 L6.2 4.5 Q5 3.4 4 3Z" fill="#14261b"/>
<path d="M4.6 4.5 L6 5.6 L16.1 17.8 L18.8 19.5 L24.7 21.5 L27.1 26.6 L22.1 31.5 L15.1 27 L9.5 21.4 Q8.2 19.4 9 18.4 L10 18.8 L14.2 21.5 L14.9 19 L12.7 15.9Z" fill="url(#plate)"/>
<path d="M4.6 4.5 L12.7 15.9 L14.9 19 L16.1 17.8 L6 5.6Z" fill="url(#plate)"/>
<path d="M5.2 5.7 L13 16.7" stroke="#fffbea" stroke-width=".65"/>
<path d="M8.6 10.4 L10.7 9.8 M11.1 13.8 L13.2 13" stroke="#526d57" stroke-width=".7"/>
<path d="M16.1 16 L17.3 15.4 Q18.4 15.4 18.9 17.5 L20 21 L17.8 22 L15.9 19Z" fill="url(#plate)" stroke="#405c46" stroke-width=".65"/>
<path d="M20 18.1 L21.3 17.6 Q22.4 17.4 23 19.5 L23.5 22.1 L21.3 23 L19.6 21Z" fill="url(#plate)" stroke="#405c46" stroke-width=".65"/>
<path d="M23.7 20.2 Q25 19.5 25.7 21.6 L26.1 23.6 L24 24.5 L22.7 22.4Z" fill="url(#plate)" stroke="#405c46" stroke-width=".65"/>
<path d="M12.3 22.6 L17.3 24.2 L24.4 24.9 L25.2 27.5 L21.8 30 L15.7 26.4Z" fill="url(#shade)"/>
<path d="M12.3 22.6 L15.7 26.4 L21.8 30 L20.3 30.1 L14.9 26.9 L10.9 22.1Z" fill="#e7ecd6"/>
<path d="M21.2 31.1 L27.6 25.6 L31 28.8 L24.1 34.8Z" fill="url(#plate)" stroke="#203d28" stroke-width=".7"/>
<path d="M22.4 31.1 L28.1 26.7 M24.3 33.5 L29.9 28.8" stroke="#f3f2d9" stroke-width=".6"/>
</svg>'''
forms['h4-pointing-gauntlet']=ET.fromstring(hand)
# Shorter, wider, rounded index; move the palm toward the fingertip.
hand_paths=list(forms['h4-pointing-gauntlet'].findall(NS+'path'))
hand_paths[0].set('d','M4 3 Q2.9 3.2 3.5 4.9 L8.8 12.8 L9.6 14.5 L7.2 13.5 Q5.3 12.4 4.8 14.6 Q4.4 16 6 18.2 L11.3 24.2 L17.6 28.5 L21 32 L29.5 24.7 L25.1 21.4 L23.5 16.5 Q22.5 14.5 20.7 14.8 Q20.3 12.5 18.4 12.4 L16.6 12.8 Q15.9 10.5 14.2 10.3 L12.6 11.1 L6.4 4.3 Q5 2.9 4 3Z')
hand_paths[1].set('d','M4 4.2 Q4.2 3.8 5.2 4.7 L13.1 13.8 L15.8 15.5 L21.7 17.5 L24.1 22.6 L19.1 27.5 L12.1 23 L6.5 17.4 Q5.2 15.4 6 14.4 L7 14.8 L11.2 17.5 L11.9 15 L9.7 11.9Z')
hand_paths[2].set('d','M4 4.2 L9.7 11.9 L11.9 15 L13.1 13.8 L5.8 4.9 Q4.6 3.6 4 4.2Z')
hand_paths[3].set('d','M4.6 5.3 L10 12.5')
hand_paths[4].set('d','M6.4 8.2 L8.5 6.7 M8.9 11.5 L11 10')
for path in hand_paths[5:]:path.set('transform','translate(-3 -4)')
for key,root in forms.items():
    path=OUT/f'{key}.svg';ET.ElementTree(root).write(path,encoding='unicode')
    for size in (32,40):subprocess.run(['rsvg-convert',str(path),'-w',str(size),'-h',str(size),'-o',str(OUT/f'{key}-{size}.png')],check=True)

parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="1190" viewBox="0 0 1120 1190"><rect width="1120" height="1190" fill="#0b130e"/>']
def txt(x,y,s,size=13,col='#bdc9b9'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{col}">{escape(s)}</text>')
def rect(x,y,w,h,c,stroke='#43513b'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def png(key,size,x,y):
    p=OUT/f'{key}-{size}.png'
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="data:image/png;base64,{b64encode(p.read_bytes()).decode()}"/>')
def hero(key,x,y,w):
    root=forms[key];art=''.join(ET.tostring(e,encoding='unicode') for e in root if e.tag not in (NS+'title',NS+'desc'))
    for ident in sorted([e.get('id') for e in root.iter() if e.get('id')],key=len,reverse=True):
        art=art.replace(f'id="{ident}"',f'id="{key}-{ident}"').replace(f'url(#{ident})',f'url(#{key}-{ident})')
    parts.append(f'<svg x="{x}" y="{y}" width="{w}" height="{w}" viewBox="0 0 40 40">{art}</svg>')
txt(24,42,'TomeNET SV / четыре подхода к Interactive',28,'#efe9d3')
txt(24,72,'После исследования: собственные концепты, не копии чужих hover sprites.',14,'#d3b96c')
txt(24,103,'UI hover и действие в мире различаются. Выбранный default не меняем.',13)
txt(798,99,'DEFAULT',13,'#d3b96c');png('default',32,900,73);png('default',40,978,68)
txt(938,97,'32',11);txt(1020,97,'40',11)
keys=list(forms)[1:]
titles=['H1 · Курсор прежний','H2 · Весь металл светлее','H3 · Печать действия','H4 · Указующая перчатка']
notes=[
 ['Сигнал переносится в control.','Pointer остаётся узнаваемым.','Нет отдельного cursor-сигнала;','нужен ясный hover элемента.'],
 ['Меняется вся светлотная масса,','а не маленькая вставка.','Форма и точность сохраняются;','на светлом фоне эффект слабее.'],
 ['Стрелка + отдельный знак','доступного действия.','Заметен, но занимает место;','значение печати надо выучить.'],
 ['Другой силуэт и понятный','жест указательного пальца.','Сильный переход; больше площадь','и возможная ассоциация с pickup.']]
for i,key in enumerate(keys):
    x=20+(i%2)*550;y=137+(i//2)*502
    rect(x,y,530,482,'#111b14')
    txt(x+18,y+33,titles[i],23,'#efe9d3')
    hero(key,x+17,y+58,215)
    for n,line in enumerate(notes[i]):txt(x+237,y+90+n*25,line,13,'#e5ddc5' if n<2 else '#a9b8a3')
    txt(x+18,y+276,'32 и40px · исходные PNG1:1',13,'#d3b96c')
    for j,col in enumerate(('#040b06','#dfdfd0')):
        bx=x+18+j*250
        rect(bx,y+292,240,69,col)
        png(key,32,bx+45,y+309);png(key,40,bx+142,y+305)
        txt(bx+83,y+331,'32',11,'#8f9d85' if j==0 else '#56654e')
        txt(bx+186,y+331,'40',11,'#8f9d85' if j==0 else '#56654e')
    if i==0:
        txt(x+18,y+388,'Схема control: до → hover',12,'#d3b96c')
        rect(x+18,y+403,205,51,'#0a110c','#625e3c');txt(x+43,y+434,'CHARACTER',13,'#a9af9e')
        rect(x+275,y+403,232,51,'#24351f','#e2bd45');txt(x+293,y+434,'CHARACTER',13,'#f3dfa1')
        png('default',32,x+180,y+420);png('default',32,x+460,y+420)
        txt(x+236,y+435,'→',21,'#d3b96c')
    else:
        txt(x+18,y+401,['','Рекомендованный баланс для SV.','Badge не означает выбранный target.','Не переносить Sacred world-hand',''][i],14,'#d3b96c')
        txt(x+18,y+430,['','Статический металл, без glow и анимации.','Это новый общий знак, не конкретная команда.','на все UI-кнопки без собственного решения.'][i],12)
        txt(x+18,y+455,'Оригинальная интерпретация; native не проверен.',12,'#90a18a')
txt(24,1166,'Форма/цвет hover других игр подтверждены лишь в указанных в research.md контекстах. Здесь — предложения для выбора.',12)
parts.append('</svg>')
(OUT/'presentation.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'):ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'presentation.svg'),'-o',str(OUT/'presentation.png')],check=True)
print('Rendered4approaches + default, SVG and PNG32/40; XML checked.')
