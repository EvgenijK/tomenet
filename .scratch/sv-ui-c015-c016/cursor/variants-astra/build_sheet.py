#!/usr/bin/env python3
"""Rebuild this design sheet; no production files or original evidence modified."""
from pathlib import Path
from base64 import b64encode
from html import escape
import json
import subprocess
import xml.etree.ElementTree as ET

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
P = '#eeeadd'
G = '#c9aa4d'
INK = '#101711'

def shape(d, fill=P, sw=2):
    return f'<path d="{d}" fill="{fill}" stroke="{INK}" stroke-width="{sw}" stroke-linejoin="round"/>'

forms = {
    'a-chisel': shape('M3 3 L21 14 L13 16 L10 25 Z') +
        f'<path d="M6 7 L11 20 L13 15 Z" fill="{G}"/>',
    'b-stylus': shape('M3 3 L12 8 L21 23 L18 26 L8 14 Z') +
        f'<path d="M5 5 L17 19 L11 9 Z" fill="#a6aea2"/><path d="M16 20 L20 24" stroke="{G}" stroke-width="2"/>',
    'c-leaf': shape('M3 3 C14 4 25 10 24 22 C17 27 7 18 3 3 Z') +
        f'<path d="M6 6 Q11 15 22 23 M12 13 L18 12" fill="none" stroke="#8b8358" stroke-width="1.4"/>',
    'd-open-angle': shape('M3 3 L22 12 L19 15 L8 9 L11 22 L7 24 Z') +
        f'<path d="M7 8 L11 20" fill="none" stroke="{G}" stroke-width="1.5"/>',
}
names = ['A · Резная стрелка', 'B · Стилус картографа', 'C · Светлый лист', 'D · Открытый угол']
subs = ['Уточнение Mithril · рекомендую', 'Узкая альтернатива Dúnedain', 'Контрастная адаптация Mallorn', 'От геометрии рамок UI']
notes = [
    ['Знакомый силуэт, ясное остриё.', 'Меньше декора и перекрытия.', 'Цена: сдержанный характер.'],
    ['Узкое тело, лёгкий фэнтези-мотив.', 'Похоже на инструмент письма.', 'Цена: длинная диагональ.'],
    ['Самый органический силуэт.', 'Светлый, не зелёный на зелени.', 'Цена: широкое перекрытие.'],
    ['Открытый центр, мало заливки.', 'На пёстром фоне силуэт дробится.', 'Цена: сходство с marker.'],
]
defs = ''.join(f'<g id="{k}">{v}</g>' for k,v in forms.items())
for key, body in forms.items():
    (OUT / f'{key}.svg').write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">{body}</svg>')

sources = {
    'login': (ROOT / 'docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png', (590, 355, 210, 130)),
    'character': (ROOT / '.scratch/sv-c012/browser-visual/html-character-final.jpg', (510, 212, 210, 130)),
    'tiles': (ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg', (810, 610, 210, 130)),
}
for key, (path, crop) in sources.items():
    mime = 'image/jpeg' if path.suffix == '.jpg' else 'image/png'
    data = b64encode(path.read_bytes()).decode()
    defs += f'<image id="img-{key}" width="1932" height="1208" href="data:{mime};base64,{data}"/>'

parts = [f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="1420" height="1390" viewBox="0 0 1420 1390"><defs>{defs}</defs><rect width="1420" height="1390" fill="#10140f"/>']
def text(x,y,s,size=13,color='#b7bbae'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans, sans-serif" font-size="{size}" fill="{color}">{escape(s)}</text>')
def rect(x,y,w,h,fill,stroke='none'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" stroke="{stroke}"/>')
def use(key,x,y,scale=1):
    parts.append(f'<use href="#{key}" transform="translate({x} {y}) scale({scale})"/>')

text(28,38,'TomeNET SV / четыре формы указателя мыши',26,P)
text(28,66,'Дизайн-предложения · 25.11.2026 · не внедрены · не являются утверждённым UX',13,G)
text(28,91,'В каждом фоне один и тот же hotspot. Указатель 32×32 px при 100%; увеличенная форма слева — 4×.',13)
text(28,114,'Смотрите файл в исходном размере: предпросмотр приложения может уменьшать всё полотно.',12)

cols = [285,510,735,960,1185]
labels = [('Login / native capture','Фрагмент без масштаба'),('Character / HTML capture','Фрагмент без масштаба'),('ASCII / schematic','Сетка 12×18, пример'),('Bree tiles / HTML capture','Atlas + foreground glyphs'),('Светлая клетка / schematic','Stress case, не новая тема')]
for x,(a,b) in zip(cols,labels):
    text(x,151,a,12,G)
    text(x,171,b,10)

for i,(key,body) in enumerate(forms.items()):
    y = 191 + i*248
    rect(18,y-9,1384,233,'#151a13' if i%2==0 else '#10140f','#30392a')
    text(30,y+16,names[i],18,P)
    text(30,y+38,subs[i],11,G)
    use(key,40,y+49,4)
    text(184,y+86,'4×',14)
    text(184,y+109,'(3,3)',12)
    text(184,y+127,'hotspot',10)
    # Annotated hotspot only on enlarged diagram; absent on the cursor asset.
    parts.append(f'<circle cx="52" cy="{y+61}" r="3" fill="none" stroke="#ed7a7a" stroke-width="1"/>')
    for j,s in enumerate(notes[i]): text(30,y+179+j*16,s,11)
    for c,x in enumerate(cols):
        cy=y+49
        rect(x,cy,210,130,'#020403','#55472b')
        if c in (0,1,3):
            source = {0:'login',1:'character',3:'tiles'}[c]
            a,b,w,h = sources[source][1]
            parts.append(f'<svg x="{x}" y="{cy}" width="210" height="130" viewBox="{a} {b} {w} {h}"><use href="#img-{source}"/></svg>')
        elif c==2:
            rows = ['########..^^^^..','...$....#.......','..D.....#..o....','......@....!....','...+....#......~','####.####..~~~~~']
            colors = {'#':'#c2c5be','D':'#e82d2b','@':'#eeeadd','o':'#4ee655','$':'#c9aa4d','!':'#3fcfd2','~':'#3263ed','^':'#776338','+':'#bd912f','.':'#4c5d42'}
            for ry,row in enumerate(rows):
                for rx,ch in enumerate(row):
                    parts.append(f'<text x="{x+10+rx*12}" y="{cy+18+ry*18}" font-family="DejaVu Sans Mono" font-size="15" fill="{colors[ch]}">{escape(ch)}</text>')
        else:
            rect(x,cy,210,130,'#e2dfca')
            for yy in range(5):
                for xx in range(9):
                    rect(x+xx*24,cy+yy*26,23,25,['#d7d8d2','#f0eddf','#aeb3aa'][(xx+yy)%3])
            text(x+12,cy+24,'#',21,'#fffef6')
            text(x+142,cy+105,'@',22,'#555e51')
        use(key,x+94,cy+48)
        text(x,cy+154,'100% · одинаковый размер и остриё',10)

rect(18,1192,1384,176,'#080c08','#55472b')
text(32,1217,'Одна форма для login, панелей и карты. Cursor ≠ map target / selector ≠ текстовая каретка.',16,P)
text(32,1245,'Hover: реакция элемента UI, без новой формы. Text: системный I-beam только над редактируемым текстом.',13)
text(32,1270,'Wait: прогресс и Cancel в интерфейсе; указатель остаётся обычным. Прицел не включается от самого наведения на карту.',13)
text(32,1295,'Масштаб дисплея 100 / 150 / 200% → bitmap 32 / 48 / 64; hotspot (3,3) / (5,5) / (6,6), с округлением.',13)
text(32,1320,'Размер не следует map fit или UI scale. Это предложение: Linux native/DPI и точность на клетках ещё не проверены.',13,G)
text(32,1346,'Источник фонов и ограничения сравнения: design.md. Курсоры наложены в SVG; это не screenshot установленного native cursor.',11)
parts.append('</svg>')
(OUT/'comparison.svg').write_text(''.join(parts))
for p in OUT.glob('*.svg'): ET.parse(p)
subprocess.run(['rsvg-convert',str(OUT/'comparison.svg'),'-o',str(OUT/'comparison.png')],check=True)
manifest = {'canvas':[32,32],'hotspot':[3,3],'status':'proposal, not installed','crop_scale':1,'sources':{k:{'path':str(v[0]),'crop':v[1]} for k,v in sources.items()}}
(OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n')
print('Wrote four SVG forms, comparison.svg/png, manifest.json; XML parsed successfully.')
