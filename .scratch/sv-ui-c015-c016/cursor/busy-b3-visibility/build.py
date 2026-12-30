#!/usr/bin/env python3
"""B3 ring visibility and arrow-colour studies, with separate comparisons.
Run: python3 .scratch/sv-ui-c015-c016/cursor/busy-b3-visibility/build.py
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
NS='http://www.w3.org/2000/svg'
ET.register_namespace('',NS)
BASE=ET.parse(OUT.parent/'forged-head-vector/forged-head.svg').getroot()
WARM=ET.parse(OUT.parent/'interactive-h2-warm/w2-amber-bronze.svg').getroot()
COUNT,MS=24,80
SIZES=(32,40,48,64,160)
VARIANTS={
 'BASE':('Исходный B3','base','steel'),
 'A':('Крупнее и толще','large','steel'),
 'B':('Тёмная подложка','backing','steel'),
 'C':('Яркий длинный сектор','sector','steel'),
 'BLUE':('Сине-стальной','large','blue'),
 'VIOLET':('Фиолетовая сталь','large','violet'),
 'GOLD':('Янтарная бронза','large','gold'),
}
PALETTES={
 'blue':{
  'face':['#c6dfeb','#6e9db9','#a5c7d9','#487a9d','#a6c7dc'],
  'upper':['#7da6bf','#507d9c','#3b5d79','#6995b2','#c9dcea'],
  'lower':['#293e55','#436a8e','#7294b1','#a3c2d3'],
  'bevel':['#456d87','#80a5ba','#deedf0','#f1f2e9'],
  'groove':['#b4d1df','#3c6079','#60889f','#a9c5d7'],
 },
 'violet':{
  'face':['#e4d9ef','#aa8dbb','#cbb7dc','#80618e','#c8b1db'],
  'upper':['#b59bc8','#8a6f9f','#665077','#9879ad','#e1d5e9'],
  'lower':['#42374f','#655276','#917aa3','#bca7ca'],
  'bevel':['#796188','#ac94bc','#e9dcec','#f5ecee'],
  'groove':['#d4c0df','#695175','#9679a5','#c9b3d5'],
 },
}
FLATS={
 'blue':{'silhouette':'#233748','lower-bevel':'#6f9caf','top-bevel':'#c5dde5','ridge':'#e6eeee','groove-edge':'#d0e3e9'},
 'violet':{'silhouette':'#382e43','lower-bevel':'#a38ab2','top-bevel':'#e3d3e8','ridge':'#f3e9ed','groove-edge':'#e6d7eb'},
}

def add(parent,tag,**attrs):
    return ET.SubElement(parent,f'{{{NS}}}{tag}',{k.replace('_','-'):str(v) for k,v in attrs.items()})
def path(parent,d,**attrs):return add(parent,'path',d=d,**attrs)
def arc(cx,cy,r,start,span):
    a,b=start*pi/180,(start+span)*pi/180
    return f'M{cx+r*cos(a):.5f} {cy+r*sin(a):.5f} A{r} {r} 0 {int(span>180)} 1 {cx+r*cos(b):.5f} {cy+r*sin(b):.5f}'
def gradient(defs,gid,colors):
    g=add(defs,'linearGradient',id=gid,x1='0',y1='0',x2='.8',y2='1')
    for offset,color in colors:add(g,'stop',offset=offset,stop_color=color)

def frame(key,index):
    name,ring_type,color=VARIANTS[key]
    svg=ET.Element(f'{{{NS}}}svg',width='40',height='40',viewBox='0 0 40 40')
    add(svg,'title').text=f'TomeNET SV / B3 {key} / frame {index:02d}'
    add(svg,'desc').text='Busy cursor artwork study. Fixed arrow geometry and hotspot(4,3). Native animation not implemented.'
    # Copy the accepted metal geometry; colour studies do not resize the arrow.
    original=WARM if color=='gold' else BASE
    defs=deepcopy(original.find(f'{{{NS}}}defs'));svg.append(defs)
    head=deepcopy(original.find(f'{{{NS}}}g[@id="steel-head"]'));svg.append(head)
    if color in PALETTES:
        for gid,colors in PALETTES[color].items():
            stops=defs.find(f'{{{NS}}}linearGradient[@id="{gid}"]').findall(f'{{{NS}}}stop')
            assert len(stops)==len(colors)
            for stop,value in zip(stops,colors):stop.set('stop-color',value)
        for p in head:
            pid=p.attrib.get('id')
            if pid in FLATS[color]:p.set('stroke' if pid=='groove-edge' else 'fill',FLATS[color][pid])
    gradient(defs,'ring-steel',[(0,'#f1f0dd'),('.3','#b8c1b1'),('.65','#71816f'),(1,'#b2bba5')])
    gradient(defs,'ring-amber',[(0,'#ffe0a2'),('.4','#e3b565'),('.75','#bc8038'),(1,'#85562a')])
    gradient(defs,'active-amber',[(0,'#ffe0a1'),('.3','#f4c16c'),('.7','#e0a343'),(1,'#c38735')])
    group=add(svg,'g',id='busy-ring')
    cx=cy=28
    radius,width,marker_width,span=6.55,2,2.35,65
    if ring_type=='large':radius,width,marker_width=7.55,2.55,2.95
    if ring_type=='backing':
        add(group,'circle',cx=cx,cy=cy,r='8.6',fill='#152019',stroke='#66745e',stroke_width='.5')
    if ring_type=='sector':marker_width,span=3.05,115
    d=f'M{cx-radius} {cy} a{radius} {radius} 0 1 0 {radius*2} 0 a{radius} {radius} 0 1 0 {-radius*2} 0'
    path(group,d,fill='none',stroke='#101b13',stroke_width=width+1.6)
    path(group,d,fill='none',stroke='#64735f' if ring_type=='sector' else 'url(#ring-steel)',stroke_width=width)
    angle=-90+index/COUNT*360
    d=arc(cx,cy,radius,angle,span)
    path(group,d,fill='none',stroke='#152017',stroke_width=marker_width+1.2,stroke_linecap='round')
    path(group,d,fill='none',stroke='url(#active-amber)' if ring_type=='sector' else 'url(#ring-amber)',stroke_width=marker_width,stroke_linecap='round')
    a=(angle+span)*pi/180
    add(group,'circle',cx=f'{cx+radius*cos(a):.5f}',cy=f'{cy+radius*sin(a):.5f}',r=marker_width*.28,fill='#ffdf9d')
    return svg

frames={key:{n:[] for n in SIZES} for key in VARIANTS}
report={'hotspot40':[4,3],'frames':COUNT,'frame_ms':MS,'native':'not integrated','variants':{}}
for key,(name,ring_type,color) in VARIANTS.items():
    folder=OUT/key.lower();folder.mkdir(parents=True,exist_ok=True)
    report['variants'][key]={'ring':ring_type,'arrow_color':color,'pngs':{}}
    for index in range(COUNT):
        svg=frame(key,index)
        ids=[e.attrib['id'] for e in svg.iter() if 'id' in e.attrib]
        assert len(ids)==len(set(ids)) and not svg.findall(f'.//{{{NS}}}image')
        # The known source arrow has one additional seam in W2; its silhouette remains identical.
        silhouette=svg.find(f'.//{{{NS}}}path[@id="silhouette"]')
        assert silhouette.attrib['d']==BASE.find(f'.//{{{NS}}}path[@id="silhouette"]').attrib['d']
        for e in svg.iter():
            for value in e.attrib.values():
                if value.startswith('url(#'):assert value[5:-1] in ids
        source=folder/f'frame-{index:02d}.svg'
        ET.ElementTree(svg).write(source,encoding='utf-8',xml_declaration=True)
        if index==0:ET.ElementTree(svg).write(OUT/f'b3-{key.lower()}.svg',encoding='utf-8',xml_declaration=True)
        for n in SIZES:
            target=folder/f'frame-{index:02d}-{n}.png'
            subprocess.run(['rsvg-convert',str(source),'-w',str(n),'-h',str(n),'-o',str(target)],check=True)
            im=Image.open(target).convert('RGBA');box=im.getchannel('A').getbbox()
            assert im.size==(n,n) and box and 0<box[0] and 0<box[1] and box[2]<n and box[3]<n
            frames[key][n].append(im)
            report['variants'][key]['pngs'][n]={'hotspot':[round(n*.1),round(n*.075)],'all_frames_have_margin':True}
        alpha=frames[key][40][-1].getchannel('A')
        assert alpha.getpixel((28,28))==(255 if ring_type=='backing' else 0)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def label(draw,xy,s,n=14,c='#dce1d4'):draw.text(xy,s,font=ImageFont.truetype(FONT,n),fill=c)
def save_gif(images,target):
    samples=[]
    for im in images:
        small=im.copy();small.thumbnail((360,360),Image.Resampling.NEAREST);samples.append(small.convert('RGB'))
    atlas=Image.new('RGB',(max(im.width for im in samples),sum(im.height for im in samples)))
    y=0
    for im in samples:atlas.paste(im,(0,y));y+=im.height
    palette=atlas.quantize(colors=256)
    indexed=[im.convert('RGB').quantize(palette=palette,dither=Image.Dither.NONE) for im in images]
    indexed[0].save(target,save_all=True,append_images=indexed[1:],duration=MS,loop=0,disposal=2,optimize=False)
    gif=Image.open(target);assert gif.n_frames==COUNT and gif.info['duration']==MS

capture=Image.open(ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg').convert('RGB')
RING_NOTES={
 'BASE':['Исходный диаметр и толщина.','Нейтральная стальная стрелка.'],
 'A':['Диаметр +15%, толщина +28%.','Крупнее силуэт и движущаяся метка.'],
 'B':['Тёмный диск закрывает пёстрый фон.','Размер самого кольца сохранён.'],
 'C':['Яркий сектор 115° вместо 65°.','Больше движущейся тёплой площади.'],
}
COLOR_NOTES={
 'A':['Нейтральная сталь / для сравнения.','Ожидание обозначено только кольцом.'],
 'BLUE':['Отличается от hover и запрета.','Янтарное кольцо отделяется по цвету.'],
 'VIOLET':['Самостоятельный оттенок статуса.','Более выраженный оттенок металла.'],
 'GOLD':['Близко к уже выбранному hover W2.','Стрелка и метка близки по цвету.'],
}
def sheets(keys,mode):
    result=[]
    for index in range(COUNT):
        sheet=Image.new('RGB',(1280,840),'#0c160f');draw=ImageDraw.Draw(sheet)
        label(draw,(22,15),'B3 / '+('как сделать кольцо заметнее' if mode=='rings' else 'цвет стрелки при ожидании'),25)
        label(draw,(22,54),'Одинаковые скорость, фаза и фон · '+('цвет стрелки одинаковый' if mode=='rings' else 'кольцо A одинаковое во всех колонках'),14,'#c7b174')
        for col,key in enumerate(keys):
            name,ring_type,color=VARIANTS[key];x=16+col*316
            draw.rectangle((x,89,x+299,307),fill='#152019',outline='#384936')
            display=key if mode=='rings' else {'A':'S0','BLUE':'S1','VIOLET':'S2','GOLD':'S3'}[key]
            display_name='Нейтральная сталь' if mode=='colors' and key=='A' else name
            label(draw,(x+12,100),display+' / '+display_name,16,'#e8c687')
            sheet.paste(frames[key][160][index],(x+70,137),frames[key][160][index])
            label(draw,(x+12,327),'PNG1:1 · 32 / 40 / 48 px',13,'#c7b174')
            for row,bg in enumerate(('#07110a','#e0e3d6','#698065',None)):
                y=359+row*91
                if bg:draw.rectangle((x,y,x+299,y+78),fill=bg,outline='#384936')
                else:sheet.paste(capture.crop((780,594,1080,673)),(x,y))
                for j,n in enumerate((32,40,48)):
                    px=x+22+j*94
                    sheet.paste(frames[key][n][index],(px,y+3),frames[key][n][index])
                    label(draw,(px,y+57),str(n)+' px',10,'#283d2c' if row==1 else '#dce1d4')
            for row,note in enumerate((RING_NOTES if mode=='rings' else COLOR_NOTES)[key]):label(draw,(x+8,736+row*24),note,12)
        label(draw,(22,807),'Canvas40 · hotspot(4,3) · 24кадра / 1.92s · карта историческая · native не подключён',12,'#aebba3')
        result.append(sheet)
    result[0].save(OUT/f'{mode}.png');save_gif(result,OUT/f'{mode}.gif')
sheets(('BASE','A','B','C'),'rings')
sheets(('A','BLUE','VIOLET','GOLD'),'colors')

def uri(p):return 'data:image/png;base64,'+b64encode(p.read_bytes()).decode()
data={key:{'name':name,'cursor':[uri(OUT/key.lower()/f'frame-{i:02d}-32.png') for i in range(COUNT)],
           'hero':[uri(OUT/key.lower()/f'frame-{i:02d}-160.png') for i in range(COUNT)]} for key,(name,_,_) in VARIANTS.items()}
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV / B3 visibility study</title>
<style>*{box-sizing:border-box}body{margin:0;padding:28px 28px 120px;background:#0c160f;color:#dce1d4;font:16px system-ui}h1{font-size:25px}p{line-height:1.5;max-width:1020px}.note{color:#c7b174}.samples{display:grid;grid-template-columns:repeat(3,1fr);gap:16px}.sample{height:210px;padding:20px;border:1px solid #718068;background:#07110a}.light{background:#e0e3d6;color:#283d2c}.green{background:#698065;color:#0c160f}.hero{display:flex;align-items:center;gap:24px;margin-top:24px}.hero img{width:160px;height:160px}.switch{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;gap:16px;align-items:center;padding:10px 18px;border-radius:30px;background:#d8ddc9;color:#18291c}button,select{font:inherit;padding:8px}output{min-width:260px;text-align:center}</style>
<h1>B3: заметность кольца и цвет стрелки</h1><p class="note">BASE/A/B/C сравнивают кольцо при одинаковой стрелке. A/BLUE/VIOLET/GOLD сравнивают цвет с одним кольцом A. Наведите мышь на фоны. Это локальное сравнение artwork, без игровых действий.</p><div class="samples"><div class="sample">Тёмный фон</div><div class="sample light">Светлый фон</div><div class="sample green">Зелёный фон</div></div><div class="hero"><img alt="Текущий вариант крупно"><p class="state"></p></div><div class="switch"><select aria-label="Группа сравнения"><option value="rings">Кольцо</option><option value="colors">Цвет стрелки</option></select><button id="prev">←</button><output></output><button id="next">→</button></div>
<script>const data=__DATA__,groups={rings:['BASE','A','B','C'],colors:['A','BLUE','VIOLET','GOLD']};const u=new URL(location);let mode=u.searchParams.get('mode')||'rings';if(!groups[mode])mode='rings';let v=u.searchParams.get('variant')||groups[mode][0];if(!groups[mode].includes(v))v=groups[mode][0];let frame=0;document.querySelector('select').value=mode;Object.values(data).forEach(d=>[...d.cursor,...d.hero].forEach(src=>{const im=new Image();im.src=src;}));function show(){const d=data[v];document.querySelector('output').textContent=v+' · '+d.name;document.querySelector('.hero img').src=d.hero[frame];document.querySelector('.state').textContent='Группа: '+mode+' · '+v+' · кадр '+(frame+1)+'/24 · 32 px · hotspot(3,2)';document.querySelectorAll('.sample').forEach(e=>e.style.cursor='url("'+d.cursor[frame]+'") 3 2,wait');}function save(){const u=new URL(location);u.searchParams.set('mode',mode);u.searchParams.set('variant',v);history.replaceState(null,'',u);show();}function change(n){const keys=groups[mode];v=keys[(keys.indexOf(v)+n+keys.length)%keys.length];save();}document.querySelector('select').onchange=e=>{mode=e.target.value;v=groups[mode][0];save();};document.querySelector('#prev').onclick=()=>change(-1);document.querySelector('#next').onclick=()=>change(1);onkeydown=e=>{if(e.target.closest('input,textarea,select,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();change(e.key==='ArrowLeft'?-1:1);}};setInterval(()=>{frame=(frame+1)%24;show();},80);show();</script></html>'''
(OUT/'prototype.html').write_text(html.replace('__DATA__',json.dumps(data,ensure_ascii=False)))
print(OUT/'rings.gif');print(OUT/'colors.gif')
