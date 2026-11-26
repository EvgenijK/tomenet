#!/usr/bin/env python3
"""Reproducible original arrow concepts; no production or previous assets changed."""
from pathlib import Path
from base64 import b64encode
from html import escape
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
GRAD='''
<linearGradient id="steel" x1="0" y1="0" x2="1" y2=".75"><stop stop-color="#fff9e8"/><stop offset=".23" stop-color="#c6d0c8"/><stop offset=".47" stop-color="#82948b"/><stop offset=".52" stop-color="#e7ebe0"/><stop offset=".83" stop-color="#637c70"/><stop offset="1" stop-color="#2d473c"/></linearGradient>
<linearGradient id="gold" x1="0" y1="0" x2=".8" y2="1"><stop stop-color="#fff1b5"/><stop offset=".3" stop-color="#d5b566"/><stop offset=".52" stop-color="#765428"/><stop offset=".7" stop-color="#d5bb71"/><stop offset="1" stop-color="#4b3d22"/></linearGradient>
<linearGradient id="ivory" x1="0" y1="0" x2="1" y2=".8"><stop stop-color="#fffdec"/><stop offset=".3" stop-color="#e6e6d1"/><stop offset=".53" stop-color="#99b9aa"/><stop offset=".59" stop-color="#f3f2d8"/><stop offset="1" stop-color="#748f7f"/></linearGradient>
<linearGradient id="recess" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#091d16"/><stop offset=".45" stop-color="#20392d"/><stop offset="1" stop-color="#4c6d55"/></linearGradient>
<linearGradient id="silver" x1="0" y1="0" x2="1" y2=".8"><stop stop-color="#fffbea"/><stop offset=".3" stop-color="#c5cec6"/><stop offset=".6" stop-color="#82948a"/><stop offset="1" stop-color="#243c30"/></linearGradient>
<linearGradient id="jade" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#d1f1dc"/><stop offset=".3" stop-color="#88b6a0"/><stop offset=".35" stop-color="#274f3e"/><stop offset=".7" stop-color="#7aa98a"/><stop offset="1" stop-color="#17382a"/></linearGradient>
'''

forge='''
<g stroke="#09130e" stroke-linejoin="round" stroke-linecap="round">
<path d="M4 3 L30 18 L21 21 L27 32 L21 35 L15 24 L8 30Z" fill="#1d3027" stroke-width="1.7"/>
<path d="M4.7 4 L28.2 18.1 L19.4 20.4 L25.4 31.5 L21.4 33.5 L15.2 22.4 L9.3 27.6Z" fill="url(#steel)" stroke-width=".55"/>
<path d="M5.7 5.5 L16.3 17.1 L19.4 20.4 L15.2 22.4 L9.3 27.6Z" fill="#e9eddd" stroke="none"/>
<path d="M5.7 5.5 L26 17.4 L19.4 18.8 L16.3 17.1Z" fill="#9bb0a0" stroke="none"/>
<path d="M9.2 10 L15.5 14 L22.8 18 L18.1 19.7 L14.1 24 L12.2 18Z" fill="url(#recess)" stroke="#5a7562" stroke-width=".6"/>
<path d="M12 13 L17 16.2 L14.7 21.3Z" fill="url(#silver)" stroke="#f4ecc8" stroke-width=".5"/>
<path d="M16.3 23 L20.6 21.4 L23 25.8 L18.6 27.6Z" fill="url(#gold)" stroke-width=".8"/>
<path d="M19.5 27.2 L23.1 25.9 L25.4 31.3 L21.4 33.3Z" fill="url(#steel)" stroke-width=".6"/>
<path d="M21.4 28 L23.2 31.4" stroke="#314d3d" stroke-width=".7"/>
<path d="M5 5 L9.4 25 M6 5 L27 17.4" fill="none" stroke="#fff6d8" stroke-width=".7"/>
<circle cx="18.7" cy="24.2" r=".65" fill="#fff0bd" stroke-width=".35"/><circle cx="21.4" cy="23.1" r=".65" fill="#fff0bd" stroke-width=".35"/>
</g>'''
elven='''
<g stroke="#0a1a12" stroke-linejoin="round" stroke-linecap="round">
<path d="M4 3 Q17 8 30 17 Q26 19.2 20.5 20 L25 31.7 L20 34 Q17.7 27 14.9 23.2 Q11.7 26.8 8 29 Q8.7 16.5 4 3Z" fill="url(#gold)" stroke-width="1.6"/>
<path d="M5.8 5.2 Q18.4 10.2 27.2 16.8 Q21.5 17.3 18.5 19.5 Q21.9 27.2 23.2 31 L20.8 32 Q18.6 25.6 14.7 20.4 Q12.4 24 9.8 26 Q10.2 15.5 5.8 5.2Z" fill="url(#ivory)" stroke-width=".55"/>
<path d="M7.5 7.4 Q15 10.2 21.5 15.7 Q16.7 15.2 14.2 18.2 Q12.3 21.3 11 22.5 Q11.8 16.9 7.5 7.4Z" fill="url(#recess)" stroke="#c1bd84" stroke-width=".65"/>
<path d="M6.5 6.1 Q14.6 12 15 16.2 Q14.8 18.6 12.4 21.8 Q18.7 19 16.8 14.3 Q15.2 11.2 6.5 6.1Z" fill="url(#ivory)" stroke="#344d3b" stroke-width=".5"/>
<path d="M17.3 22 Q18.4 21.3 20.8 21 L22.3 25 Q19.5 25.3 18.8 26Z" fill="url(#gold)" stroke-width=".55"/>
<path d="M5.4 4.5 Q19.3 9.7 28.4 17 M5.4 5 Q9.6 16.5 9 26" fill="none" stroke="#fff8d8" stroke-width=".65"/>
<path d="M19.4 26.5 Q21.2 28.9 21.8 31.2" fill="none" stroke="#faf4d1" stroke-width=".7"/>
</g>'''
relic='''
<g stroke="#0a150f" stroke-linejoin="round" stroke-linecap="round">
<path d="M4 3 L19 8 L31 18 L23.4 20.2 L20.4 23 L24.5 31.2 L18.7 35 L14.4 25 L7.4 30 L7.2 16Z" fill="url(#gold)" stroke-width="1.7"/>
<path d="M5.8 5.1 L17.7 9.9 L28.1 17.5 L21.6 19.1 L17.8 22.1 L22.5 30.6 L19.4 32.6 L15 22.5 L9.1 27 L9 15.4Z" fill="url(#silver)" stroke-width=".7"/>
<path d="M6.1 5.4 L13.3 13.5 L15 22.5 L9.1 27 L9 15.4Z" fill="#e4e7cf" stroke="none"/>
<path d="M13.3 13.5 L17.7 9.9 L28.1 17.5 L21.6 19.1Z" fill="#a0b4a0" stroke="none"/>
<path d="M12.4 10.5 L24.2 17 L18.4 20.4 L14 25 L10.1 15.6Z" fill="url(#recess)" stroke="#d8c07d" stroke-width=".85"/>
<path d="M13.7 12.5 L17.8 15 L16.8 19.8 L13.2 22.1 L11.8 16Z" fill="url(#jade)" stroke="#e2ddaf" stroke-width=".65"/>
<path d="M19.2 15.8 L20.8 16.8 L19 18 M13.1 17.2 L15 15.6 L15.8 17.8 L14 19.4" fill="none" stroke="#dbe8c3" stroke-width=".7"/>
<path d="M16.6 25.4 L20.9 23.8 L22.2 27 L18 28.7Z" fill="url(#gold)" stroke-width=".7"/>
<path d="M18.7 29 L21.3 28.1 L22.5 30.7 L19.5 32.5Z" fill="url(#recess)" stroke-width=".5"/>
<path d="M5.2 4.1 L18.1 8.8 L29.4 17.7 M5.2 5 L8 16 L8.3 28" fill="none" stroke="#fff1bd" stroke-width=".65"/>
<path d="M25.1 13.1 L24 15.1 M8.3 22 L10.4 22.5" fill="none" stroke="#5c5b3b" stroke-width=".65"/>
</g>'''
forms={'s1-forged-arrow':forge,'s2-elven-arrow':elven,'s3-relic-arrow':relic}
names=['S1 · Кованая стрелка','S2 · Эльфийская стрелка','S3 · Древняя реликвия']
subs=['Сталь, рёбра, бронзовое крепление','Светлый сплав, плавные накладные грани','Серебряное тело, бронза, руническая вставка']
material=[['Объёмная стальная грань','Утопленная середина','Рёбра по контуру','Бронзовый хомут'],['Светлая основная масса','Плавное рельефное ребро','Тёмный внутренний паз','Тонкая золотая оправа'],['Многогранный корпус','Утопленный камень','Светлая внешняя кромка','Руны внутри, не у острия']]
notes=[
 ['Самый ясный общий pointer.','Выемка и хвост читаются на 32 px.','Меньше орнамента, больше металла.','На карте важнее силуэт и кромка,','чем отдельные заклёпки.','Компромисс: строже и спокойнее','двух остальных вариантов.'],
 ['Более лёгкое фэнтези-направление.','Плавные грани, но остаётся стрелкой.','Тёплый металл связан с рамками SV.','На 32 px плавный рельеф заметнее','мелких линий внутри него.','Компромисс: золото на terrain','сильнее зависит от тёмного края.'],
 ['Самая выраженная игровая вещь.','Орнаментальная стрелка-артефакт.','Кончик остаётся светлым и чистым.','Камень и руны расположены глубже','в корпусе, не образуют прицел.','Компромисс: корпус немного шире;','на 32 px руны становятся фактурой.']]
for k,v in forms.items():
 (OUT/f'{k}.svg').write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><defs>{GRAD}</defs>{v}</svg>')
defs=GRAD+''.join(f'<g id="{k}">{v}</g>' for k,v in forms.items())
sources={
 'login':(ROOT/'docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png',(590,355,210,112)),
 'character':(ROOT/'.scratch/sv-c012/browser-visual/html-character-final.jpg',(510,212,210,112)),
 'tiles':(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg',(810,610,210,112))}
for k,(p,crop) in sources.items():
 mime='image/jpeg' if p.suffix=='.jpg' else 'image/png'
 defs+=f'<image id="img-{k}" width="1932" height="1208" href="data:{mime};base64,{b64encode(p.read_bytes()).decode()}"/>'
parts=[f'<svg xmlns="http://www.w3.org/2000/svg" width="1460" height="1430" viewBox="0 0 1460 1430"><defs>{defs}</defs><rect width="1460" height="1430" fill="#0b100d"/>']
def txt(x,y,s,size=13,fill='#bdc5b8'):
 parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{fill}">{escape(s)}</text>')
def rect(x,y,w,h,fill,stroke='none'):
 parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" stroke="{stroke}"/>')
def use(k,x,y,s=1):parts.append(f'<use href="#{k}" transform="translate({x} {y}) scale({s})"/>')
txt(28,40,'TomeNET SV / игровая стрелка',29,'#eee8d5')
txt(28,69,'Три новых направления · NW-остриё, выемка и хвост у всех · оригинальная художественная разработка',14,'#d5b867')
txt(28,94,'От рамок и материалов прототипа — к объёмному cursor. Sacred Gold задаёт принцип орнаментальной стрелки, не её копию.',12)
txt(28,117,'Не внедрено. Размеры 32 и 40 px показаны ниже; крупная форма — 4× от canvas 40. Смотреть изображение в масштабе 100%.',12)
for i,k in enumerate(forms):
 x=20+i*480
 rect(x,143,460,1130,'#121a15','#4c4930')
 txt(x+18,177,names[i],23,'#f0e8d3')
 txt(x+18,201,subs[i],11,'#c9ae6a')
 rect(x+18,218,424,202,'#080e0b','#293b2e')
 use(k,x+35,232,4)
 txt(x+225,247,'Конструкция',12,'#c9ae6a')
 for n,t in enumerate(material[i]):txt(x+225,274+n*23,t,11)
 txt(x+225,386,'4× · без glow / шлейфа',11,'#8d9d8e')
 txt(x+18,448,'Реальный размер / 100% просмотра',14,'#e5dec8')
 rect(x+18,465,424,68,'#030805','#293b2e')
 use(k,x+65,479,.8);txt(x+110,505,'32 px',12)
 use(k,x+235,476,1);txt(x+290,505,'40 px',12)
 contexts=[('login','Login · native capture'),('character','Character · HTML capture'),('ascii','ASCII · schematic'),('tiles','Bree tiles · HTML capture')]
 for j,(ctx,title) in enumerate(contexts):
  bx=x+18+(j%2)*216; by=575+(j//2)*157
  txt(bx,by-9,title,11,'#c9ae6a');rect(bx,by,210,112,'#020503','#4e4a30')
  if ctx in sources:
   a,b,w,h=sources[ctx][1]
   parts.append(f'<svg x="{bx}" y="{by}" width="210" height="112" viewBox="{a} {b} {w} {h}"><use href="#img-{ctx}"/></svg>')
  else:
   rows=['#######...^^^^...','...$....#.......','..D.....#..o....','......@....!....','...+....#.....~~']
   colors={'#':'#c2c5be','D':'#e82d2b','@':'#eeeadd','o':'#4ee655','$':'#c9aa4d','!':'#3fcfd2','~':'#3263ed','^':'#776338','+':'#bd912f','.':'#4c5d42'}
   for ry,row in enumerate(rows):
    for rx,ch in enumerate(row):
     parts.append(f'<text x="{bx+9+rx*12}" y="{by+18+ry*18}" font-family="DejaVu Sans Mono" font-size="15" fill="{colors[ch]}">{escape(ch)}</text>')
  use(k,bx+98-4*.8,by+49-3*.8,.8)
  txt(bx,by+130,'32 px · общий hotspot',10,'#879986')
 txt(x+18,899,'Светлая поверхность / stress case',12,'#c9ae6a')
 for j,col in enumerate(['#dedecf','#060c09']):
  bx=x+18+j*216; by=914;rect(bx,by,210,80,col,'#4e4a30')
  txt(bx+13,by+20,'32 px',10,'#788173');txt(bx+116,by+20,'40 px',10,'#788173')
  use(k,bx+40,by+30,.8);use(k,bx+135,by+26,1)
 for n,line in enumerate(notes[i]):txt(x+18,1031+n*23,line,12,'#e7dfc9' if n==0 else '#bdc5b8')
 txt(x+18,1224,'Общий hotspot: (4,3) на canvas 40',12,'#c9ae6a')
 txt(x+18,1247,'Native/DPI/hit testing ещё не проверены.',11,'#8d9d8e')
rect(20,1292,1420,116,'#080e0a','#4c4930')
txt(36,1320,'Рекомендация для следующего просмотра: S3 — наиболее выраженная игровая стрелка; S1 — более строгая альтернатива.',15,'#eee8d5')
txt(36,1347,'Один pointer для login, панелей и карты. Hover — в элементе; text — I-beam; ожидание — в UI. Map selector остаётся отдельно.',13)
txt(36,1373,'Capture-фрагменты исторические, вставлены 1:1. ASCII и светлый фон — schematic. Курсоры наложены в SVG, не сняты с SDL.',12)
txt(36,1394,'Деталь не определяет попадание: у всех точка выбора — NW-остриё. Размер не следует map fit или UI scale.',11,'#c9ae6a')
parts.append('</svg>')
(OUT/'comparison.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'):ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'comparison.svg'),'-o',str(OUT/'comparison.png')],check=True)
print('Wrote three original arrow SVGs and comparison.svg/png; XML parsed.')
