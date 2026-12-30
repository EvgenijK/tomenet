#!/usr/bin/env python3
"""Scratch contrast study. Fixed simple-P1 geometry; SVG effects only.
Run: python .scratch/sv-ui-c015-c016/cursor/pan-p1-contrast/build.py
Requires rsvg-convert and Pillow (inspection only, no bitmap editing).
"""
from pathlib import Path
from base64 import b64encode
import copy
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT=Path(__file__).resolve().parent
BASE=OUT.parent/'pan-p1-vector-simple'
ROOT=OUT.parents[3]
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
def tag(s):return '{'+NS+'}'+s
def render(src,n=None):
    dest=src.with_name(f'{src.stem}-{n}.png') if n else src.with_suffix('.png')
    cmd=['rsvg-convert',str(src),'-o',str(dest)]
    if n:cmd+=['-w',str(n),'-h',str(n)]
    subprocess.run(cmd,check=True)

def silhouette(body,color,width,prefix):
    """Vector union by overpainting identical solids, underneath original art.
    Original transparent finger/thumb gaps stay transparent except for the
    explicitly measured outward stroke. No blur, mask bitmap or tracing.
    """
    tree=copy.deepcopy(body)
    for parent in tree.iter():
        if 'id' in parent.attrib:parent.set('id',prefix+'-'+parent.get('id'))
        for child in list(parent):
            if child.tag in (tag('path'),tag('circle')):
                if child.get('fill')=='none':parent.remove(child);continue
                child.set('fill',color);child.set('stroke',color)
                child.set('stroke-width',str(width))
                child.set('stroke-linejoin','round');child.set('stroke-linecap','round')
    return tree

LIFT={
    '#e9ebdf':'#f2f0e4','#bdc6b7':'#cdd3c2','#8b9b87':'#a8b69b','#60755f':'#768970',
    '#dce1d1':'#ecebdc','#b7c2af':'#cad1bd','#91a18a':'#abba9f','#667b64':'#7a8d71',
    '#d4dcc9':'#e1e4d2','#a7b59d':'#b7c1a9',
}
KEYS=('base','a-dark','b-dual','c-lift-shadow')
for state in ('grab','grabbing'):
    original=ET.parse(BASE/f'p1-{state}.svg').getroot()
    for key in KEYS:
        root=copy.deepcopy(original)
        body=root.find(".//*[@id='gauntlet']")
        root.remove(body)
        if key=='a-dark':
            # 30 source units at .04 => 1.20 px total stroke, ~.60 outside.
            root.append(silhouette(body,'#122018',30,'dark-edge'))
        if key=='b-dual':
            # .84 outer reach; inner dark extends .52, pale band ~.32 px.
            root.append(silhouette(body,'#e5e8d9',42,'light-edge'))
            root.append(silhouette(body,'#142119',26,'dark-edge'))
        if key=='c-lift-shadow':
            # Hard compact cast shadow, not a glow or a broad blurred halo.
            shadow=ET.SubElement(root,tag('g'),{'id':'cast-shadow','transform':'translate(.55 .70)','opacity':'.9'})
            shadow.append(silhouette(body,'#0b170f',10,'shadow'))
            for stop in root.iter(tag('stop')):
                color=stop.get('stop-color')
                if color in LIFT:stop.set('stop-color',LIFT[color])
        root.append(body)
        root.find(tag('title')).text=f'TomeNET SV P1 contrast / {key} / {state}'
        root.find(tag('desc')).text='Contrast prototype only. Original simple-P1 body paths and transform unchanged. Hotspot20,21 on canvas40; four gradients; no blur or bitmap.'
        dst=OUT/f'{key}-{state}.svg'
        ET.ElementTree(root).write(dst,encoding='unicode')
        for n in (32,40,48,120):render(dst,n)

def uri(p):return 'data:image/'+('jpeg' if p.suffix=='.jpg' else 'png')+';base64,'+b64encode(p.read_bytes()).decode()
parts=[f'<svg xmlns="{NS}" width="1120" height="1132"><rect width="1120" height="1132" fill="#101910"/>']
def text(x,y,s,n=13,c='#dce2d3'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}"/>')
def image(p,x,y,n):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(p)}"/>')
text(20,33,'P1 / три способа отделить курсор от фона',25)
text(20,59,'Форма неизменна · одна точка (20,21) · одинаковые фрагменты и положения во всех колонках',13,'#c7b77c')
names=[('BASE','Текущий упрощённый SVG'),('A · тёмный край','Без изменения металла'),('B · два края','Светлый снаружи, тёмный внутри'),('C · свет + тень','Светлее металл; жёсткая тень')]
for i,(key,(title,sub)) in enumerate(zip(KEYS,names)):
    x=100+i*252;rect(x,79,244,203,'#1b291e');text(x+9,104,title,16);text(x+9,125,sub,10,'#b7c3ab')
    image(OUT/f'{key}-grab-120.png',x+4,133,120);image(OUT/f'{key}-grabbing-120.png',x+120,133,120)
    text(x+10,270,'Увеличение ×3; реальные размеры ниже',10,'#b7c3ab')
text(20,309,'Основное сравнение: PNG строго 1:1 при просмотре листа в 100%',17)
text(20,333,'В каждой ячейке: верхний ряд grab, нижний grabbing. Слева направо 32 / 40 / 48 px.',12,'#b7c3ab')
capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
backgrounds=[('Тёмный UI','#07110a'),('Светлый','#e1e3d7'),('Зелёный','#64765c'),('Серый','#8a9086'),('Карта',None)]
for row,(label,bg) in enumerate(backgrounds):
    y=355+row*140
    text(14,y+30,label,12,'#c2ccb9')
    text(14,y+55,'grab ↑',10,'#a3b39a');text(14,y+76,'grabbing ↓',10,'#a3b39a')
    for col,key in enumerate(KEYS):
        x=100+col*252
        if bg:rect(x,y,244,126,bg)
        else:
            # Repeated exact historical crop. No variation of background,
            # cursor positions or anchor placement between treatments.
            parts.append(f'<svg x="{x}" y="{y}" width="244" height="126" viewBox="782 594 244 126"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
        for r,state in enumerate(('grab','grabbing')):
            for j,n in enumerate((32,40,48)):
                hx,hy={32:(16,17),40:(20,21),48:(24,25)}[n]
                image(OUT/f'{key}-{state}-{n}.png',x+40+j*81-hx,y+28+r*57-hy,n)
        if row==0:
            for j,n in enumerate((32,40,48)):text(x+26+j*81,y+122,str(n)+' px',10,'#b7c3ab')
text(20,1080,'Карта: исторический HTML capture с наложением. Цветные поля — диагностические поверхности.',12,'#b7c3ab')
text(20,1103,'Край и тень немного расширяют alpha-след; корпус, поза, масштаб и hotspot одинаковы.',12,'#b7c3ab')
text(20,1124,'Варианты для выбора, не native/DPI проверка. Размытое свечение, фактура и новые детали не добавлены.',11,'#c7b77c')
(OUT/'comparison.svg').write_text(''.join(parts)+'</svg>');render(OUT/'comparison.svg')

# Read-only diagnostics. Do not infer aesthetic quality from bounding boxes.
report={'hotspot_40':[20,21],'geometry_unchanged':True,'assets':{}}
for state in ('grab','grabbing'):
    base=ET.parse(BASE/f'p1-{state}.svg').getroot().find(".//*[@id='gauntlet']")
    for key in KEYS:
        src=OUT/f'{key}-{state}.svg';root=ET.parse(src).getroot()
        body=root.find(".//*[@id='gauntlet']")
        assert ET.tostring(body)==ET.tostring(base)
        assert len(list(root.iter(tag('linearGradient'))))==4
        assert not list(root.iter(tag('image')))
        ids=[e.get('id') for e in root.iter() if e.get('id')]
        assert len(ids)==len(set(ids))
        entry={}
        for n in (32,40,48):
            im=Image.open(OUT/f'{key}-{state}-{n}.png')
            assert im.size==(n,n) and im.mode=='RGBA'
            alpha=im.getchannel('A');bounds=alpha.getbbox()
            assert alpha.getextrema()==(0,255)
            assert 0<bounds[0] and 0<bounds[1] and bounds[2]<n and bounds[3]<n
            entry[n]={'alpha_bounds':bounds,'alpha_area':round(sum(alpha.tobytes())/255,2)}
        report['assets'][f'{key}-{state}']=entry
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(OUT/'comparison.png')
