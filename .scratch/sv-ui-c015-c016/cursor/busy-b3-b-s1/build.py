#!/usr/bin/env python3
"""Combine ring A or B with arrow S0 or S1, no redesign.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-b3-b-s1/build.py
For A: append --ring A; output goes to ../busy-b3-a-s1/.
For neutral steel: append --color S0.
"""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

OUT=Path(__file__).resolve().parent
parser=argparse.ArgumentParser()
parser.add_argument('--ring',choices=('A','B'),default='B')
parser.add_argument('--color',choices=('S0','S1'),default='S1')
args=parser.parse_args()
RING,COLOR=args.ring,args.color
OUT=OUT.parent/f'busy-b3-{RING.lower()}-{COLOR.lower()}'
OUT.mkdir(parents=True,exist_ok=True)
ROOT=OUT.parents[3]
SOURCE=OUT.parent/'busy-b3-visibility'
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
COUNT,MS=24,80
SIZES=(32,40,48,64,200)
frames={n:[] for n in SIZES}
folder=OUT/'frames';folder.mkdir(parents=True,exist_ok=True)
report={'combination':f'{RING} ring + {COLOR} arrow','hotspot40':[4,3],
        'frames':COUNT,'frame_ms':MS,f'ring_{RING}_unchanged':True,f'arrow_{COLOR}_unchanged':True,'pngs':{}}
for index in range(COUNT):
    svg=ET.parse(SOURCE/RING.lower()/f'frame-{index:02d}.svg').getroot()
    arrow=ET.parse(SOURCE/('blue' if COLOR=='S1' else 'a')/f'frame-{index:02d}.svg').getroot()
    ring_before=ET.tostring(svg.find(f'{{{NS}}}g[@id="busy-ring"]'))
    defs=svg.find(f'{{{NS}}}defs');arrow_defs=arrow.find(f'{{{NS}}}defs')
    for gid in ('face','upper','lower','bevel','groove'):
        old=defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]')
        defs.remove(old);defs.append(deepcopy(arrow_defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]')))
    head=svg.find(f'{{{NS}}}g[@id="steel-head"]');position=list(svg).index(head)
    svg.remove(head);svg.insert(position,deepcopy(arrow.find(f'{{{NS}}}g[@id="steel-head"]')))
    svg.find(f'{{{NS}}}title').text=f'TomeNET SV / B3 {RING} + {COLOR} / frame {index:02d}'
    svg.find(f'{{{NS}}}desc').text=f'Preview combination: exact ring {RING} and {COLOR} arrow. Hotspot(4,3); native not integrated.'
    assert ET.tostring(svg.find(f'{{{NS}}}g[@id="busy-ring"]'))==ring_before
    assert ET.tostring(svg.find(f'{{{NS}}}g[@id="steel-head"]'))==ET.tostring(arrow.find(f'{{{NS}}}g[@id="steel-head"]'))
    ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
    assert len(ids)==len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
    for e in svg.iter():
        for value in e.attrib.values():
            if value.startswith('url(#'):assert value[5:-1] in ids
    source=folder/f'frame-{index:02d}.svg'
    ET.ElementTree(svg).write(source,encoding='utf-8',xml_declaration=True)
    if index==0:ET.ElementTree(svg).write(OUT/f'b3-{RING.lower()}-{COLOR.lower()}.svg',encoding='utf-8',xml_declaration=True)
    for n in SIZES:
        target=folder/f'frame-{index:02d}-{n}.png'
        subprocess.run(['rsvg-convert',str(source),'-w',str(n),'-h',str(n),'-o',str(target)],check=True)
        im=Image.open(target).convert('RGBA');alpha=im.getchannel('A');box=alpha.getbbox()
        assert im.size==(n,n) and box and 0<box[0] and 0<box[1] and box[2]<n and box[3]<n
        assert alpha.getpixel((round(n*.7),round(n*.7)))==(255 if RING=='B' else 0)
        frames[n].append(im)
        report['pngs'][n]={'hotspot':[round(n*.1),round(n*.075)],'all_frames_have_margin':True}
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def label(draw,xy,s,n=14,c='#dce1d4'):draw.text(xy,s,font=ImageFont.truetype(FONT,n),fill=c)
capture=Image.open(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg').convert('RGB')
sheets=[]
for index in range(COUNT):
    sheet=Image.new('RGB',(720,850),'#0c160f');draw=ImageDraw.Draw(sheet)
    label(draw,(24,17),f'B3 / кольцо {RING} + стрелка {COLOR}',27)
    label(draw,(24,58),('Тёмная подложка' if RING=='B' else 'Увеличенное кольцо')+(' · синяя сталь' if COLOR=='S1' else ' · нейтральная сталь')+' · янтарная метка',14,'#c7b174')
    draw.rectangle((22,94,697,327),fill='#152019',outline='#384936')
    sheet.paste(frames[200][index],(260,108),frames[200][index])
    label(draw,(24,344),'Реальный размер: 32 / 40 / 48 px',16,'#e8c687')
    for row,bg in enumerate(('#07110a','#e0e3d6','#698065',None)):
        y=377+row*94
        if bg:draw.rectangle((22,y,697,y+80),fill=bg,outline='#384936')
        else:sheet.paste(capture.crop((780,594,1456,675)),(22,y))
        for j,n in enumerate((32,40,48)):
            x=125+j*210
            sheet.paste(frames[n][index],(x,y+4),frames[n][index])
            label(draw,(x,y+60),str(n)+' px',11,'#283d2c' if row==1 else '#dce1d4')
    label(draw,(24,782),'Кольцо и цвет объединены без изменения формы или скорости.',14)
    label(draw,(24,818),'Hotspot(4,3) · цикл1.92s · карта историческая · native не подключён',12,'#aebba3')
    sheets.append(sheet)
sheets[0].save(OUT/'presentation.png')
samples=[]
for im in sheets:
    sample=im.copy();sample.thumbnail((360,425),Image.Resampling.NEAREST);samples.append(sample)
atlas=Image.new('RGB',(360,sum(im.height for im in samples)));y=0
for im in samples:atlas.paste(im,(0,y));y+=im.height
palette=atlas.quantize(colors=256)
indexed=[im.quantize(palette=palette,dither=Image.Dither.NONE) for im in sheets]
indexed[0].save(OUT/'presentation.gif',save_all=True,append_images=indexed[1:],duration=MS,loop=0,disposal=2,optimize=False)
gif=Image.open(OUT/'presentation.gif');assert gif.n_frames==COUNT and gif.info['duration']==MS
print(OUT/'presentation.gif')
