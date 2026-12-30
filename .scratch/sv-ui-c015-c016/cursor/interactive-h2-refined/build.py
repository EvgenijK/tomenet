#!/usr/bin/env python3
"""Two stronger H2 intensities; preserve the selected outline and NW apex."""
from pathlib import Path
from copy import deepcopy
from base64 import b64encode
from html import escape
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
NS='{http://www.w3.org/2000/svg}'
ET.register_namespace('',NS[1:-1])
base=ET.parse(OUT.parent/'forged-head-vector/forged-head.svg').getroot()
old=ET.parse(OUT.parent/'interactive-research/h2-bright-metal.svg').getroot()
forms={'default':deepcopy(base),'previous-h2':deepcopy(old),'h2-a-strong':deepcopy(base),'h2-b-maximum':deepcopy(base)}
def get(root,ident):return next(e for e in root.iter() if e.get('id')==ident)
palettes={
 'h2-a-strong':{
  'face':['#fffef3','#e7eee4','#fffef6','#e1eadd','#fff9e5'],
  'upper':['#d8e1d8','#a6b8ac','#c4d0c7','#d7e1d6','#f7f5e9'],
  'lower':['#536d5d','#9aaf98','#d0ddc3','#f6f4dc'],
  'bevel':['#dce8d1','#f9fbe9','#ffffff','#fffef4'],
  'groove':['#f5f7e8','#8b9e87','#afbea3','#f3f6e4']},
 'h2-b-maximum':{
  'face':['#ffffff','#f5f7ef','#ffffff','#f7f8ed','#ffffff'],
  'upper':['#fffef7','#e3e9dd','#ffffff','#f4f6eb','#ffffff'],
  'lower':['#334b3d','#748e75','#bdcfb2','#fffce6'],
  'bevel':['#edf2df','#ffffff','#ffffff','#ffffff'],
  'groove':['#fffff5','#758c72','#9fb396','#f9fbed']}}
outline=get(base,'silhouette').get('d')
for key,colors in palettes.items():
    root=forms[key]
    for ident,values in colors.items():
        for stop,color in zip(get(root,ident),values):stop.set('stop-color',color)
    get(root,'silhouette').set('fill','#14271b')
    get(root,'ridge').set('fill','#ffffff')
    get(root,'top-bevel').set('fill','#fffef2')
    get(root,'lower-bevel').set('fill','#eff5df')
    # All reinforcing strokes are clipped to the original silhouette.
    rim=1.55 if key=='h2-a-strong' else 2.05
    root.append(ET.fromstring(f'<g xmlns="http://www.w3.org/2000/svg" id="contrast-edge" clip-path="url(#steel-clip)"><path d="{outline}" fill="none" stroke="#172a1e" stroke-width="{rim}" stroke-linejoin="round"/></g>'))
    get(root,'groove-edge').set('stroke','#fffff7')
    get(root,'groove-edge').set('stroke-width','.22')
    for e in root.iter(NS+'title'):e.text=f'TomeNET SV interactive H2: {key}'
    for e in root.iter(NS+'desc'):e.text='2026-11-26. Stronger whole-metal hover. Unchanged geometric outline and NW apex. No glow, animation, badge or native integration.'
for key,root in forms.items():
    path=OUT/f'{key}.svg';ET.ElementTree(root).write(path,encoding='unicode')
    for size in (32,40):subprocess.run(['rsvg-convert',str(path),'-w',str(size),'-h',str(size),'-o',str(OUT/f'{key}-{size}.png')],check=True)

def uri(p):return f'data:image/{"jpeg" if p.suffix==".jpg" else "png"};base64,{b64encode(p.read_bytes()).decode()}'
parts=[]
def start(w,h):
    parts.clear();parts.extend([f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',f'<rect width="{w}" height="{h}" fill="#0b130e"/>'])
def txt(x,y,s,size=13,col='#bdc9b9'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{col}">{escape(s)}</text>')
def rect(x,y,w,h,c,stroke='#43513b'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def png(key,size,x,y):
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="{uri(OUT/f"{key}-{size}.png")}"/>')
def hero(key,x,y,w):
    root=forms[key];art=''.join(ET.tostring(e,encoding='unicode') for e in root if e.tag not in (NS+'title',NS+'desc'))
    for ident in sorted([e.get('id') for e in root.iter() if e.get('id')],key=len,reverse=True):
        art=art.replace(f'id="{ident}"',f'id="{key}-{ident}"').replace(f'url(#{ident})',f'url(#{key}-{ident})')
    parts.append(f'<svg x="{x}" y="{y}" width="{w}" height="{w}" viewBox="0 0 40 40">{art}</svg>')
def save(name):
    p=OUT/f'{name}.svg';p.write_text(''.join(parts)+'</svg>');ET.parse(p)
    subprocess.run(['rsvg-convert',str(p),'-o',str(OUT/f'{name}.png')],check=True)
keys=list(forms)
titles=['DEFAULT','ПРЕЖНИЙ H2','H2-A · Выраженный','H2-B · Максимальный']
subtitles=['Выбранная основа','Первая светлая версия','Широкие белые блики','Платиновая светлотная масса']
start(1040,655)
txt(24,42,'TomeNET SV / H2 — заметнее при наведении',28,'#efe9d3')
txt(24,71,'Две степени одного состояния · та же форма, выемка, размер и NW-остриё',14,'#d3b96c')
for i,key in enumerate(keys):
    x=16+i*258
    rect(x,92,246,521,'#111b14')
    txt(x+12,124,titles[i],17,'#f0ead6')
    txt(x+12,149,subtitles[i],11,'#d3b96c')
    hero(key,x+10,170,226)
    for row,c in enumerate(('#030a05','#dfdfd0')):
        y=406+row*83
        rect(x+12,y,222,69,c)
        png(key,32,x+40,y+19);png(key,40,x+141,y+15)
        txt(x+80,y+41,'32',11,'#91a087' if row==0 else '#52624c')
        txt(x+190,y+41,'40',11,'#91a087' if row==0 else '#52624c')
    txt(x+12,590,['Без изменений','Для сравнения','Рекомендован для выбора','Самый сильный переход'][i],11,'#d3b96c')
txt(24,640,'PNG1:1 при100% просмотра. Без glow/анимации. Native cursor и DPI пока не проверены.',12)
save('presentation')

start(1040,780)
txt(24,41,'H2 / одинаковые исторические фрагменты',26,'#efe9d3')
txt(24,68,'32px слева,40px справа. Capture1:1, поверх наложен концепт; это не live SDL.',13,'#d3b96c')
scenes=[('LOGIN · native','docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png',590,355),
        ('CHARACTER · HTML','.scratch/sv-c012/browser-visual/html-character-final.jpg',510,212),
        ('BREE TILES · HTML','.scratch/sv-c012/browser-visual/html-wide-final.jpg',810,610)]
for i,key in enumerate(keys):
    x=16+i*258
    txt(x+8,106,titles[i],16,'#f0ead6')
    for row,(label,file,cx,cy) in enumerate(scenes):
        by=158+row*194
        txt(x+12,by-12,label,12,'#d3b96c')
        p=ROOT/file
        parts.append(f'<svg x="{x+12}" y="{by}" width="210" height="112" viewBox="{cx} {cy} 210 112"><image width="1932" height="1208" href="{uri(p)}"/></svg>')
        png(key,32,x+12+98-3,by+49-2)
        png(key,40,x+12+165-4,by+30-3)
        txt(x+12,by+136,'32 /40 · одинаковые точки острия',10)
txt(24,740,'На tiles точка32px стоит у светлой стены. Контекст не доказывает доступность действия под курсором.',12)
txt(24,762,'Прототип оценивает заметность состояния; реальный hover, hit testing и быстрые переходы не проверены.',12,'#d3b96c')
save('contexts')
for p in OUT.glob('*.svg'):ET.parse(p)
print('Rendered default/previous H2/A/B, transparent32/40 and presentation/contexts.')
