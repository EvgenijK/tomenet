#!/usr/bin/env python3
"""One refined G3-B target-pointer prototype. No production writes."""
from pathlib import Path
from base64 import b64encode
import re
import subprocess
import xml.etree.ElementTree as ET
OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
def rotate(d,n):
    def pair(m):
        x,y=map(float,m.groups())
        for _ in range(n):x,y=40-y,x
        return f'{x:.3f} {y:.3f}'
    return re.sub(r'(-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)',pair,d)
def path(d,fill,ident,extra=''):
    return f'<path id="{ident}" d="{d}" fill="{fill}" {extra}/>'
outer='M8.15 6.8 L14.9 6.8 Q15.2 6.8 15.2 7.1 L15.2 9.6 Q15.2 9.9 14.9 9.9 L10.65 9.9 Q9.9 9.9 9.9 10.65 L9.9 14.9 Q9.9 15.2 9.6 15.2 L7.1 15.2 Q6.8 15.2 6.8 14.9 L6.8 8.15 Q6.8 6.8 8.15 6.8 Z'
face='M8.2 7.3 L14.7 7.3 L14.7 9.4 L10.55 9.4 Q9.4 9.4 9.4 10.55 L9.4 14.7 L7.3 14.7 L7.3 8.2 Q7.3 7.3 8.2 7.3 Z'
core='M8.3 7.8 L14.25 7.8 L14.25 8.95 L10.55 8.95 Q8.95 8.95 8.95 10.55 L8.95 14.25 L7.8 14.25 L7.8 8.3 Q7.8 7.8 8.3 7.8 Z'
defs=[];art=[]
for n,(x,y) in enumerate(((6.8,6.8),(24.8,6.8),(24.8,24.8),(6.8,24.8))):
    defs.append(f'''<linearGradient id="metal-{n}" gradientUnits="userSpaceOnUse" x1="{x}" y1="{y}" x2="{x+8.4}" y2="{y+8.4}">
    <stop stop-color="#f2f2e4"/><stop offset=".23" stop-color="#d5dbcd"/><stop offset=".49" stop-color="#a8b5a4"/><stop offset=".73" stop-color="#c8d0be"/><stop offset="1" stop-color="#81927f"/></linearGradient>''')
    d=rotate(outer,n);f=rotate(face,n);c=rotate(core,n)
    defs.append(f'<clipPath id="clip-{n}">{path(d,"white",f"clip-shape-{n}")}</clipPath>')
    art.append(path(d,'#2b4032',f'corner-{n}-outline'))
    art.append(path(f,'url(#metal-'+str(n)+')',f'corner-{n}-face'))
    # Global translations, not rotated highlights: all parts share NW lighting.
    art.append(f'<g clip-path="url(#clip-{n})">'+path(c,'none',f'corner-{n}-shadow','stroke="#637a66" stroke-width=".48" transform="translate(.24 .24)"')+path(c,'none',f'corner-{n}-bevel','stroke="#eef0df" stroke-width=".34" transform="translate(-.24 -.24)"')+'</g>')
    art.append(path(c,'url(#metal-'+str(n)+')',f'corner-{n}-crown'))

mark='M19.35 4.8 L20.65 4.8 Q20.95 4.8 20.95 5.1 L20.95 10.5 Q20.95 10.85 20.8 11.2 L20 12.8 L19.2 11.2 Q19.05 10.85 19.05 10.5 L19.05 5.1 Q19.05 4.8 19.35 4.8 Z'
markface='M19.5 5.25 L20.5 5.25 L20.5 10.55 Q20.5 10.85 20.35 11.15 L20 11.95 L19.65 11.15 Q19.5 10.85 19.5 10.55 Z'
for n in range(4):
    d=rotate(mark,n);f=rotate(markface,n)
    coords=[tuple(map(float,m)) for m in re.findall(r'(-?\d+\.\d+) (-?\d+\.\d+)',d)]
    x=min(a for a,b in coords);y=min(b for a,b in coords);w=max(a for a,b in coords)-x;h=max(b for a,b in coords)-y
    defs.append(f'<linearGradient id="mark-{n}" gradientUnits="userSpaceOnUse" x1="{x}" y1="{y}" x2="{x+w}" y2="{y+h}"><stop stop-color="#f3f2e4"/><stop offset=".42" stop-color="#e0e5d4"/><stop offset=".65" stop-color="#acbba5"/><stop offset="1" stop-color="#7e927b"/></linearGradient>')
    art.append(path(d,'#2b4032',f'mark-{n}-outline'))
    art.append(path(f,f'url(#mark-{n})',f'mark-{n}-face'))
    # A slim ridge reaches the point; the point itself remains geometrical.
    art.append(path(rotate('M19.73 5.5 L19.73 10.7 L20 11.95',n),'none',f'mark-{n}-ridge','stroke="#e7ecda" stroke-width=".2" stroke-linecap="round"'))
svg='<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV — G3-B refined target pointer</title><desc>Four forged corner brackets and four inward axial marks. Transparent centre, hotspot20,20. Scratch artwork, not a cell-selection frame.</desc><defs>'+''.join(defs)+'</defs>'+''.join(art)+'</svg>'
(OUT/'g3b-refined.svg').write_text(svg)
(OUT/'before.svg').write_text((OUT.parent/'target-g3-variants/g3-b.svg').read_text())
(OUT/'default.svg').write_text((OUT.parent/'forged-head-vector/forged-head.svg').read_text())
def render(p,n=None):
    out=p.with_suffix('.png') if not n else p.with_name(f'{p.stem}-{n}.png')
    args=['rsvg-convert',str(p),'-o',str(out)]
    if n:args+=['-w',str(n),'-h',str(n)]
    subprocess.run(args,check=True)
for key in ('g3b-refined','before','default'):
    for n in (32,40,48,240):render(OUT/f'{key}.svg',n)
def uri(p):return f'data:image/{"jpeg" if p.suffix==".jpg" else "png"};base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="780" height="972"><rect width="780" height="972" fill="#0b130e"/>']
def text(x,y,s,n=13,c='#dfe1d0'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#3a4b35"/>')
def png(key,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{key}-{n}.png")}"/>')
text(24,38,'TomeNET SV / доводка G3-B',27)
text(24,65,'Четыре скобы + четыре направленные метки · открытый центр',13,'#cbb16a')
capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i,key in enumerate(('before','g3b-refined')):
    x=16+i*382;rect(x,86,366,715,'#121c15')
    text(x+15,119,'G3-B · исходный' if i==0 else 'G3-B · доведённый',20)
    text(x+15,144,'Выбранная конструкция' if i==0 else 'Стальные фаски, мягкие сопряжения',12,'#aebda6')
    png(key,240,x+63,153)
    text(x+15,404,'Увеличение ×6; ниже PNG без масштабирования',11,'#cbb16a')
    for row,bg in enumerate(('#040b06','#e1e2d5')):
        y=420+row*84;rect(x+15,y,336,75,bg)
        for j,n in enumerate((32,40,48)):
            px=x+42+j*105;png(key,n,px,y+5);text(px+2,y+64,f'{n} px',11,'#aebda6' if row==0 else '#344931')
    text(x+15,604,'Карта · 32 / 40 / 48 px · тот же hotspot',12,'#cbb16a')
    parts.append(f'<svg x="{x+34}" y="621" width="298" height="130" viewBox="780 594 298 130"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
    for n,hx,hy in ((32,48,48),(40,143,80),(48,247,46)):png(key,n,x+34+hx-n/2,621+hy-n/2)
    text(x+15,781,'Центр прозрачен; это pointer, не рамка клетки.',11,'#aebda6')
rect(16,814,748,107,'#121c15');text(32,839,'Утверждённый default · ориентир стали',13,'#cbb16a')
for j,n in enumerate((32,40,48)):png('default',n,36+j*88,855);text(77+j*88,888,str(n),10,'#aebda6')
text(338,866,'Canvas40 · hotspot20,20',13)
text(338,890,'Новая доводка пока не встроена в клиент.',12,'#aebda6')
text(24,944,'1:1 при100% просмотра. Карта — historical HTML capture с наложением PNG.',11,'#aebda6')
text(24,964,'Крупный вид показывает материал; малый — фактическую читаемость. Без glow и анимации.',11,'#cbb16a')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
for p in OUT.glob('*.svg'):ET.parse(p)
print(OUT/'presentation.png')
