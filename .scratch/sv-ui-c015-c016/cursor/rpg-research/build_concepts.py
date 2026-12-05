#!/usr/bin/env python3
"""Original vector RPG cursor concepts; does not touch rejected work or production."""
from pathlib import Path
from base64 import b64encode
from html import escape
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
GRAD='''
<linearGradient id="steel" x1="0" y1="0" x2="1" y2=".8"><stop stop-color="#fcf7df"/><stop offset=".22" stop-color="#c6ccc4"/><stop offset=".48" stop-color="#84968f"/><stop offset=".56" stop-color="#e6e8d8"/><stop offset=".8" stop-color="#718279"/><stop offset="1" stop-color="#273c36"/></linearGradient>
<linearGradient id="gold" x1="0" y1="0" x2=".8" y2="1"><stop stop-color="#fff1b3"/><stop offset=".25" stop-color="#d4b461"/><stop offset=".5" stop-color="#8d652a"/><stop offset=".68" stop-color="#e0c578"/><stop offset="1" stop-color="#665027"/></linearGradient>
<linearGradient id="darksteel" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#a4b4ad"/><stop offset=".42" stop-color="#455f56"/><stop offset="1" stop-color="#172c26"/></linearGradient>
<linearGradient id="leather" x1="0" y1="0" x2="1" y2="0"><stop stop-color="#1e201a"/><stop offset=".45" stop-color="#795c38"/><stop offset="1" stop-color="#242b21"/></linearGradient>
<linearGradient id="blade" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#fffbe9"/><stop offset=".38" stop-color="#cbd8d0"/><stop offset=".45" stop-color="#6d8c82"/><stop offset=".62" stop-color="#dce6db"/><stop offset="1" stop-color="#49645b"/></linearGradient>
<radialGradient id="gem" cx=".3" cy=".2" r=".9"><stop stop-color="#d7f7d3"/><stop offset=".22" stop-color="#90bbaa"/><stop offset=".55" stop-color="#3f7867"/><stop offset="1" stop-color="#112f29"/></radialGradient>
'''

hand='''
<g stroke="#09130e" stroke-linejoin="round" stroke-linecap="round">
<path d="M7 3 Q4 2 4 6 L10 17 L7 15 Q3 13 3 17 L8 26 Q10 29 16 32 L17 37 L32 37 L32 29 Q35 24 31 18 L28 14 Q26 11 24 13 Q22 9 19 11 Q17 8 15 11 L11 5 Q10 3 7 3Z" fill="url(#leather)" stroke-width="1.7"/>
<path d="M5 4 Q7 2.8 9 5 L12 9 L8.5 11.5 L5 6.5Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M8.5 11.5 L12.3 9.7 L15 14 L11.2 16Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M11.2 16 L15.3 14 L18 18.4 L14 21Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M14.8 11 Q17 9.2 19 13 L21 17 L17.7 18.5 L15.6 15Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M19.5 12.8 Q21 10.2 23.3 13.2 L25.7 17.2 L22 19 L20.3 16.1Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M24.4 14.4 Q26.2 11.9 28.2 15.6 L30.9 19.3 L27.3 21 L25 18Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M13.5 20 L18 17.8 L23.3 19.3 L28.2 20 L31.7 24 L29.3 30 L21 33 L14.1 29 L10.2 23Z" fill="url(#darksteel)" stroke-width="1"/>
<path d="M15.6 21 L20 19.2 L27.5 21.3 L29.2 24.4 L26.6 28.8 L20.5 30 L15.4 27Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M4.4 16.2 Q5.7 14.8 7.2 16.4 L11.6 20 L12.6 23 L10.2 25 L7.6 22.1Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M17 31 L30.5 29.8 L32.5 36.8 L17.5 37Z" fill="url(#gold)" stroke-width="1.2"/>
<path d="M18.8 32.8 L29.2 32 L29.8 34.8 L19.5 35.6Z" fill="#1e3027" stroke-width=".7"/>
<path d="M21 33.5 L24 32.8 L26.5 33.3 L24.1 34.8Z" fill="url(#gold)" stroke-width=".4"/>
<path d="M5.3 4.8 L8.2 9.3 M10.1 12.2 L12 15 M16.1 22 L20.3 20.3 L26.5 22" fill="none" stroke="#fff9dd" stroke-width=".7"/>
<path d="M18.4 23 L23 24.7 L26 23 M18.8 25 L23 26.6" fill="none" stroke="#3f574b" stroke-width=".6"/>
<circle cx="18" cy="31.8" r=".8" fill="#fff0b0" stroke-width=".4"/><circle cx="29.8" cy="31.2" r=".8" fill="#fff0b0" stroke-width=".4"/>
</g>'''
sword='''
<g stroke="#09130e" stroke-linejoin="round" stroke-linecap="round">
<path d="M20 22 L23 20 L34 31 L31 35Z" fill="url(#leather)" stroke-width="1.8"/>
<path d="M24 23 L27 22 M26 25 L29 24 M28 27 L31 26 M30 29 L33 28" stroke="#c9b579" stroke-width="1"/>
<path d="M4 3 L15 8 L24 19 L23 23 L19 24 L8 15Z" fill="url(#blade)" stroke-width="1.7"/>
<path d="M4.8 3.9 L19 18 L22 22 L19.6 22.6 L10 13.8Z" fill="#eef2df" stroke="none"/>
<path d="M6.6 5.7 L20.5 19.9 L22.1 21.9" fill="none" stroke="#577b6b" stroke-width=".9"/>
<path d="M12 10 L13.7 12 L12.7 13.4 M15 13 L17 15 L15.8 16.4" fill="none" stroke="#476554" stroke-width=".7"/>
<path d="M12 27 L13 22 L17 21 L24 14 L25 10 L29 12 L29 16 L25 19 L20 24 L17 29Z" fill="url(#gold)" stroke-width="1.5"/>
<path d="M13.4 25.4 L16 23 L25.8 14 L26.2 12.5" fill="none" stroke="#fff0b8" stroke-width=".8"/>
<path d="M18.5 21.5 L21.2 18.8 L24 21.4 L21.4 24.2Z" fill="url(#gem)" stroke="#e1c87d" stroke-width=".8"/>
<path d="M31 30 L35 30 L37 34 L33.7 37 L30 34Z" fill="url(#gold)" stroke-width="1.3"/>
<path d="M32.4 31.5 L35 33.8 L33.8 35.2" fill="none" stroke="#ffefb6" stroke-width=".8"/>
</g>'''
key='''
<g stroke="#09130e" stroke-linejoin="round" stroke-linecap="round">
<path d="M5 3 L9 4 L10 8 L14 8 L16 12 L13 15 L25 26 L22 29 L9 16 L5 17 L2 13 L5 10 L3 7Z" fill="url(#gold)" stroke-width="1.7"/>
<path d="M5.8 4.5 L7.3 6 L6.1 8.1 L7.5 11.4 L10.2 10.2 L12.5 12.4 L10.7 14 L24 26.8" fill="none" stroke="#ffedb0" stroke-width="1"/>
<path d="M15 16 L17 14 L22 19 L20 21Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M24 20 Q29 16 34 20 L38 25 L37 33 L31 38 L24 36 L19 31 L19 25Z M25.5 24.6 L23.5 27.4 L25.8 32.4 L30.3 34 L33.8 30.6 L33.8 26 L30 22.7Z" fill="url(#gold)" fill-rule="evenodd" stroke-width="1.4"/>
<path d="M25 21.5 Q29.5 18.5 33 22 L36 26 L35.7 31.8 L31 36" fill="none" stroke="#fff1ba" stroke-width=".8"/>
<path d="M20 27 L23 25 L25 28 L22 31Z" fill="url(#gem)" stroke="#cbbb80" stroke-width=".8"/>
<path d="M33 20 L36 23 L33 25 L30.8 22.6Z" fill="url(#steel)" stroke-width=".8"/>
<path d="M26.8 35.6 L28 34.2 M30 36.1 L30.6 34.6 M35.8 30.2 L34.7 29.6" fill="none" stroke="#5f4727" stroke-width=".7"/>
</g>'''
forms={'r1-gauntlet':hand,'r2-runeblade':sword,'r3-runekey':key}
names=['R1 · Латная рука','R2 · Рунический клинок','R3 · Ключ-артефакт']
subs=['Указывать, исследовать, выбирать','Стальной предмет с бронзовой гардой','Бронза, открытая оправа, руны']
hotspots=[(6,3),(4,3),(5,3)]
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
txt(28,40,'TomeNET SV / предметный язык RPG',29,'#eee8d5')
txt(28,69,'Новый раунд после отказа A–D · оригинальные концепты · без копирования игровых sprites',14,'#d5b867')
txt(28,94,'Рука и оружейные states подтверждены руководствами RPG; ключ — собственная интерпретация. Подробности: research.md.',12)
txt(28,117,'Это дизайн-лист, не внедрённый cursor. Реальный размер — 32 и 40 px; увеличенные формы — 4× от canvas40.',12)
for i,k in enumerate(forms):
 x=20+i*480
 rect(x,143,460,1130,'#121a15','#4c4930')
 txt(x+18,177,names[i],23,'#f0e8d3')
 txt(x+18,201,subs[i],12,'#c9ae6a')
 rect(x+18,218,424,202,'#080e0b','#293b2e')
 # Hero uses exactly the same vector asset as the small views.
 use(k,x+35,232,4)
 txt(x+225,247,'Материал',12,'#c9ae6a')
 material=[['Светлая сталь','Тёмные сочленения','Бронзовая манжета','Кожаная подкладка'],['Светлое лезвие','Гравировка','Кожаная рукоять','Камень в гарде'],['Тёплая бронза','Светлая кромка','Открытая головка','Зелёная вставка']][i]
 for n,t in enumerate(material):txt(x+225,274+n*23,t,12)
 txt(x+225,386,'4× · без glow / шлейфа',11,'#8d9d8e')
 txt(x+18,448,'Реальный размер / 100% просмотра',14,'#e5dec8')
 rect(x+18,465,424,68,'#030805','#293b2e')
 use(k,x+65,479,.8);txt(x+110,505,'32 px',12)
 use(k,x+235,476,1);txt(x+290,505,'40 px',12)
 # Contexts all use 32px cursors, with hotspot registered to the same point.
 contexts=[('login','Login · native capture'),('character','Character · HTML capture'),('ascii','ASCII · schematic'),('tiles','Bree tiles · HTML capture')]
 for j,(ctx,title) in enumerate(contexts):
  bx=x+18+(j%2)*216; by=575+(j//2)*157
  txt(bx,by-9,title,11,'#c9ae6a')
  rect(bx,by,210,112,'#020503','#4e4a30')
  if ctx in sources:
   a,b,w,h=sources[ctx][1]
   parts.append(f'<svg x="{bx}" y="{by}" width="210" height="112" viewBox="{a} {b} {w} {h}"><use href="#img-{ctx}"/></svg>')
  else:
   rows=['#######...^^^^...','...$....#.......','..D.....#..o....','......@....!....','...+....#.....~~']
   colors={'#':'#c2c5be','D':'#e82d2b','@':'#eeeadd','o':'#4ee655','$':'#c9aa4d','!':'#3fcfd2','~':'#3263ed','^':'#776338','+':'#bd912f','.':'#4c5d42'}
   for ry,row in enumerate(rows):
    for rx,ch in enumerate(row):
     parts.append(f'<text x="{bx+9+rx*12}" y="{by+18+ry*18}" font-family="DejaVu Sans Mono" font-size="15" fill="{colors[ch]}">{escape(ch)}</text>')
  hx,hy=hotspots[i]
  use(k,bx+98-hx*.8,by+49-hy*.8,.8)
  txt(bx,by+130,'32 px · общий hotspot',10,'#879986')
 txt(x+18,899,'Светлая поверхность / stress case',12,'#c9ae6a')
 for j,col in enumerate(['#dedecf','#060c09']):
  bx=x+18+j*216; by=914
  rect(bx,by,210,80,col,'#4e4a30')
  txt(bx+13,by+20,'32 px',10,'#788173')
  txt(bx+116,by+20,'40 px',10,'#788173')
  use(k,bx+40,by+30,.8);use(k,bx+135,by+26,1)
 lines=[
  ['Рекомендация для первого просмотра.','Рука работает в login и Character,','не обещает атаку или spell mode.','Палец задаёт точку; тело уходит вниз.','Цена: шире стрелки, манжета занимает','часть соседней клетки. На 32 px','сочленения читаются как свет/тень.'],
  ['Самый явно боевой образ.','Гарда и рукоять отличают его от','прежнего стилуса и простой стрелки.','Лезвие задаёт точку без кольца.','Цена: может обещать атаку в UI.','Нужна осознанная договорённость:','основной pointer или только combat?'],
  ['Самый необычный предметный образ.','Полая головка оставляет фон видимым.','Тёплый металл связан с рамками SV.','Кончик ключа — точка выбора.','Цена: может обещать unlock/use,','а при 32 px орнамент упрощается.','Не выдаётся за известный курсор PoE.']][i]
 for n,line in enumerate(lines):txt(x+18,1031+n*23,line,12,'#e7dfc9' if n==0 else '#bdc5b8')
 hx,hy=hotspots[i]
 txt(x+18,1224,f'Предложение hotspot: ({hx},{hy}) на canvas40',12,'#c9ae6a')
 txt(x+18,1247,'Native/DPI/hit testing ещё не проверены.',11,'#8d9d8e')
rect(20,1292,1420,116,'#080e0a','#4c4930')
txt(36,1320,'Mouse pointer ≠ map target / selector ≠ текстовая каретка.',17,'#eee8d5')
txt(36,1347,'Общий pointer не переключается в оружие только от входа на карту. Hover — в элементе; text — I-beam; ожидание — в UI.',13)
txt(36,1373,'Фрагменты native/HTML — исторические реальные captures 1:1. ASCII и светлый фон — schematic. Курсоры добавлены в SVG.',12)
txt(36,1394,'Увеличенные формы не доказывают читаемость 32 px. Сравнивайте маленькие views при исходном масштабе изображения.',11,'#c9ae6a')
parts.append('</svg>')
(OUT/'comparison.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'):ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'comparison.svg'),'-o',str(OUT/'comparison.png')],check=True)
print('Wrote original RPG concept SVGs and comparison.svg/png; XML parsed.')
