#!/usr/bin/env python3
"""Four controlled ways to improve the moving sector of selected B3 B+S0.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-b3-marker-visibility/build.py
"""
from base64 import b64encode
from math import sin,cos,pi
from pathlib import Path
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image,ImageDraw,ImageFont

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
SOURCE=OUT.parent/'busy-b3-b-s0-refined'
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
COUNT,MS=48,40
SIZES=(32,40,48,64,160)
VARIANTS={
 'V1':('Насыщенный оранжевый',False,False,'orange'),
 'V2':('Шире и длиннее',True,False,'original'),
 'V3':('Тёмная дорожка',False,True,'bright-amber'),
 'V4':('Сочетание приёмов',True,True,'orange'),
}
PALETTES={
 'orange':{
  'amber-bevel':['#ffe0a1','#efab54','#d3802c','#a65e24'],
  'amber-face':['#ffc96d','#ffad38','#f39024','#e47d20'],
 },
 'bright-amber':{
  'amber-bevel':['#fff1c5','#f1c978','#d7a049','#b48031'],
  'amber-face':['#ffe7aa','#ffdc7b','#ffd05d','#f7bd43'],
 },
 'track':{
  'outer-bevel':['#9ca990','#71836b','#3c5039','#647b58'],
  'ring-face':['#536a4c','#4b6244','#3f583b','#56714d'],
  'inner-bevel':['#253d29','#395738','#607f52'],
 },
}
def point(r,a):return 28+r*cos(a*pi/180),28+r*sin(a*pi/180)
def sector(r,w,a,span):
    ro,ri=r+w/2,r-w/2
    p,q,s,t=point(ro,a),point(ro,a+span),point(ri,a+span),point(ri,a)
    f=lambda p:f'{p[0]:.6f} {p[1]:.6f}'
    return (f'M{f(p)} A{ro} {ro} 0 0 1 {f(q)} A{w/2} {w/2} 0 0 1 {f(s)} '
            f'A{ri} {ri} 0 0 0 {f(t)} A{w/2} {w/2} 0 0 1 {f(p)} Z')
def recolor(svg,palette):
    for gid,colors in palette.items():
        stops=svg.find(f'{{{NS}}}defs/{{{NS}}}linearGradient[@id="{gid}"]').findall(f'{{{NS}}}stop')
        assert len(stops)==len(colors)
        for stop,color in zip(stops,colors):stop.set('stop-color',color)

frames={key:{n:[] for n in SIZES} for key in VARIANTS}
report={'hotspot40':[4,3],'frames':COUNT,'frame_ms':MS,'loop_ms':COUNT*MS,
        'arrow_S0_unchanged':True,'badge_geometry_unchanged':True,'native':'not integrated','variants':{}}
for key,(name,large,dark,color) in VARIANTS.items():
    folder=OUT/key.lower();folder.mkdir(parents=True,exist_ok=True)
    span,width,front=(110,3.2,2.52) if large else (65,2.35,1.67)
    report['variants'][key]={'sector_degrees':span,'sector_width40':width,'front_width40':front,
                             'dark_track':dark,'color':color,'pngs':{}}
    bounds={n:set() for n in SIZES}
    for index in range(COUNT):
        original=ET.parse(SOURCE/'frames'/f'frame-{index:02d}.svg').getroot()
        svg=ET.parse(SOURCE/'frames'/f'frame-{index:02d}.svg').getroot()
        if color!='original':recolor(svg,PALETTES[color])
        if dark:recolor(svg,PALETTES['track'])
        angle=-90+index/COUNT*360
        for pid,w,trim in (('marker-keyline',width+.5,0),('marker-bevel',width,0),('marker-front',front,2.3)):
            svg.find(f'.//{{{NS}}}path[@id="{pid}"]').set('d',sector(6.55,w,angle+trim,span-2*trim))
        svg.find(f'{{{NS}}}title').text=f'TomeNET SV / B3 moving marker {key} / frame {index:02d}'
        svg.find(f'{{{NS}}}desc').text='Moving sector visibility study. Selected S0 arrow, B backing, hotspot and speed preserved. Artwork only.'
        assert ET.tostring(svg.find(f'{{{NS}}}g[@id="steel-head"]'))==ET.tostring(original.find(f'{{{NS}}}g[@id="steel-head"]'))
        for pid in ('backing-body','backing-lip'):
            assert ET.tostring(svg.find(f'.//*[@id="{pid}"]'))==ET.tostring(original.find(f'.//*[@id="{pid}"]'))
        ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
        assert len(ids)==len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
        for e in svg.iter():
            for value in e.attrib.values():
                if value.startswith('url(#'):assert value[5:-1] in ids
        source=folder/f'frame-{index:02d}.svg'
        ET.ElementTree(svg).write(source,encoding='utf-8',xml_declaration=True)
        if index==0:ET.ElementTree(svg).write(OUT/f'{key.lower()}.svg',encoding='utf-8',xml_declaration=True)
        for n in SIZES:
            target=folder/f'frame-{index:02d}-{n}.png'
            subprocess.run(['rsvg-convert',str(source),'-w',str(n),'-h',str(n),'-o',str(target)],check=True)
            im=Image.open(target).convert('RGBA');alpha=im.getchannel('A');box=alpha.getbbox()
            assert im.size==(n,n) and box and 0<box[0] and 0<box[1] and box[2]<n and box[3]<n
            assert alpha.getpixel((round(.7*n),round(.7*n)))==255
            frames[key][n].append(im);bounds[n].add(box)
            report['variants'][key]['pngs'][n]={'hotspot':[round(.1*n),round(.075*n)],'all_frames_have_margin':True}
    for n in SIZES:
        assert len(bounds[n])==1
        report['variants'][key]['pngs'][n]['constant_bounds']=True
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
notes={
 'V1':['Тот же размер, больше цветового контраста.','Оранжевый остаётся ярким внизу кольца.'],
 'V2':['Сектор110° и ширина3.2 вместо2.35.','Больше движущейся площади.'],
 'V3':['Тёмная сталь и светлая янтарная метка.','Контраст по яркости, размер прежний.'],
 'V4':['Широкий оранжевый сектор на тёмном.','Самый выраженный акцент движения.'],
}
sheets=[]
for index in range(COUNT):
    sheet=Image.new('RGB',(1200,940),'#0c160f');draw=ImageDraw.Draw(sheet)
    text(draw,(24,16),'B3 B + S0 / заметность вращающейся части',26)
    text(draw,(24,55),'Стрелка и подложка прежние · одинаковые скорость, фаза, фон и масштаб',14,'#c7b174')
    for col,(key,(name,_,_,_)) in enumerate(VARIANTS.items()):
        x=16+296*col
        draw.rectangle((x,88,x+279,326),fill='#152019',outline='#384936')
        text(draw,(x+12,98),key,21,'#e8c687');text(draw,(x+12,130),name,15)
        sheet.paste(frames[key][160][index],(x+60,157),frames[key][160][index])
        text(draw,(x+12,341),'До → '+key+' / 40 px',14,'#c7b174')
        old=Image.open(SOURCE/'frames'/f'frame-{index:02d}-40.png').convert('RGBA')
        sheet.paste(old,(x+46,373),old);text(draw,(x+128,381),'→',23)
        sheet.paste(frames[key][40][index],(x+185,373),frames[key][40][index])
        text(draw,(x+12,442),'PNG1:1 · 32 / 40 / 48 px',13,'#c7b174')
        for row,bg in enumerate(('#07110a','#e0e3d6','#698065',None)):
            y=475+90*row
            if bg:draw.rectangle((x,y,x+279,y+78),fill=bg,outline='#384936')
            else:sheet.paste(capture.crop((780,594,1060,673)),(x,y))
            for j,n in enumerate((32,40,48)):
                px=x+20+j*84
                sheet.paste(frames[key][n][index],(px,y+3),frames[key][n][index])
                text(draw,(px,y+57),str(n)+' px',10,'#283d2c' if row==1 else '#dce1d4')
        for row,note in enumerate(notes[key]):text(draw,(x+6,846+24*row),note,11)
    text(draw,(24,910),'48кадров × 40ms · цикл1.92s · hotspot(4,3) · историческая карта · варианты для выбора',12,'#aebba3')
    sheets.append(sheet)
sheets[0].save(OUT/'presentation.png');save_gif(sheets,OUT/'presentation.gif')
for key in VARIANTS:
    for n in (40,160):
        sequence=[]
        for im in frames[key][n]:
            bg=Image.new('RGB',(n,n),'#152019');bg.paste(im,(0,0),im);sequence.append(bg)
        save_gif(sequence,OUT/f'{key.lower()}-{n}.gif')

def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
data={key:{'name':name,'cursor':[uri(OUT/key.lower()/f'frame-{i:02d}-32.png') for i in range(COUNT)],
           'hero':[uri(OUT/key.lower()/f'frame-{i:02d}-160.png') for i in range(COUNT)]} for key,(name,_,_,_) in VARIANTS.items()}
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / moving marker visibility</title><style>body{margin:0;padding:28px 28px 120px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{line-height:1.5;color:#c7b174}.samples{display:flex;gap:16px}.sample{flex:1;height:220px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}.hero{display:flex;align-items:center;gap:24px}.hero img{width:160px;height:160px}.switch{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;gap:18px;align-items:center;padding:12px 18px;border-radius:30px;background:#d8ddc9;color:#18291c}button{font:inherit;padding:8px}output{min-width:290px;text-align:center}</style><h1>B3 B+S0: заметность движущейся части</h1><p>V1 — цвет; V2 — площадь; V3 — контраст дорожки; V4 — сочетание. Наведите мышь на фоны. Это визуальный preview, состояние игры не меняется.</p><div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><div class="hero"><img alt="Текущий вариант крупно"><p class="state"></p></div><div class="switch"><button id="prev">←</button><output></output><button id="next">→</button></div><script>const data=__DATA__,keys=Object.keys(data);let v=new URL(location).searchParams.get('variant')||'V1';if(!data[v])v='V1';let frame=0;Object.values(data).forEach(d=>[...d.cursor,...d.hero].forEach(src=>{const im=new Image();im.src=src;}));function show(){const d=data[v];document.querySelector('output').textContent=v+' · '+d.name;document.querySelector('.hero img').src=d.hero[frame];document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+d.cursor[frame]+'") 3 2,wait');document.querySelector('.state').textContent=v+' · 32px · hotspot(3,2) · кадр '+(frame+1)+'/48 · цикл1.92s';}function change(n){v=keys[(keys.indexOf(v)+n+keys.length)%keys.length];const u=new URL(location);u.searchParams.set('variant',v);history.replaceState(null,'',u);show();}document.querySelector('#prev').onclick=()=>change(-1);document.querySelector('#next').onclick=()=>change(1);onkeydown=e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();change(e.key==='ArrowLeft'?-1:1);}};setInterval(()=>{frame=(frame+1)%48;show();},40);show();</script></html>'''
(OUT/'prototype.html').write_text(html.replace('__DATA__',json.dumps(data,ensure_ascii=False)))
print(OUT/'presentation.gif')
