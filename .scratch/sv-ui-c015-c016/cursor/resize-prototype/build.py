#!/usr/bin/env python3
"""Scratch resize design question: connected arrow, splitter grip, open wedges.
python3 .scratch/sv-ui-c015-c016/cursor/resize-prototype/build.py
Native resize surfaces are not implemented by these drawings.
"""
from pathlib import Path
from base64 import b64encode
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
NS='http://www.w3.org/2000/svg'
DEFS='''<defs>
 <linearGradient id="steel" x1="0" y1="0" x2=".75" y2="1">
  <stop stop-color="#f0efe2"/><stop offset=".37" stop-color="#c6cdbd"/>
  <stop offset=".7" stop-color="#9ca991"/><stop offset="1" stop-color="#6b8068"/>
 </linearGradient>
 <linearGradient id="shade" x1="0" y1="0" x2=".65" y2="1">
  <stop stop-color="#b7c2ae"/><stop offset="1" stop-color="#536e55"/>
 </linearGradient>
 <linearGradient id="shaft" x1="0" y1="0" x2="0" y2="1">
  <stop stop-color="#eff0df"/><stop offset=".38" stop-color="#cbd2bf"/>
  <stop offset="1" stop-color="#71886c"/>
 </linearGradient>
</defs>'''


def path(ident,d,fill,stroke=None,width=.8):
    return f'<path id="{ident}" d="{d}" fill="{fill}"'+(f' stroke="{stroke}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"' if stroke else '')+'/>'


def line(ident,d,color='#f2f1e3',width=.25):
    return path(ident,d,'none',color,width)


def draw(key):
    if key=='R1':
        body=path('outline','M3.7 20 L13.4 11.7 L13.4 17.8 H26.6 V11.7 L36.3 20 L26.6 28.3 V22.2 H13.4 V28.3 Z','#6d826b','#122018',1.0)
        body+=path('bridge','M12.9 18.4 H27.1 V21.6 H12.9 Z','url(#shaft)')
        body+=path('left-lit','M4.65 20 L12.8 13.0 V18.4 L17.2 20 Z','url(#steel)')
        body+=path('left-shadow','M4.65 20 L12.8 27.0 V21.6 L17.2 20 Z','url(#shade)')
        body+=path('right-lit','M35.35 20 L27.2 13 V18.4 L22.8 20 Z','url(#steel)')
        body+=path('right-shadow','M35.35 20 L27.2 27 V21.6 L22.8 20 Z','url(#shade)')
        body+=line('leading-lips','M4.65 20 L12.8 13 M27.2 13 L35.35 20 M13.6 18.5 H26.4')
    elif key=='R2':
        body=''
        for ident,d,top,bottom in [
            ('left','M3.8 20 L12.8 13.1 V17.9 H15.0 V22.1 H12.8 V26.9 Z',
             'M4.7 20 L12.2 14.4 V18.5 L14.4 20 Z',
             'M4.7 20 L12.2 25.6 V21.5 L14.4 20 Z'),
            ('right','M36.2 20 L27.2 13.1 V17.9 H25 V22.1 H27.2 V26.9 Z',
             'M35.3 20 L27.8 14.4 V18.5 L25.6 20 Z',
             'M35.3 20 L27.8 25.6 V21.5 L25.6 20 Z')]:
            body+=path(ident+'-outline',d,'#75896e','#122018',1.0)
            body+=path(ident+'-lit',top,'url(#steel)')
            body+=path(ident+'-shadow',bottom,'url(#shade)')
        for i,x in enumerate((17.1,21.2)):
            body+=path(f'grip-{i}',f'M{x} 11.7 H{x+1.7} V28.3 H{x} Z','url(#shaft)','#122018',.85)
            body+=line(f'grip-{i}-lit',f'M{x+.4} 12.4 V27.6',width=.3)
    else:
        body=path('left-outline','M13.6 11.3 L3.9 20 L13.6 28.7 L17.0 25 L11.4 20 L17.0 15 Z','#71876c','#122018',1.0)
        body+=path('right-outline','M26.4 11.3 L36.1 20 L26.4 28.7 L23 25 L28.6 20 L23 15 Z','#71876c','#122018',1.0)
        body+=path('left-upper','M13.65 12.2 L4.85 20 H10.65 L16.1 15.05 Z','url(#steel)')
        body+=path('left-lower','M4.85 20 L13.65 27.8 L16.1 24.95 L10.65 20 Z','url(#shade)')
        body+=path('right-upper','M26.35 12.2 L35.15 20 H29.35 L23.9 15.05 Z','url(#steel)')
        body+=path('right-lower','M35.15 20 L26.35 27.8 L23.9 24.95 L29.35 20 Z','url(#shade)')
        body+=line('top-edges','M13.65 12.2 L4.85 20 M26.35 12.2 L35.15 20')
    return f'<svg xmlns="{NS}" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV / {key} horizontal resize concept</title><desc>Steel resize artwork, hotspot20,20. Concept only: no native splitter or resize binding is implemented.</desc>'+DEFS+body+'</svg>'


def render(p,n=None):
    target=p.with_name(f'{p.stem}-{n}.png') if n else p.with_suffix('.png')
    command=['rsvg-convert',str(p),'-o',str(target)]
    if n:command+=['-w',str(n),'-h',str(n)]
    subprocess.run(command,check=True)


def uri(p):
    kind='jpeg' if p.suffix=='.jpg' else 'png'
    return f'data:image/{kind};base64,'+b64encode(p.read_bytes()).decode()


TITLES={'R1':'Цельная стрела','R2':'Захват разделителя','R3':'Раздельные клинья'}
report={}
for key in TITLES:
    source=OUT/f'{key.lower()}.svg';source.write_text(draw(key))
    root=ET.parse(source).getroot()
    assert not root.findall(f'.//{{{NS}}}image')
    report[key]={'paths':len(root.findall(f'.//{{{NS}}}path')),'hotspot40':[20,20]}
    for n in (32,40,48,240):
        render(source,n)
        im=Image.open(OUT/f'{key.lower()}-{n}.png')
        assert im.mode=='RGBA' and im.size==(n,n)
        a=im.getchannel('A');box=a.getbbox()
        assert a.getextrema()==(0,255) and box and min(box)>0 and box[2]<n and box[3]<n

parts=[f'<svg xmlns="{NS}" width="1120" height="830"><rect width="1120" height="830" fill="#0c160f"/>']
def text(x,y,s,n=14,c='#dce1d4'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def img(p,x,y,w,h=None):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" href="{uri(p)}"/>')
text(24,36,'Следующий курсор / изменение размера по горизонтали',25)
text(24,65,'Три формы в стальном семействе · тёмный край для контраста',14,'#c7b174')
capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i,(key,title) in enumerate(TITLES.items()):
    x=20+i*365
    rect(x,87,350,259,'#152019');text(x+15,115,key+' · '+title,18)
    img(OUT/f'{key.lower()}-240.png',x+55,108,240)
    text(x+15,329,'Увеличение ×6 · canvas40',12,'#aebba3')
    for row,(label,bg) in enumerate([('Тёмный','#07110a'),('Светлый','#e0e3d6'),('Серо-зелёный','#7d8c7e'),('Карта',None)]):
        y=409+row*87
        if bg:rect(x,y,350,74,bg)
        else:
            parts.append(f'<svg x="{x}" y="{y}" width="350" height="74" viewBox="780 594 350 74">')
            img(capture,0,0,1932,1208);parts.append('</svg>')
        for j,n in enumerate((32,40,48)):
            px=x+38+j*104;img(OUT/f'{key.lower()}-{n}.png',px,y+3,n)
            text(px+2,y+64,str(n)+' px',11,'#283d2c' if row in (1,2) else '#d8dfcc')
        if i==0:text(24,y-7,label,11,'#b7c3ad')
text(24,371,'Реальные PNG 1:1 · 32 / 40 / 48 px в каждой группе',17)
text(24,769,'Сейчас внутренних resize-зон в SV нет. Это дизайн-концепты, не новые возможности интерфейса.',13,'#c7b174')
text(24,798,'Карта — исторический HTML capture. Общий hotspot(20,20). Остальные направления — после выбора формы.',12,'#aebba3')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

# One self-contained browser study. It demonstrates a splitter only in memory;
# it is explicitly not a native-client implementation or evidence of coverage.
cursor_data={key:uri(OUT/f'{key.lower()}-32.png') for key in TITLES}
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / resize cursor prototype</title>
<style>*{box-sizing:border-box}body{margin:0;padding:28px;background:#0d160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{max-width:900px;line-height:1.5}.note{color:#c7b174}.demo{height:430px;display:flex;border:1px solid #6c795f;overflow:hidden;margin-top:24px}.left{background:#253728;padding:24px;flex:0 0 34%;min-width:0}.map{background:#667c61;flex:1;padding:24px;color:#142319}.split{flex:0 0 10px;background:#bdc3a3;border-inline:3px solid #53684d;touch-action:none}.switch{position:fixed;bottom:24px;left:50%;transform:translateX(-50%);display:flex;align-items:center;gap:20px;padding:12px 18px;border-radius:30px;background:#d8ddc9;color:#18291c}button{font:inherit;padding:8px 14px}output{min-width:220px;text-align:center}.state{color:#c7b174;margin-top:18px}</style>
<h1>Прототип горизонтального resize-курсора</h1><p class="note">В реальном клиенте внутренних resize-зон пока нет. Здесь только локальный макет: потяните светлый разделитель мышью.</p><p>← / → переключают R1/R2/R3. Никаких настроек игры этот макет не сохраняет.</p>
<div class="demo"><section class="left">Панель макета<br><br>Ширина меняется только здесь.</section><div class="split" aria-label="Разделитель макета"></div><section class="map">Область карты макета<br><br>Это не подключение к серверу.</section></div><div class="state"></div>
<div class="switch"><button id="prev">←</button><output></output><button id="next">→</button></div>
<script>const CURSORS=__CURSORS__,NAMES=__NAMES__,keys=Object.keys(CURSORS),split=document.querySelector('.split'),box=document.querySelector('.demo'),left=document.querySelector('.left');let variant=new URL(location).searchParams.get('variant')||'R1';if(!keys.includes(variant))variant='R1';let active=false,width=34;function show(){document.querySelector('output').textContent=variant+' · '+NAMES[variant];split.style.cursor='url("'+CURSORS[variant]+'") 16 16, col-resize';document.querySelector('.state').textContent=variant+' · '+(active?'перетаскивание':'ожидание')+' · ширина '+width.toFixed(1)+'%';}function change(d){variant=keys[(keys.indexOf(variant)+d+keys.length)%keys.length];const u=new URL(location);u.searchParams.set('variant',variant);history.replaceState(null,'',u);show();}document.querySelector('#prev').onclick=()=>change(-1);document.querySelector('#next').onclick=()=>change(1);onkeydown=e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();change(e.key==='ArrowLeft'?-1:1);}};split.onpointerdown=e=>{if(e.button!==0)return;active=true;split.setPointerCapture(e.pointerId);show();};split.onpointermove=e=>{if(!active)return;const b=box.getBoundingClientRect();width=Math.min(75,Math.max(20,100*(e.clientX-b.left)/b.width));left.style.flexBasis=width+'%';show();};split.onpointerup=split.onpointercancel=()=>{active=false;show();};split.onlostpointercapture=()=>{active=false;show();};show();</script></html>'''
html=html.replace('__CURSORS__',json.dumps(cursor_data)).replace('__NAMES__',json.dumps(TITLES,ensure_ascii=False))
(OUT/'prototype.html').write_text(html)
print(OUT/'presentation.png')
