#!/usr/bin/env python3
"""Analysis board only. Existing artwork is embedded unchanged."""
from pathlib import Path
from base64 import b64encode
from html import escape
import subprocess
P=Path(__file__).resolve().parent
def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="910"><rect width="1120" height="910" fill="#111914"/>']
def txt(x,y,s,n=13,c='#e5e5d8'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{escape(s)}</text>')
def rect(x,y,w,h):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="#18221a" stroke="#44543f"/>')
def im(p,x,y,w,h):parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" href="{uri(p)}"/>')
txt(24,38,'P1 / критический разбор, без нового дизайна',26)
txt(24,65,'Сверху — неизменённый P1. Снизу — узкие excerpts оригинальных руководств.',13,'#d1b879')
for i,key in enumerate(('grab','grabbing')):
 x=16+i*280;rect(x,88,268,355);txt(x+15,117,'P1 '+key,18)
 im(P.parent/f'pan-p1-refined/p1-{key}-200.png',x+35,122,200,200)
 txt(x+15,333,'×5; реальные размеры ниже',11,'#c4b480')
 for j,n in enumerate((32,40,48)):
  im(P.parent/f'pan-p1-refined/p1-{key}-{n}.png',x+25+j*77,350,n,n)
  txt(x+29+j*77,425,str(n)+' px',10,'#adbea6')
rect(576,88,528,355)
txt(592,119,'Что в P1 слабее',19)
lines=[('1. Силуэт','Пальцы выглядят прямыми мягкими трубками.'),('2. Иерархия формы','Большая пластина-щит доминирует над жестом.'),('3. Сжатие','Четыре костяшки похожи на ряд округлых кнопок.'),('4. Материал','Мягкий градиент и общий кант дают «пластик».'),('5. Размер32','Тонкие швы исчезают; масса пластины остаётся.')]
for i,(a,b) in enumerate(lines):
 y=153+i*51;txt(592,y,a,14,'#dec57d');txt(592,y+20,b,12)
txt(24,473,'Реальные игровые ориентиры · НЕ доказанные grab/grabbing пары',18)
cards=[
('Sacred Gold','sacred-usable-excerpt.png','Ascaron, Gold manual, p15','Usable / pickup; не pan','Пальцы направлены по диагонали;','компактная кисть, ясные зазоры.','Форма различима; не native px.'),
('Baldur’s Gate','bg-pickup-excerpt.png','BioWare, reference card, PDF3','Pick Up Item; не pan','Щипок и объект дают смысл;','кисть согнута, а не фронтальна.','Печатная иллюстрация, 1цвет.'),
('Black & White','bw-pan-excerpt.png','Lionhead, manual DE, p5','Grab land / pan подтверждён','Рука включена в движение мира;','снимок слишком мал для фасок.','Ограничено: мелкий серый кадр.'),
('Dungeon Keeper','dk-hand-excerpt.png','Bullfrog, Gold manual, p24','Hand of Evil / pickup; не pan','Рука взаимодействует с целью;','анатомию по этому кадру не судим.','Ограничено: мелкий серый кадр.'),
('Warcraft II BNE','wc2-pointer-excerpt.png','Blizzard, manual1999, p8','Указатель UI; не grab-пара','Диагональный жест и тёмная','манжета; не мера пропорций P1.','Ограничено: увеличенный кадр.')]
for i,(name,file,credit,role,a,b,lim) in enumerate(cards):
 x=16+i*221;rect(x,490,212,351);txt(x+11,518,name,17)
 im(P/file,x+37,535,138,138)
 txt(x+10,696,role,10,'#dec57d');txt(x+10,720,a,10);txt(x+10,737,b,10)
 txt(x+10,767,credit,9,'#b7c5af');txt(x+10,792,lim,9,'#d6b59b')
 txt(x+10,818,'Увеличенный excerpt; масштаб разный.',9,'#b7c5af')
txt(24,870,'Источники и точные страницы/crops — research.md. Изображения принадлежат указанным правообладателям.',11,'#b7c5af')
txt(24,893,'Большой палец P1 grabbing исправлен правильно. Следующая работа должна менять конструкцию, а не добавлять блики.',12,'#dec57d')
p=P/'evidence.svg';p.write_text(''.join(parts)+'</svg>')
subprocess.run(['rsvg-convert',str(p),'-o',str(P/'evidence.png')],check=True)
