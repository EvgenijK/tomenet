#!/usr/bin/env python3
"""Refined R1 master -> four directions and a before/after presentation.
Run: python3 .scratch/sv-ui-c015-c016/cursor/resize-r1-refined/build.py
"""
from pathlib import Path
from base64 import b64encode
from copy import deepcopy
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
VARIANTS=[('ew',0,'Горизонтальный'),('ns',90,'Вертикальный'),
          ('nwse',45,'Диагональ ↖↘'),('nesw',-45,'Диагональ ↗↙')]


def render(p,n=None):
    target=p.with_name(f'{p.stem}-{n}.png') if n else p.with_suffix('.png')
    args=['rsvg-convert',str(p),'-o',str(target)]
    if n:args+=['-w',str(n),'-h',str(n)]
    subprocess.run(args,check=True)


def uri(p):
    mime='jpeg' if p.suffix=='.jpg' else 'png'
    return f'data:image/{mime};base64,'+b64encode(p.read_bytes()).decode()


original=ET.parse(OUT/'r1-master.svg').getroot()
report={'hotspot40':[20,20],'assets':{}}
for key,angle,title in VARIANTS:
    svg=ET.Element(f'{{{NS}}}svg',width='40',height='40',viewBox='0 0 40 40')
    ET.SubElement(svg,f'{{{NS}}}title').text=f'TomeNET SV / refined R1 resize {key}'
    ET.SubElement(svg,f'{{{NS}}}desc').text=(f'Refined selected R1, rotation {angle} about '
        'hotspot20,20. Smooth shoulders, continuous steel planes, narrow bevels. '
        'Artwork only; native resize bindings are not implemented.')
    svg.append(deepcopy(original.find(f'{{{NS}}}defs')))
    group=ET.SubElement(svg,f'{{{NS}}}g',id='r1-steel-arrow',transform=f'rotate({angle} 20 20)')
    for child in original:
        if child.tag==f'{{{NS}}}path':group.append(deepcopy(child))
    p=OUT/f'r1-{key}.svg'
    ET.ElementTree(svg).write(p,encoding='utf-8',xml_declaration=True)
    assert not svg.findall(f'.//{{{NS}}}image')
    ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
    assert len(ids)==len(set(ids))
    report['assets'][key]={'rotation':angle,'paths':len(group),'pngs':{}}
    for n in (32,40,48,64,200):
        render(p,n)
        im=Image.open(OUT/f'r1-{key}-{n}.png')
        assert im.size==(n,n) and im.mode=='RGBA'
        alpha=im.getchannel('A');bounds=alpha.getbbox()
        assert alpha.getextrema()==(0,255)
        assert bounds and 0<bounds[0] and 0<bounds[1] and bounds[2]<n and bounds[3]<n
        report['assets'][key]['pngs'][n]={'hotspot':[n//2,n//2],'bounds':bounds}
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

parts=[f'<svg xmlns="{NS}" width="1200" height="940"><rect width="1200" height="940" fill="#0c160f"/>']
def text(x,y,s,n=14,c='#dce1d4'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def img(p,x,y,w,h=None):
    parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" href="{uri(p)}"/>')
text(24,36,'R1 / доведённая стальная стрела изменения размера',25)
text(24,65,'Плавные плечи · непрерывные плоскости · узкие фаски · общий hotspot(20,20)',14,'#c7b174')
capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i,(key,angle,title) in enumerate(VARIANTS):
    x=20+295*i
    rect(x,86,280,260,'#152019');text(x+14,114,title,18)
    img(OUT/f'r1-{key}-200.png',x+40,122,200)
    text(x+14,331,f'{key.upper()} · {angle}° · увеличение ×5',12,'#aebba3')
    for row,(label,bg) in enumerate([('Тёмный','#07110a'),('Светлый','#e0e3d6'),('Карта',None)]):
        y=409+row*103
        if bg:rect(x,y,280,86,bg)
        else:
            parts.append(f'<svg x="{x}" y="{y}" width="280" height="86" viewBox="780 594 280 86">')
            img(capture,0,0,1932,1208);parts.append('</svg>')
        for j,n in enumerate((32,40,48)):
            px=x+22+j*82;img(OUT/f'r1-{key}-{n}.png',px,y+4,n)
            text(px+1,y+72,f'{n} px',11,'#283d2c' if row==1 else '#d8dfcc')
        if i==0:text(24,y-8,label,11,'#b7c3ad')
text(24,376,'PNG 1:1 · 32 / 40 / 48 px в каждой группе',18)
rect(20,735,1165,126,'#152019');text(35,760,'До → после · реальный размер 40 px, одинаковый масштаб',16,'#c7b174')
for i,(key,angle,title) in enumerate(VARIANTS):
    x=20+295*i
    img(OUT.parent/f'resize-r1-selected/r1-{key}-40.png',x+55,785,40)
    text(x+126,811,'→',21)
    img(OUT/f'r1-{key}-40.png',x+172,785,40)
    text(x+119,848,key.upper(),11,'#b7c3ad')
text(24,899,'Сохранены форма R1, габариты и точка действия. Остальные направления — повороты одного мастера.',13,'#c7b174')
text(24,925,'SVG/PNG · без фактуры и встроенного растра · карта историческая · native resize-зоны не добавлены',12,'#aebba3')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
print(OUT/'presentation.png')
