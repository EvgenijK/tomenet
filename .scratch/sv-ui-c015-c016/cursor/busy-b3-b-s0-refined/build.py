#!/usr/bin/env python3
"""Refine selected B3 B+S0: fixed steel, dark backing, bevelled amber inlay.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-b3-b-s0-refined/build.py
"""
from base64 import b64encode
from copy import deepcopy
import json
from math import cos, sin, pi
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
SOURCE=OUT.parent/'busy-b3-b-s0'
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
COUNT,MS=48,40
SIZES=(32,40,48,64,200)
BASE=ET.parse(SOURCE/'b3-b-s0.svg').getroot()
frames={n:[] for n in SIZES}
bounds_seen={n:set() for n in SIZES}
folder=OUT/'frames';folder.mkdir(parents=True,exist_ok=True)

def add(parent,tag,**attrs):
    return ET.SubElement(parent,f'{{{NS}}}{tag}',{k.replace('_','-'):str(v) for k,v in attrs.items()})
def path(parent,pid,d,**attrs):return add(parent,'path',id=pid,d=d,**attrs)
def gradient(defs,gid,stops):
    g=add(defs,'linearGradient',id=gid,gradientUnits='userSpaceOnUse',
          x1='22',y1='20',x2='34',y2='36')
    for offset,color in stops:add(g,'stop',offset=offset,stop_color=color)
def annulus(outer,inner,cx=28,cy=28):
    def circle(r):return f'M{cx-r} {cy} a{r} {r} 0 1 0 {2*r} 0 a{r} {r} 0 1 0 {-2*r} 0 Z'
    return circle(outer)+' '+circle(inner)
def point(r,angle):
    a=angle*pi/180
    return 28+r*cos(a),28+r*sin(a)
def rounded_sector(radius,width,start,span):
    """Exact round-ended annular sector, without an extra bright head dot."""
    ro,ri=radius+width/2,radius-width/2
    a,b,c,d=point(ro,start),point(ro,start+span),point(ri,start+span),point(ri,start)
    f=lambda p:f'{p[0]:.6f} {p[1]:.6f}'
    return (f'M{f(a)} A{ro} {ro} 0 0 1 {f(b)} '
            f'A{width/2} {width/2} 0 0 1 {f(c)} '
            f'A{ri} {ri} 0 0 0 {f(d)} '
            f'A{width/2} {width/2} 0 0 1 {f(a)} Z')

report={'selection':'B3 B+S0; refined artwork awaiting visual review',
        'hotspot40':[4,3],'frames':COUNT,'frame_ms':MS,'loop_ms':COUNT*MS,
        'arrow_S0_unchanged':True,'ring_centre':[28,28],'ring_centreline_radius':6.55,
        'marker_span_degrees':65,'native':'not integrated','pngs':{}}

def make_frame(index):
    svg=deepcopy(BASE)
    svg.find(f'{{{NS}}}title').text=f'TomeNET SV / refined busy B3 B+S0 / frame {index:02d}'
    svg.find(f'{{{NS}}}desc').text='Selected B+S0 refinement. Original neutral arrow and hotspot retained. Bevelled steel ring, dark backing, continuous amber inlay. Artwork only.'
    defs=svg.find(f'{{{NS}}}defs')
    for child in list(defs):
        if child.attrib.get('id') in ('steel-clip','ring-steel','ring-amber','active-amber'):defs.remove(child)
    gradient(defs,'backing',[(0,'#243125'),('.5','#17241b'),(1,'#101d15')])
    gradient(defs,'backing-rim',[(0,'#7b8871'),('.45','#4e6049'),(1,'#273e2c')])
    gradient(defs,'outer-bevel',[(0,'#f0edda'),('.32','#c7d0b8'),('.75','#7d9073'),(1,'#a7b89a')])
    gradient(defs,'ring-face',[(0,'#d5dac5'),('.35','#bac5ac'),('.7','#9fad91'),(1,'#bdc9ac')])
    gradient(defs,'inner-bevel',[(0,'#50674b'),('.55','#7a8d6e'),(1,'#c1cbb0')])
    gradient(defs,'amber-bevel',[(0,'#ffe4ac'),('.34','#e4bc76'),('.7','#be853c'),(1,'#8a582b')])
    gradient(defs,'amber-face',[(0,'#f8d899'),('.35','#e6b865'),('.75','#d1a04c'),(1,'#ba8336')])
    svg.remove(svg.find(f'{{{NS}}}g[@id="busy-ring"]'))
    ring=add(svg,'g',id='busy-ring')
    # Same compact B badge, opaque backing; the edge is a narrow machined lip.
    add(ring,'circle',id='backing-body',cx='28',cy='28',r='8.6',fill='url(#backing)',stroke='#0c170f',stroke_width='.65')
    path(ring,'backing-lip',annulus(8.27,7.99),fill='url(#backing-rim)',fill_rule='evenodd')
    # Concentric paths describe actual surfaces, rather than several fat strokes.
    path(ring,'ring-keyline',annulus(7.86,5.22),fill='#0e1b12',fill_rule='evenodd')
    path(ring,'ring-outer-bevel',annulus(7.55,5.55),fill='url(#outer-bevel)',fill_rule='evenodd')
    path(ring,'ring-inner-bevel',annulus(6.03,5.55),fill='url(#inner-bevel)',fill_rule='evenodd')
    path(ring,'ring-front',annulus(7.18,6.03),fill='url(#ring-face)',fill_rule='evenodd')
    angle=-90+index/COUNT*360
    # Constant sector shape; only the angle changes. Fixed world lighting.
    path(ring,'marker-keyline',rounded_sector(6.55,2.85,angle,65),fill='#172016')
    path(ring,'marker-bevel',rounded_sector(6.55,2.35,angle,65),fill='url(#amber-bevel)')
    path(ring,'marker-front',rounded_sector(6.55,1.67,angle+2.3,60.4),fill='url(#amber-face)')
    return svg

for index in range(COUNT):
    svg=make_frame(index)
    assert ET.tostring(svg.find(f'{{{NS}}}g[@id="steel-head"]'))==ET.tostring(BASE.find(f'{{{NS}}}g[@id="steel-head"]'))
    ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
    assert len(ids)==len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
    for e in svg.iter():
        for value in e.attrib.values():
            if value.startswith('url(#'):assert value[5:-1] in ids
    source=folder/f'frame-{index:02d}.svg'
    ET.ElementTree(svg).write(source,encoding='utf-8',xml_declaration=True)
    if index==0:ET.ElementTree(svg).write(OUT/'b3-b-s0-refined.svg',encoding='utf-8',xml_declaration=True)
    for n in SIZES:
        target=folder/f'frame-{index:02d}-{n}.png'
        subprocess.run(['rsvg-convert',str(source),'-w',str(n),'-h',str(n),'-o',str(target)],check=True)
        im=Image.open(target).convert('RGBA');alpha=im.getchannel('A');box=alpha.getbbox()
        assert im.size==(n,n) and box and 0<box[0] and 0<box[1] and box[2]<n and box[3]<n
        assert alpha.getpixel((round(.7*n),round(.7*n)))==255
        bounds_seen[n].add(box)
        frames[n].append(im)
        report['pngs'][n]={'hotspot':[round(.1*n),round(.075*n)],'bounds':box,'all_frames_have_margin':True}
        if index==0:im.save(OUT/f'b3-b-s0-refined-{n}.png')
for n in SIZES:
    assert len(bounds_seen[n])==1
    report['pngs'][n]['constant_alpha_bounds']=True
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def label(draw,xy,s,n=14,c='#dce1d4'):draw.text(xy,s,font=ImageFont.truetype(FONT,n),fill=c)
def save_gif(images,target):
    samples=[]
    for im in images:
        small=im.copy();small.thumbnail((360,360),Image.Resampling.NEAREST);samples.append(small.convert('RGB'))
    atlas=Image.new('RGB',(max(im.width for im in samples),sum(im.height for im in samples)));y=0
    for im in samples:atlas.paste(im,(0,y));y+=im.height
    palette=atlas.quantize(colors=256)
    indexed=[im.convert('RGB').quantize(palette=palette,dither=Image.Dither.NONE) for im in images]
    indexed[0].save(target,save_all=True,append_images=indexed[1:],duration=MS,loop=0,disposal=2,optimize=False)
    gif=Image.open(target);assert gif.n_frames==COUNT and gif.info['duration']==MS

capture=Image.open(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg').convert('RGB')
sheets=[]
for index in range(COUNT):
    sheet=Image.new('RGB',(1120,900),'#0c160f');draw=ImageDraw.Draw(sheet)
    label(draw,(24,16),'B3 B + S0 / доведённая версия',27)
    label(draw,(24,55),'Нейтральная сталь · тёмная подложка · цельная янтарная вставка',15,'#c7b174')
    for col in range(2):
        x=20+550*col
        draw.rectangle((x,90,x+529,335),fill='#152019',outline='#384936')
        label(draw,(x+16,104),'Выбранный прототип' if col==0 else 'Доведённый B + S0',20,'#e8c687')
        old_index=index//2
        hero=Image.open(SOURCE/'frames'/f'frame-{old_index:02d}-200.png').convert('RGBA') if col==0 else frames[200][index]
        sheet.paste(hero,(x+165,132),hero)
        label(draw,(x+16,352),'PNG1:1 · 32 / 40 / 48 px',15,'#c7b174')
        for row,bg in enumerate(('#07110a','#e0e3d6','#698065',None)):
            y=385+row*93
            if bg:draw.rectangle((x,y,x+529,y+80),fill=bg,outline='#384936')
            else:sheet.paste(capture.crop((780,594,1310,675)),(x,y))
            for j,n in enumerate((32,40,48)):
                px=x+65+j*170
                im=Image.open(SOURCE/'frames'/f'frame-{old_index:02d}-{n}.png').convert('RGBA') if col==0 else frames[n][index]
                sheet.paste(im,(px,y+4),im)
                label(draw,(px,y+60),str(n)+' px',11,'#283d2c' if row==1 else '#dce1d4')
    label(draw,(24,789),'Точная концентрическая геометрия, узкие фаски и цельная метка без отдельной точки.',15)
    label(draw,(24,820),'Стрелка S0, диаметр кольца, точка действия и скорость оборота сохранены.',15)
    label(draw,(24,863),'48кадров × 40ms = 1.92s · hotspot(4,3) · историческая карта · native не подключён',12,'#aebba3')
    sheets.append(sheet)
sheets[0].save(OUT/'presentation.png');save_gif(sheets,OUT/'presentation.gif')
for n in (40,200):
    sequence=[]
    for im in frames[n]:
        bg=Image.new('RGB',(n,n),'#152019');bg.paste(im,(0,0),im);sequence.append(bg)
    save_gif(sequence,OUT/f'cursor-{n}.gif')

# Single-file preview uses existing frame PNGs as data URLs and never opens a window.
def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
data={'cursor':[uri(folder/f'frame-{i:02d}-32.png') for i in range(COUNT)],
      'hero':[uri(folder/f'frame-{i:02d}-200.png') for i in range(COUNT)]}
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / refined B3 B+S0</title><style>body{margin:0;padding:28px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:26px}.samples{display:flex;gap:16px}.sample{flex:1;height:230px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}p{line-height:1.5;color:#c7b174}img{width:200px;height:200px}</style><h1>B3 B + S0 / доведённая версия</h1><p>Наведите мышь на фоны. Только визуальный preview: PNG-кадры меняются через JavaScript; клиент и игровой ввод не меняются.</p><div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><img alt="Курсор крупно"><p class="state"></p><script>const data=__DATA__;let f=0;[...data.cursor,...data.hero].forEach(src=>{const im=new Image();im.src=src;});function show(){document.querySelector('img').src=data.hero[f];document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+data.cursor[f]+'") 3 2,wait');document.querySelector('.state').textContent='B+S0 · 32px · hotspot(3,2) · кадр '+(f+1)+'/48 · цикл1.92s';}setInterval(()=>{f=(f+1)%48;show();},40);show();</script></html>'''
(OUT/'prototype.html').write_text(html.replace('__DATA__',json.dumps(data)))
print(OUT/'presentation.gif')
