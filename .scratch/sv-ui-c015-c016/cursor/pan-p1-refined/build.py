#!/usr/bin/env python3
"""A single dorsal gauntlet grab/grabbing pair; scratch only."""
from pathlib import Path
from base64 import b64encode
import subprocess
import xml.etree.ElementTree as ET
OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
DEFS='''<defs>
<linearGradient id="steel" gradientUnits="userSpaceOnUse" x1="9" y1="9" x2="29" y2="30"><stop stop-color="#f0f1e4"/><stop offset=".25" stop-color="#cbd2c3"/><stop offset=".48" stop-color="#a3b09e"/><stop offset=".7" stop-color="#dce1d2"/><stop offset="1" stop-color="#718770"/></linearGradient>
<linearGradient id="plate" x1="0" y1=".2" x2="1" y2=".7"><stop stop-color="#8b9d86"/><stop offset=".16" stop-color="#e7ebdc"/><stop offset=".38" stop-color="#d5ddcb"/><stop offset=".66" stop-color="#acbba5"/><stop offset="1" stop-color="#627c64"/></linearGradient>
<linearGradient id="finger" x1="0" y1="0" x2="1" y2=".15"><stop stop-color="#edf0df"/><stop offset=".22" stop-color="#dce3d2"/><stop offset=".53" stop-color="#bdc9b4"/><stop offset=".82" stop-color="#91a58b"/><stop offset="1" stop-color="#647e66"/></linearGradient>
<linearGradient id="knuckle" x1="0" y1="0" x2=".5" y2="1"><stop stop-color="#f0f1e2"/><stop offset=".34" stop-color="#d3ddc8"/><stop offset=".74" stop-color="#96aa8f"/><stop offset="1" stop-color="#6f886d"/></linearGradient>
</defs>'''
def path(d,fill,ident,extra=''):
 return f'<path id="{ident}" d="{d}" fill="{fill}" {extra}/>'
def line(d,ident,color='#eff0df',width=.28):return path(d,'none',ident,f'stroke="{color}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round"')
outline='stroke="#304736" stroke-width=".7" stroke-linejoin="round"'
cuff=path('M13.7 29.65 Q20 31.05 26.1 29.65 L26.7 34.8 Q20 36.05 13.6 34.8 Z','url(#plate)','cuff',outline)
cuff+=line('M14.3 30.45 Q20 31.55 25.55 30.45','cuff-upper-edge')
cuff+=path('M14.15 33.8 Q20 34.8 26.1 33.8 L26.15 34.35 Q20 35.4 14.15 34.35 Z','#71866c','cuff-lower-bevel')
cuff+=line('M14.35 34.05 Q20 35.05 25.9 34.05','cuff-bottom-glint',width=.21)
cuff+=line('M15.35 31.5 L15.5 33.05','cuff-left-join','#7c9275',.35)
cuff+=line('M24.8 31.5 L24.95 33.05','cuff-right-join','#657d62',.35)

openbody='M14.3 30 C11.5 27.9 10.1 25.3 9.1 22.4 L6.35 18.5 C4.95 16.3 6.85 14.65 8.5 16.05 L12 19.05 L10.55 10.25 C10.12 7.65 13.1 7.05 13.8 9.45 L15.15 16.05 L15.25 5.85 C15.2 3.35 18.55 3.05 18.85 5.65 L19.45 15.2 L20.7 7.05 C21.12 4.5 24.35 5.02 24.1 7.6 L23.6 17 L26.15 11.4 C27.08 9.18 29.85 10.22 29.2 12.65 L27.75 23.9 C27.38 26.55 26.72 28.65 25.25 30.15 Z'
grab=path(openbody,'url(#steel)','dorsal-open-silhouette',outline)
# Each exposed finger has a curved dorsal plate and joint, never a palm crease.
for i,(d,joint,glint) in enumerate([
 ('M11.15 10.3 C10.94 8.82 12.5 8.45 13.0 9.9 L14.1 15.25 L12.25 15.65 Z','M11.65 12.8 Q12.62 12.35 13.5 12.5','M11.6 10.1 L12.0 11.8'),
 ('M15.85 6.05 C15.9 4.35 17.9 4.25 18.12 5.95 L18.55 14.75 L16.0 15.05 Z','M15.87 10.45 Q17.1 10.12 18.35 10.25','M16.35 6.05 L16.5 9.4'),
 ('M21.3 7.4 C21.55 5.8 23.6 6.05 23.45 7.7 L23.0 15.5 L20.3 15.25 Z','M20.8 11.75 Q22.0 11.55 23.2 11.95','M21.85 7.3 L21.45 10.65'),
 ('M26.75 11.7 C27.3 10.45 28.8 10.95 28.5 12.4 L27.7 18.3 L25.15 17.6 Z','M25.95 15.1 Q27.1 15.15 28.12 15.65','M27.3 12.05 L26.65 14.25')]):
 grab+=path(d,'url(#finger)',f'finger-{i+1}-dorsal-plate')+line(joint,f'finger-{i+1}-joint','#657d64',.4)+line(glint,f'finger-{i+1}-highlight')
grab+=path('M7.05 17.05 Q7.5 16.25 8.2 16.95 L11.85 20.25 Q12.5 21 12.15 21.75 L10.55 22.4 Q9.9 21.8 9.5 21.0 Z','url(#finger)','visible-open-thumb-plate')
grab+=line('M8.5 18.75 L10.15 17.95','thumb-joint','#71886c',.38)
grab+=line('M7.5 17.3 L9.1 18.8','thumb-highlight')
grab+=line('M10.6 23.2 Q11.45 25.65 13.15 27.45','radial-edge')

closedbody='M14.2 30 C11.6 28.4 10.25 26.25 9.85 23.2 L9.65 17.2 C9.55 14.0 11.15 12.7 13.45 13.25 C14.0 11.3 17.25 10.8 18.75 12.1 C20.05 10.95 23.0 11.8 23.6 13.55 C25.7 12.65 28.0 14.2 28.1 16.75 L28.0 23.3 C27.8 26.25 26.8 28.4 25.25 30.15 Z'
grabbing=path(closedbody,'url(#steel)','dorsal-closed-silhouette',outline)
# Four MCP knuckle caps only. The flexed thumb and distal fingers are hidden
# on the palmar side. There is intentionally no crosswise dorsal thumb path.
for i,(d,shine) in enumerate([
 ('M10.45 17.0 C10.4 14.3 11.8 13.45 13.35 14.15 C14.35 14.65 14.5 16.1 14.5 18.0 Q12.55 19.25 10.55 18.1 Z','M10.95 15.6 Q11.75 14.35 13.0 15.05'),
 ('M14.4 15.35 C14.1 12.65 16.8 11.7 18.15 13.0 C18.9 13.75 18.9 15.2 18.8 17.0 Q16.6 18.1 14.5 17.1 Z','M14.95 14.0 Q16.0 12.65 17.5 13.55'),
 ('M19.1 15.0 C19.2 12.2 21.5 12.0 22.8 14.0 C23.3 14.75 23.3 16.1 23.15 17.6 Q21.1 18.6 19.1 17.3 Z','M19.8 13.75 Q21.0 13.0 22.1 14.4'),
 ('M23.55 16.0 C23.7 13.9 26.15 14.0 27.0 16.0 C27.4 17.0 27.35 18.0 27.2 19.0 Q25.45 19.8 23.6 18.6 Z','M24.2 15.75 Q25.3 14.9 26.3 16.3')]):
 grabbing+=path(d,'url(#knuckle)',f'knuckle-{i+1}', 'stroke="#768d72" stroke-width=".25"')+line(shine,f'knuckle-{i+1}-highlight',width=.3)

def backplate(closed):
 # Same hand-back plate in both states. Foreshortening raises the upper edge
 # when the MCP joints flex, while the wrist and radial/ulnar sides stay fixed.
 d=('M13.15 19.8 Q18.5 17.65 25.7 20.15 L25.25 26.65 Q20.1 30.05 14.35 27.45 Q13.25 24.65 13.15 19.8 Z' if closed else
    'M13.45 19.0 Q19.0 16.75 25.7 19.75 L25.25 26.65 Q20.1 30.05 14.35 27.45 Q13.35 23.8 13.45 19.0 Z')
 top='M13.85 20.15 Q18.8 18.4 25.05 20.55' if closed else 'M14.1 19.45 Q19.1 17.6 25.05 20.15'
 return (path(d,'url(#plate)','metacarpal-backplate','stroke="#71886b" stroke-width=".45"')+
 line(top,'backplate-upper-bevel',width=.38)+
 line('M14.0 21.0 Q14.0 24.4 14.8 27.0 Q19.7 29.1 24.55 26.4','backplate-left-lower-bevel',width=.3)+
 line('M25.1 21.0 L24.75 25.65','backplate-right-bevel','#5e765f',.28))
for key,body,closed in [('p1-grab',grab,False),('p1-grabbing',grabbing,True)]:
 svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV — refined {key}</title><desc>Dorsal right steel gauntlet, hotspot20,21. In grabbing the thumb is flexed onto the unseen palmar side. Prototype only.</desc>'+DEFS+body+backplate(closed)+cuff+'</svg>'
 (OUT/f'{key}.svg').write_text(svg)
for key in ('grab','grabbing'):(OUT/f'before-{key}.svg').write_text((OUT.parent/f'pan-prototype/p1-{key}.svg').read_text())
(OUT/'default.svg').write_text((OUT.parent/'forged-head-vector/forged-head.svg').read_text())
def render(p,n=None):
 out=p.with_suffix('.png') if n is None else p.with_name(f'{p.stem}-{n}.png')
 args=['rsvg-convert',str(p),'-o',str(out)]
 if n:args+=['-w',str(n),'-h',str(n)]
 subprocess.run(args,check=True)
for key in ('p1-grab','p1-grabbing','before-grab','before-grabbing','default'):
 for n in (32,40,48,200):render(OUT/f'{key}.svg',n)
def uri(p):return f'data:image/{"jpeg" if p.suffix==".jpg" else "png"};base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1040" height="902"><rect width="1040" height="902" fill="#0b130e"/>']
def text(x,y,s,n=13,c='#dee1d0'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#3b4b34"/>')
def img(key,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{key}-{n}.png")}"/>')
text(24,38,'TomeNET SV / доводка латной перчатки P1',27)
text(24,65,'Одна правая рука, вид с тыла · при сжатии большой палец скрыт за кистью',14,'#cbb16a')
for i,(key,title,subtitle) in enumerate([('before-grab','ДО · grab','Исходная открытая рука'),('before-grabbing','ДО · grabbing','Большой палец поверх тыла'),('p1-grab','ПОСЛЕ · grab','Тыльные пластины и суставы'),('p1-grabbing','ПОСЛЕ · grabbing','Четыре костяшки; палец скрыт')]):
 x=16+i*258;rect(x,88,246,670,'#121c15');text(x+12,119,title,18);text(x+12,142,subtitle,11,'#acbda5');img(key,200,x+23,153)
 text(x+12,371,'Увеличено ×5 · canvas40',11,'#cbb16a')
 for row,bg in enumerate(('#040b06','#e1e2d5')):
  y=389+row*85;rect(x+12,y,222,76,bg)
  for j,n in enumerate((32,40,48)):
   px=x+21+j*69;img(key,n,px,y+6);text(px+4,y+65,str(n)+' px',10,'#aebda6' if row==0 else '#31452e')
 text(x+12,580,'Карта · 32 / 40 / 48 px',11,'#cbb16a')
 capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
 parts.append(f'<svg x="{x+18}" y="595" width="210" height="112" viewBox="780 594 210 112"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
 for n,hx,hy,ax,ay in [(32,16,17,34,44),(40,20,21,103,66),(48,24,25,174,42)]:img(key,n,x+18+ax-hx,595+ay-hy)
 text(x+12,738,'Hotspot пары: (20,21) наcanvas40',10,'#aebda6')
rect(16,773,1004,81,'#121c15');text(30,797,'Утверждённый default · ориентир стали',12,'#cbb16a')
for j,n in enumerate((32,40,48)):img('default',n,32+j*77,808)
text(359,802,'Та же манжета и точка захвата в обоих состояниях.',13)
text(359,831,'Новая пара — artwork для оценки, без реализации drag.',12,'#acbda5')
text(24,878,'Малые PNG1:1 при100% просмотра. Карта — historical HTML capture с наложением, не live SDL.',11,'#acbda5')
text(24,897,'Скрытый большой палец не заменён поперечной накладкой на тыльной стороне.',11,'#cbb16a')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
for p in OUT.glob('*.svg'):ET.parse(p)
print(OUT/'presentation.png')
