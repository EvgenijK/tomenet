#!/usr/bin/env python3
"""Selected V3: metallic amber sector, preserving its silhouette and visibility.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-b3-v3-metal/build.py
"""
from base64 import b64encode
from pathlib import Path
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image,ImageDraw,ImageFont

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
SOURCE=OUT.parent/'busy-b3-marker-visibility/v3'
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
COUNT,MS=48,40
SIZES=(32,40,48,64,200)
folder=OUT/'frames';folder.mkdir(parents=True,exist_ok=True)
frames={n:[] for n in SIZES};bounds={n:set() for n in SIZES}

def add(parent,tag,**attrs):
    return ET.SubElement(parent,f'{{{NS}}}{tag}',{k.replace('_','-'):str(v) for k,v in attrs.items()})
def gradient(defs,gid,stops):
    previous=defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]')
    if previous is not None:defs.remove(previous)
    g=add(defs,'linearGradient',id=gid,gradientUnits='userSpaceOnUse',x1='22',y1='20',x2='34',y2='36')
    for off,color in stops:add(g,'stop',offset=off,stop_color=color)
def annulus(ro,ri):
    def circle(r):return f'M{28-r} 28 a{r} {r} 0 1 0 {2*r} 0 a{r} {r} 0 1 0 {-2*r} 0 Z'
    return circle(ro)+' '+circle(ri)

report={'selection':'V3 direction selected; metallic treatment awaiting review',
        'hotspot40':[4,3],'frames':COUNT,'frame_ms':MS,'loop_ms':COUNT*MS,
        'sector_silhouette_unchanged':True,'arrow_track_backing_unchanged':True,'native':'not integrated','pngs':{}}
for index in range(COUNT):
    original=ET.parse(SOURCE/f'frame-{index:02d}.svg').getroot()
    svg=ET.parse(SOURCE/f'frame-{index:02d}.svg').getroot()
    svg.find(f'{{{NS}}}title').text=f'TomeNET SV / V3 metallic amber sector / frame {index:02d}'
    svg.find(f'{{{NS}}}desc').text='Selected V3, same sector silhouette and timing. Two metal planes, a narrow ridge and bevelled ends. No glow. Artwork only.'
    defs=svg.find(f'{{{NS}}}defs')
    gradient(defs,'amber-bevel',[(0,'#fff1c8'),('.26','#f0d08b'),('.5','#c99d4e'),('.72','#f3ce80'),(1,'#d1a24d')])
    gradient(defs,'metal-outer-plane',[(0,'#fff0c0'),('.3','#f5d58f'),('.58','#dfb862'),('.76','#f3d18b'),(1,'#e5bb65')])
    gradient(defs,'metal-inner-plane',[(0,'#eed18a'),('.3','#d5ae62'),('.6','#c49c50'),('.78','#e8c67c'),(1,'#d8b265')])
    gradient(defs,'metal-ridge',[(0,'#fff5d3'),('.45','#fff0bc'),(1,'#ffe0a0')])
    old_gradient=defs.find(f'{{{NS}}}linearGradient[@id="amber-face"]')
    defs.remove(old_gradient)
    ring=svg.find(f'{{{NS}}}g[@id="busy-ring"]')
    old_front=ring.find(f'{{{NS}}}path[@id="marker-front"]')
    face_d=old_front.attrib['d'];ring.remove(old_front)
    clip=add(defs,'clipPath',id='marker-front-clip')
    add(clip,'path',d=face_d)
    # The clipped planes have one sharp, narrow ridge and share the old cap outline.
    front=add(ring,'g',id='marker-front',clip_path='url(#marker-front-clip)')
    add(front,'circle',id='marker-inner-plane',cx='28',cy='28',r='7.6',fill='url(#metal-inner-plane)')
    add(front,'path',id='marker-outer-plane',d=annulus(7.6,6.62),fill='url(#metal-outer-plane)',fill_rule='evenodd')
    add(front,'path',id='marker-ridge',d=annulus(6.72,6.56),fill='url(#metal-ridge)',fill_rule='evenodd')
    for pid in ('steel-head','backing-body','backing-lip','ring-keyline','ring-outer-bevel','ring-inner-bevel','ring-front','marker-keyline','marker-bevel'):
        assert ET.tostring(svg.find(f'.//*[@id="{pid}"]'))==ET.tostring(original.find(f'.//*[@id="{pid}"]'))
    for gid in ('face','upper','lower','bevel','groove','backing','backing-rim','outer-bevel','ring-face','inner-bevel'):
        assert ET.tostring(defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]'))==ET.tostring(original.find(f'{{{NS}}}defs/{{{NS}}}linearGradient[@id="{gid}"]'))
    ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
    assert len(ids)==len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
    for e in svg.iter():
        for value in e.attrib.values():
            if value.startswith('url(#'):assert value[5:-1] in ids
    source=folder/f'frame-{index:02d}.svg'
    ET.ElementTree(svg).write(source,encoding='utf-8',xml_declaration=True)
    if index==0:ET.ElementTree(svg).write(OUT/'v3-metal.svg',encoding='utf-8',xml_declaration=True)
    for n in SIZES:
        target=folder/f'frame-{index:02d}-{n}.png'
        subprocess.run(['rsvg-convert',str(source),'-w',str(n),'-h',str(n),'-o',str(target)],check=True)
        im=Image.open(target).convert('RGBA');alpha=im.getchannel('A');box=alpha.getbbox()
        assert im.size==(n,n) and box and 0<box[0] and 0<box[1] and box[2]<n and box[3]<n
        assert alpha.getpixel((round(.7*n),round(.7*n)))==255
        frames[n].append(im);bounds[n].add(box)
        report['pngs'][n]={'hotspot':[round(.1*n),round(.075*n)],'all_frames_have_margin':True}
        if index==0:im.save(OUT/f'v3-metal-{n}.png')
for n in SIZES:
    assert len(bounds[n])==1
    report['pngs'][n]['constant_bounds']=True
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def text(draw,xy,s,n=14,c='#dce1d4'):draw.text(xy,s,font=ImageFont.truetype(FONT,n),fill=c)
def save_gif(images,target):
    samples=[]
    for im in images:
        small=im.copy();small.thumbnail((400,400),Image.Resampling.NEAREST);samples.append(small.convert('RGB'))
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
    text(draw,(24,16),'V3 / металлическая вращающаяся часть',27)
    text(draw,(24,55),'Янтарный металл · чёткие плоскости и фаски · прежняя тёмная дорожка',15,'#c7b174')
    for col in range(2):
        x=20+550*col
        draw.rectangle((x,90,x+529,335),fill='#152019',outline='#384936')
        text(draw,(x+16,104),'V3 / было' if col==0 else 'V3 / металлическая версия',20,'#e8c687')
        # Old hero160 is rendered afresh at200, to compare vector artwork at equal size.
        if col==0:
            p=folder/f'before-{index:02d}-200.png'
            subprocess.run(['rsvg-convert',str(SOURCE/f'frame-{index:02d}.svg'),'-w','200','-h','200','-o',str(p)],check=True)
            hero=Image.open(p).convert('RGBA')
        else:hero=frames[200][index]
        sheet.paste(hero,(x+165,132),hero)
        text(draw,(x+16,352),'PNG1:1 · 32 / 40 / 48 px',15,'#c7b174')
        for row,bg in enumerate(('#07110a','#e0e3d6','#698065',None)):
            y=385+row*93
            if bg:draw.rectangle((x,y,x+529,y+80),fill=bg,outline='#384936')
            else:sheet.paste(capture.crop((780,594,1310,675)),(x,y))
            for j,n in enumerate((32,40,48)):
                px=x+65+j*170
                im=Image.open(SOURCE/f'frame-{index:02d}-{n}.png').convert('RGBA') if col==0 else frames[n][index]
                sheet.paste(im,(px,y+4),im);text(draw,(px,y+60),str(n)+' px',11,'#283d2c' if row==1 else '#dce1d4')
    text(draw,(24,789),'Две металлические плоскости, тонкое ребро света и обработанные торцы вместо плоской заливки.',14)
    text(draw,(24,820),'Размер и силуэт V3, стрелка S0, подложка B и скорость вращения сохранены.',15)
    text(draw,(24,863),'48кадров × 40ms · цикл1.92s · hotspot(4,3) · историческая карта · native не подключён',12,'#aebba3')
    sheets.append(sheet)
sheets[0].save(OUT/'presentation.png');save_gif(sheets,OUT/'presentation.gif')
for n in (40,200):
    sequence=[]
    for im in frames[n]:
        bg=Image.new('RGB',(n,n),'#152019');bg.paste(im,(0,0),im);sequence.append(bg)
    save_gif(sequence,OUT/f'cursor-{n}.gif')

def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
data={'cursor':[uri(folder/f'frame-{i:02d}-32.png') for i in range(COUNT)],'hero':[uri(folder/f'frame-{i:02d}-200.png') for i in range(COUNT)]}
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / V3 metal</title><style>body{margin:0;padding:28px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{line-height:1.5;color:#c7b174}.samples{display:flex;gap:16px}.sample{flex:1;height:220px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}img{width:200px;height:200px}</style><h1>V3 / металлическая метка ожидания</h1><p>Наведение на фоны показывает PNG-кадры32px. Визуальный preview, игровой клиент не меняется.</p><div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><img alt="Курсор крупно"><p class="state"></p><script>const data=__DATA__;let f=0;[...data.cursor,...data.hero].forEach(src=>{const im=new Image();im.src=src;});function show(){document.querySelector('img').src=data.hero[f];document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+data.cursor[f]+'") 3 2,wait');document.querySelector('.state').textContent='V3 metal · 32px · hotspot(3,2) · кадр '+(f+1)+'/48 · цикл1.92s';}setInterval(()=>{f=(f+1)%48;show();},40);show();</script></html>'''
(OUT/'prototype.html').write_text(html.replace('__DATA__',json.dumps(data)))
print(OUT/'presentation.gif')
