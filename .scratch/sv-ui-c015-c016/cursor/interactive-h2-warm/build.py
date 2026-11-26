#!/usr/bin/env python3
"""Warm-metal interactive prototypes; no writes to production cursor assets."""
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
default=ET.parse(OUT.parent/'forged-head-vector/forged-head.svg').getroot()
white=ET.parse(OUT.parent/'interactive-h2-bright/h2-c-white-steel.svg').getroot()
def get(root,ident):return next(e for e in root.iter() if e.get('id')==ident)
palettes={
 'w1-light-gold':{
  'face':['#f7e3a7','#dfbd68','#f2d995','#ccaa58','#f7dfa0'],
  'upper':['#ddbd72','#b18b41','#d7b463','#ebcc85','#f6dfa5'],
  'lower':['#66522d','#967a3c','#bd9f57','#ddc482'],
  'bevel':['#b6954d','#e4c77e','#f9e4ad','#f8e4b0'],
  'groove':['#e5cf90','#8b7138','#ae8d45','#e5c982'],
  'edge':'#352c1c','highlight':'#fae5ad','seam':'#94763e'},
 'w2-amber-bronze':{
  'face':['#f1cc8d','#c88f43','#e7b86b','#bb803a','#edc383'],
  'upper':['#ce984e','#9b642d','#c68b3f','#dcaa5b','#edc17d'],
  'lower':['#614128','#8e5b2b','#b77e3b','#d7a45c'],
  'bevel':['#a27236','#dfac62','#f4d197','#f0cb8f'],
  'groove':['#dbb56c','#7e512b','#a56e31','#d7a55b'],
  'edge':'#35271b','highlight':'#f5d49a','seam':'#86582d'},
 'w3-copper':{
  'face':['#ebbea2','#bd7d5a','#dda78a','#b77756','#e5b398'],
  'upper':['#c58b6b','#965b42','#ba7b59','#d49b7b','#e6b498'],
  'lower':['#5c3e30','#8b5740','#ad7455','#cd9675'],
  'bevel':['#a57454','#dba384','#f0c5a8','#ecc0a1'],
  'groove':['#d7a587','#79513d','#a27150','#d49a79'],
  'edge':'#33271f','highlight':'#f0c5a5','seam':'#81543e'}
}
forms={'default':deepcopy(default)}
for key,palette in palettes.items():
    root=deepcopy(white)
    for ident in ('face','upper','lower','bevel','groove'):
        for stop,color in zip(get(root,ident),palette[ident]):stop.set('stop-color',color)
    for ident in ('ridge','top-bevel','lower-bevel'):get(root,ident).set('fill',palette['highlight'])
    get(root,'groove-edge').set('stroke',palette['highlight'])
    get(root,'silhouette').set('fill',palette['edge'])
    get(root,'facet-seam').set('stroke',palette['seam'])
    for path in get(root,'contrast-edge'):
        path.set('stroke',palette['edge']);path.set('stroke-width','.95')
    root.find(NS+'title').text=f'TomeNET SV interactive — {key}'
    root.find(NS+'desc').text='2026-11-26. Warm metal hover proposal. Same head-only silhouette and NW apex. No white glow, animation, extra symbol or production integration.'
    forms[key]=root
for key,root in forms.items():
    path=OUT/f'{key}.svg';ET.ElementTree(root).write(path,encoding='unicode')
    for size in (32,40,48):subprocess.run(['rsvg-convert',str(path),'-w',str(size),'-h',str(size),'-o',str(OUT/f'{key}-{size}.png')],check=True)
parts=[]
def start(w,h):
    parts.clear();parts.extend([f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',f'<rect width="{w}" height="{h}" fill="#0b130e"/>'])
def txt(x,y,s,size=13,col='#bdc9b9'):
    parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{size}" fill="{col}">{escape(s)}</text>')
def rect(x,y,w,h,c,stroke='#43513b'):
    parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{stroke}"/>')
def uri(p):return f'data:image/{"jpeg" if p.suffix==".jpg" else "png"};base64,{b64encode(p.read_bytes()).decode()}'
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
titles=['DEFAULT','W1 · Светлое золото','W2 · Янтарная бронза','W3 · Медь']
subs=['Выбранная обычная стрелка','Светлый тёплый металл','Более насыщенный оттенок','Красновато-коричневый металл']
start(1040,635)
txt(24,41,'TomeNET SV / тёплый Interactive',28,'#efe9d3')
txt(24,70,'Смена оттенка всей головки · металлические грани · без белого свечения',14,'#d3b96c')
for i,key in enumerate(keys):
    x=16+i*258;rect(x,91,246,508,'#111b14')
    txt(x+11,123,titles[i],17,'#f0ead6');txt(x+11,148,subs[i],11,'#d3b96c')
    hero(key,x+10,164,226)
    for row,c in enumerate(('#030a05','#dfdfd0')):
        y=395+row*82;rect(x+11,y,224,68,c)
        for j,size in enumerate((32,40,48)):
            px=x+20+j*72;png(key,size,px,y+7)
            txt(px+32,y+59,str(size),10,'#91a087' if row==0 else '#52624c')
    txt(x+11,579,['32 /40 /48 · без изменений','Рекомендованный баланс','Теплее, но темнее на terrain','Отчётливый цвет, темнее золота'][i],11,'#d3b96c')
txt(24,622,'Малые PNG1:1 при100% просмотра; крупный вид отдельно. Тёплые варианты в клиент не встроены.',12)
save('presentation')

start(1040,775)
txt(24,40,'Тёплый Interactive / UI и карта',27,'#efe9d3')
txt(24,69,'32 /40 /48px слева направо. Historical captures1:1 + наложенные PNG; не live SDL.',13,'#d3b96c')
scenes=[('LOGIN · native','docs/evidence/sv-b2-006-corrections/software-default-fullscreen-server.png',590,355),
        ('CHARACTER · HTML','.scratch/sv-c012/browser-visual/html-character-final.jpg',510,212),
        ('BREE TILES · HTML','.scratch/sv-c012/browser-visual/html-wide-final.jpg',810,610)]
for i,key in enumerate(keys):
    x=16+i*258;txt(x+6,108,titles[i],16,'#f0ead6')
    for row,(label,file,cx,cy) in enumerate(scenes):
        by=158+row*191;txt(x+11,by-12,label,12,'#d3b96c')
        p=ROOT/file
        parts.append(f'<svg x="{x+11}" y="{by}" width="210" height="112" viewBox="{cx} {cy} 210 112"><image width="1932" height="1208" href="{uri(p)}"/></svg>')
        for size,hx,hy,px,py in [(32,3,2,35,30),(40,4,3,98,49),(48,5,4,160,28)]:png(key,size,x+11+px-hx,by+py-hy)
        txt(x+11,by+136,'32 /40 /48 · одинаковые точки острия',10)
txt(24,735,'Точка40px на tiles — у светлой стены. Пример контраста не означает, что вся карта стала interactive.',12)
txt(24,759,'Светлый фон — на первом листе. Встроенный H2-C этим прототипом не заменён.',12,'#d3b96c')
save('contexts')
for p in OUT.glob('*.svg'):ET.parse(p)
print('Rendered default +3 warm SVGs, PNG32/40/48, presentation and historical contexts.')
