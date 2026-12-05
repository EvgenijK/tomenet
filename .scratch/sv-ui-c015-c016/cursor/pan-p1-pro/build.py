#!/usr/bin/env python3
"""Scratch P1 study: new anatomical contours first, then articulated steel.
Run with Python; renders editable SVG using rsvg-convert. No native code.
"""
from pathlib import Path
from base64 import b64encode
import subprocess
import xml.etree.ElementTree as ET
OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]

OPEN='''M17 35 L16.45 30.7 C13.7 29.3 12.25 27.5 11.25 25.55
 C10.15 24.35 8.9 23.65 7.25 22.9 L5.7 21.35 L5.2 19.9
 Q5.1 19.1 5.9 18.8 L7.05 19.1 L8.65 20.35 L10.65 21.1 L11.8 21.1
 L11.95 18.9 L10.15 15.8 L9.65 13.4 L9.95 11.6 L10.65 10.0
 Q11.0 9.45 11.75 9.6 L12.4 10.3 L12.25 11.4 L11.8 12.6 L12.1 14
 L14.2 17.2 Q15.3 19 15.55 17.1 L14.2 13 L13.8 10.8 L14.2 8.4
 L15.05 6.75 Q15.5 6.1 16.25 6.3 Q17.1 6.55 17.1 7.5
 L16.45 9.2 L16.35 10.5 L17.5 13.25 L19 16.2 Q19.6 17.25 19.8 16.3
 L19.1 12.6 L19.4 10.1 L20.3 7.7 Q20.7 6.8 21.5 6.9
 Q22.55 7 22.55 8 L22.1 10.5 L22.5 12.7 L23.6 16.6 Q23.8 17.55 24.45 17.35
 L25 14.3 L26 12.3 Q26.5 11.4 27.4 11.65 Q28.1 12 27.95 12.8
 L27.05 14.7 L27 16.6 Q28.35 20.65 28 24.2 Q27.55 26.75 26.15 28.55
 L25.7 30.15 L26.8 34.05 Q22.1 35.8 17 35 Z'''
CLOSED='''M17 35 L16.45 30.7 Q13.9 29.5 12.3 27.8 L11.4 26
 Q10.1 25.1 9.6 23.9 L9.45 22.5 L9.6 20.85 Q9.8 20.2 10.55 20.25
 L11.15 20.65 L10.95 18.5 Q11 17.6 11.75 17.1 L14.1 15.7
 Q14.6 15.45 15.4 15.8 L16.5 14.8 Q17 14.4 17.8 14.55 L20.4 15.2
 L21.2 16.15 L22.7 16.35 L25 18 L25.3 19 L26.6 19.4 L28 21.3 L28.05 24
 Q27.5 26.2 26.15 28.55 L25.7 30.15 L26.8 34.05 Q22.1 35.8 17 35 Z'''

def path(d,fill,ident,stroke=None,width=.25):
    return f'<path id="{ident}" d="{d}" fill="{fill}"'+(f' stroke="{stroke}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"' if stroke else '')+'/>'
def line(d,ident,color='#34473b',width=.3):return path(d,'none',ident,color,width)
DEFS='''<defs>
<linearGradient id="metal" x1=".1" y1="0" x2=".85" y2=".8"><stop stop-color="#e8e8de"/><stop offset=".3" stop-color="#b6bfb3"/><stop offset=".67" stop-color="#8b998c"/><stop offset="1" stop-color="#66796c"/></linearGradient>
<linearGradient id="lit" x1="0" y1="0" x2="1" y2=".65"><stop stop-color="#f1eee3"/><stop offset=".3" stop-color="#d5d9ce"/><stop offset=".75" stop-color="#a5b0a3"/><stop offset="1" stop-color="#85978a"/></linearGradient>
<linearGradient id="dark" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#849487"/><stop offset="1" stop-color="#354d40"/></linearGradient>
<linearGradient id="back" gradientUnits="userSpaceOnUse" x1="13.5" y1="23" x2="27" y2="25"><stop stop-color="#98a799"/><stop offset=".18" stop-color="#e3e5d9"/><stop offset=".4" stop-color="#c1c9bc"/><stop offset=".68" stop-color="#839486"/><stop offset=".85" stop-color="#a7b3a3"/><stop offset="1" stop-color="#5b7162"/></linearGradient>
</defs>'''
def svg(body,desc):return '<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV P1 / articulated steel hand</title><desc>'+desc+'</desc>'+DEFS+'<g transform="rotate(-14 20 21)">'+body+'</g></svg>'
def render(src,n=None):
    dest=src.with_suffix('.png') if n is None else src.with_name(f'{src.stem}-{n}.png')
    args=['rsvg-convert',str(src),'-o',str(dest)]
    if n:args+=['-w',str(n),'-h',str(n)]
    subprocess.run(args,check=True)

# Fill-only gesture study: deliberately no reflected light or internal joints.
for name,d in [('grab',OPEN),('grabbing',CLOSED)]:
    (OUT/f'silhouette-{name}.svg').write_text(svg(path(d,'#121c16','contour'),'New right dorsal hand silhouette, hotspot20,21.'))
    for n in (32,40,48,240):render(OUT/f'silhouette-{name}.svg',n)
def uri(p):return 'data:image/'+('jpeg' if p.suffix=='.jpg' else 'png')+';base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="680" height="380"><rect width="680" height="380" fill="#e5e5da"/>']
for i,key in enumerate(('grab','grabbing')):
    parts.append(f'<image x="{20+330*i}" y="10" width="240" height="240" href="{uri(OUT/f"silhouette-{key}-240.png")}"/>')
    parts.append(f'<image x="{124+330*i}" y="290" width="32" height="32" href="{uri(OUT/f"silhouette-{key}-32.png")}"/>')
parts.append('</svg>');(OUT/'silhouettes.svg').write_text(''.join(parts));render(OUT/'silhouettes.svg')

# The underglove forms the silhouette. Metal boundaries are individual filled
# plates and asymmetric bevels, never a thick uniform stroked hand outline.
def plate(d,ident,shade=None,shine=None,fill='url(#lit)'):
    out=path(d,fill,ident)
    if shade:out+=path(shade,'url(#dark)',ident+'-return')
    if shine:out+=line(shine,ident+'-edge','#eeede1',.22)
    return out

def wrist():
    return (path('M16.4 29.7 Q20.9 31.15 25.85 29.45 L25.65 31.3 Q21.3 33 16.7 31.6 Z','#273d31','wrist-underlap')+
      plate('M16.75 30.6 Q21.5 31.9 25.8 30.05 L26.15 31.65 Q21.65 33.6 17.0 32.2 Z','wrist-upper-lame','M23.7 31.35 L25.8 30.5 L26.0 31.5 L23.9 32.25 Z','M17.1 30.95 Q21.2 32.0 25.45 30.55')+
      plate('M17.2 32.8 Q22 33.95 26.3 32.15 L26.6 33.85 Q22 35.5 17.25 34.7 Z','wrist-lower-lame','M24.3 33.2 L26.3 32.55 L26.6 33.8 L24.65 34.4 Z','M17.5 33.0 Q21.75 34.1 26 32.6',fill='url(#metal)')+
      line('M17.6 34.5 Q21 35.05 24.3 34.35','wrist-cut-edge','#adb9a7',.18))

grab=path(OPEN,'#2d4035','right-hand-underlay')
# Short distal plates turn toward the grip. Proximal segments flare to the
# metacarpals; each joint has a different axis, matching the new contour.
for ident,d,shade,shine in [
 ('index-distal','M10.55 10.75 L11.05 10.05 L11.65 10.0 L12.0 10.4 L11.85 11.3 L11.35 12.1 L10.15 11.7 Z','M11.55 10.2 L12 10.4 L11.85 11.3 L11.35 12.1 L11.1 11.7 Z','M10.55 10.8 L11.1 10.25 L11.55 10.2'),
 ('index-middle','M10.05 12.2 L11.45 12.55 L11.75 14.15 L12.2 15.05 L10.85 15.75 L10.35 14.6 Z','M11.35 12.8 L11.75 14.15 L12.2 15.05 L11.65 15.3 L11.15 14.2 Z','M10.3 12.55 L10.65 14.1'),
 ('index-proximal','M11.2 16.3 L12.75 15.7 L14.45 18.0 L15.1 19.25 L13.7 20.65 L12.55 19.4 Z','M12.6 16.15 L14.45 18 L15.1 19.25 L14.4 19.8 L13.7 18.2 Z','M11.65 16.55 L12.55 18.2'),
 ('middle-distal','M14.75 8.1 L15.3 7.0 Q15.65 6.55 16.2 6.75 L16.65 7.3 L16.05 8.8 L15.55 9.3 L14.45 8.95 Z','M16.1 6.9 L16.65 7.3 L16.05 8.8 L15.55 9.3 L15.45 8.9 Z','M15.05 7.85 L15.6 7.05'),
 ('middle-middle','M14.25 9.5 L15.85 9.85 L15.95 11.1 L16.75 12.95 L15.1 13.7 L14.4 11.9 Z','M15.65 10.05 L15.95 11.1 L16.75 12.95 L16.15 13.2 L15.4 11.55 Z','M14.65 9.85 L14.85 11.5'),
 ('middle-proximal','M15.45 14.15 L17.15 13.5 L18.9 16.8 L19.5 18.2 L17.65 19.2 L16.55 17.35 Z','M17.05 13.85 L18.9 16.8 L19.5 18.2 L18.7 18.55 L17.6 16.75 Z','M15.95 14.5 L16.9 16.5'),
 ('ring-distal','M20.15 8.8 L20.65 7.6 Q20.95 7.12 21.5 7.35 L22.05 7.8 L21.75 9.65 L20.1 9.5 Z','M21.5 7.5 L22.05 7.8 L21.75 9.65 L21.2 9.6 L21.5 8.2 Z','M20.45 8.75 L20.85 7.75'),
 ('ring-middle','M19.85 10.15 L21.6 10.3 L21.95 12.5 L22.35 13.7 L20.65 14.3 L19.75 12.4 Z','M21.3 10.5 L21.95 12.5 L22.35 13.7 L21.8 13.9 L20.95 11.6 Z','M20.1 10.6 L20.45 12.3'),
 ('ring-proximal','M20.85 14.85 L22.65 14.2 L23.6 17.4 L24.55 19.3 L22.75 20 L21.55 18.1 Z','M22.45 14.6 L23.6 17.4 L24.55 19.3 L23.75 19.6 L22.7 17.65 Z','M21.3 15.2 L21.9 17.2'),
 ('little-distal','M25.8 13.55 L26.55 12.25 Q26.9 11.9 27.35 12.05 L27.55 12.65 L26.7 14.2 Z','M27.3 12.25 L27.55 12.65 L26.7 14.2 L26.35 13.95 Z','M26.15 13.25 L26.75 12.55'),
 ('little-proximal','M25.35 14.6 L26.6 15.0 L26.55 17.2 L27.25 20.2 L25.55 21.1 L24.9 18.3 Z','M26.25 15.1 L26.55 17.2 L27.25 20.2 L26.6 20.5 L25.95 18.2 Z','M25.6 15.1 L25.35 17.5'),
]:grab+=plate(d,ident,shade,shine)

# Thumb is not a straight horizontal peg: distal plate, bent joint and the
# oblique proximal plate meet the web at different depths.
grab+=plate('M5.6 20.1 L6 19.3 L6.9 19.55 L8.15 20.65 L7.35 21.8 L6.0 21.05 Z','thumb-distal','M7 19.8 L8.15 20.65 L7.35 21.8 L7.1 21.25 Z','M5.95 19.75 L6.75 19.9')
grab+=plate('M8.05 22.15 L8.85 21.15 L10.7 21.85 L12.1 22.05 L13.35 24.35 L12.2 25.35 L10.8 24.05 Z','thumb-proximal','M11.85 22.45 L13.35 24.35 L12.2 25.35 L11.6 24.6 Z','M8.6 22.15 L10.45 22.8')

# A single longitudinal metacarpal shell belongs to the hand itself. Its
# silhouette is the actual ulnar/radial edge, not a floating closed badge.
grab+=path('M13.6 20.7 L17.15 19.15 L20.4 19.0 L24.3 20.35 L27.1 22.1 L27.5 24.1 Q26.8 27.35 25.2 29.65 Q21.1 31.35 16.9 29.9 Q14.35 28.1 12.85 25.2 Z','url(#back)','metacarpal-shell')
grab+=path('M24.3 20.35 L27.1 22.1 L27.5 24.1 Q26.8 27.35 25.2 29.65 L23.4 30.2 L24.6 26.65 L25.0 23.25 Z','url(#dark)','ulnar-return')
grab+=path('M13.6 20.7 L14.45 22.0 L14.0 24.8 Q15.2 27.7 17.25 29.6 L16.9 29.9 Q14.35 28.1 12.85 25.2 Z','#829584','radial-bevel')
# Broad, overlapping knuckle lames; only the leading lips are specular.
grab+=plate('M13.45 20.0 L15.4 18.8 L17.5 19.2 L18.0 20.55 L15.3 21.75 L13.7 21.65 Z','index-mcp','M15.3 21.0 L18.0 20.55 L17.4 21.35 L15.3 21.75 L13.7 21.65 Z','M13.9 20.2 L15.4 19.25 L16.8 19.55')
grab+=plate('M17.65 18.45 L19.45 17.95 L21.65 18.95 L22.15 20.65 L19.6 21.25 L17.7 20.6 Z','middle-mcp','M19.6 20.7 L22.15 20.65 L21.6 21.4 L19.6 21.25 L17.7 20.6 Z','M18.15 18.8 L19.5 18.5 L21.1 19.25')
grab+=plate('M21.8 19.25 L23.9 19.25 L25.5 20.7 L25.4 22.15 L23.0 21.9 L21.95 21.1 Z','ring-mcp','M23.1 21.25 L25.4 22.15 L24.7 22.6 L23 21.9 L21.95 21.1 Z','M22.25 19.65 L23.7 19.7 L24.65 20.45',fill='url(#metal)')
grab+=plate('M25.55 21.2 L26.8 21.45 L27.5 22.8 L27.05 24.1 L25.45 23.25 Z','little-mcp',None,'M25.9 21.65 L26.65 21.95',fill='url(#metal)')
# Shallow longitudinal ribs are connected to load-bearing knuckles.
grab+=path('M17.9 21.65 C18.15 23.6 19.15 26.7 19.6 28.7 L18.9 27.9 C18.15 25.5 17.6 23.4 17.9 21.65 Z','#768c7b','radial-flute')
grab+=line('M18.05 21.8 C18.45 24.3 19.4 27.05 19.6 28.7','radial-rib','#e9eade',.18)
grab+=path('M22.25 22.1 C22.9 24.8 23.1 27 22.5 29.1 L22.2 28.1 Q22.7 25.6 22.25 22.1 Z','#546d5b','ulnar-flute')
grab+=line('M22.45 22.4 Q23.25 26.6 22.5 29.1','ulnar-rib','#bec9b8',.18)+wrist()

# Closed hand: side of the thumb is drawn FIRST. It disappears beneath the
# index/radial shell, so the occluded phalanges cannot appear on the dorsum.
grabbing=path(CLOSED,'#2d4035','right-hand-underlay')
grabbing+=plate('M9.9 21.0 L10.55 20.8 L11.8 21.6 L13.45 24.2 L12.0 26.25 L10.8 24.7 L10.0 23.35 Z','thumb-visible-radial-side','M11.25 21.9 L13.45 24.2 L12 26.25 L11.25 25.25 L11.75 23.9 Z','M10.2 21.45 L10.65 22.9',fill='url(#metal)')
grabbing+=line('M10.55 23.8 L11.45 23.3','thumb-side-joint','#263d30',.3)
# Four unequal dorsal proximal segments, with a descending knuckle arc.
grabbing+=plate('M11.5 18.6 L12.3 17.65 L14.5 16.2 L15.3 16.35 L16.5 19.05 L16.2 21.65 L13.85 24.7 L12.3 23.6 Z','index-flexed','M15.1 16.75 L16.5 19.05 L16.2 21.65 L13.85 24.7 L13.5 23.4 L15.15 21.25 L15.45 19.25 Z','M11.9 18.55 L14.5 16.7 L15.0 16.85')
grabbing+=plate('M15.95 16.35 L17.1 15.0 L18 15.1 L20.1 15.75 L21.2 18.25 L20.8 21.1 L18.9 23.0 L16.6 21.85 L17.0 19.0 Z','middle-flexed','M19.6 15.85 L20.1 15.75 L21.2 18.25 L20.8 21.1 L18.9 23 L18.65 21.9 L19.75 20.1 L20 18.35 Z','M16.5 16.35 L17.3 15.55 L19.4 16.05')
grabbing+=plate('M21.25 16.75 L22.6 16.9 L24.5 18.25 L25.15 20.6 L24.15 23.3 L21.5 23.8 L20.9 21.7 L21.65 19.0 Z','ring-flexed','M23.8 18.1 L24.5 18.25 L25.15 20.6 L24.15 23.3 L23.45 23.35 L24.05 20.9 Z','M21.7 17.2 L22.55 17.4 L23.75 18.25',fill='url(#metal)')
grabbing+=plate('M25.5 19.5 L26.4 19.9 L27.6 21.5 L27.65 23.8 L26.25 26.0 L24.45 24.4 L25.5 22.25 Z','little-flexed','M26.85 21.2 L27.6 21.5 L27.65 23.8 L26.25 26.0 L25.95 24.95 L26.8 23.4 Z','M25.85 20.1 L26.8 21.2',fill='url(#metal)')
# Oblique lower edges of proximal plates overlap the shorter dorsal shell.
# No band representing a thumb crosses the back.
grabbing+=path('M13.5 24.7 L16.0 22.6 L18.85 23.5 L21.05 22.5 L24.15 24.0 L26.45 26.15 L25.2 29.65 Q21.1 31.35 16.9 29.9 Q14.8 28.2 13.5 24.7 Z','url(#back)','compressed-metacarpal-shell')
grabbing+=path('M24.15 24 L26.45 26.15 L25.2 29.65 L23.4 30.2 L24.6 27.15 Z','url(#dark)','ulnar-return')
grabbing+=path('M13.5 24.7 L14.35 25.2 Q15.2 27.7 17.25 29.6 L16.9 29.9 Q14.8 28.2 13.5 24.7 Z','#829584','radial-bevel')
grabbing+=line('M13.85 24.8 L16.05 23.05 L18.8 23.9','index-lower-lip','#eef0e1',.25)
grabbing+=line('M19.3 23.85 L21.1 23.0 L23.9 24.4','ring-lower-lip','#c9d3c0',.22)
grabbing+=path('M18.1 24.5 Q18.65 27.4 19.6 28.7 L18.9 28.1 Q18.15 26.5 18.1 24.5 Z','#768c7b','radial-flute')
grabbing+=line('M18.25 24.8 Q18.8 27.2 19.6 28.7','radial-rib','#e9eade',.18)
grabbing+=path('M22.4 24.5 Q23.1 27.3 22.5 29.1 L22.2 28.1 Q22.65 26.7 22.4 24.5 Z','#546d5b','ulnar-flute')
grabbing+=line('M22.6 24.85 Q23.1 27.7 22.5 29.1','ulnar-rib','#bec9b8',.18)+wrist()

for key,body in [('grab',grab),('grabbing',grabbing)]:
    (OUT/f'p1-{key}.svg').write_text(svg(body,'Right dorsal articulated gauntlet; shared hotspot20,21. Thumb side may be visible; its palmar portion is occluded. Prototype only.'))
    (OUT/f'before-{key}.svg').write_text((OUT.parent/f'pan-p1-redesign/p1-{key}.svg').read_text())
(OUT/'default.svg').write_text((OUT.parent/'forged-head-vector/forged-head.svg').read_text())
for key in ('p1-grab','p1-grabbing','before-grab','before-grabbing','default'):
    for n in (32,40,48,240):render(OUT/f'{key}.svg',n)

parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1040" height="1000"><rect width="1040" height="1000" fill="#0d160f"/>']
def text(x,y,s,n=13,c='#dce1d4'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def img(stem,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{stem}-{n}.png")}"/>')
text(24,37,'P1 / сочленённая стальная перчатка',27)
text(24,64,'Компактный жест · изменённые оси фаланг · большой палец сбоку и под кистью',14,'#c7b174')
for i,(key,title) in enumerate([('grab','Открытая кисть / grab'),('grabbing','Захват / grabbing')]):
    x=20+i*330;rect(x,86,314,337,'#142019');text(x+15,114,title,19);img('p1-'+key,240,x+34,124);text(x+15,405,'Увеличение ×6 · canvas 40',12,'#b7bea8')
rect(686,86,334,337,'#d9ddcf');text(704,114,'Геометрия без бликов',18,'#263d2d')
for i,key in enumerate(('grab','grabbing')):
    render(OUT/f'silhouette-{key}.svg',160)
    img('silhouette-'+key,160,690+i*160,126);img('silhouette-'+key,32,749+i*160,316)
text(704,300,'×4',12,'#3d523c');text(864,300,'×4',12,'#3d523c');text(704,378,'Чёрные формы: крупно и 32 px',12,'#3d523c');text(704,404,'Один hotspot: (20,21) / canvas 40',12,'#3d523c')
text(24,454,'Реальный размер 1:1 · 32 / 40 / 48 px в каждой группе',18)
capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for row,(label,bg) in enumerate([('Тёмный UI','#061009'),('Светлая поверхность','#e0e2d5'),('Карта · исторический HTML capture',None)]):
    y=476+row*108;text(24,y+18,label,12,'#b6c1aa')
    for i,key in enumerate(('grab','grabbing')):
        x=320+i*344
        if bg:rect(x,y,324,91,bg)
        else:parts.append(f'<svg x="{x}" y="{y}" width="324" height="91" viewBox="780 594 324 91"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
        for j,n in enumerate((32,40,48)):
            px=x+33+j*103;img('p1-'+key,n,px,y+10);text(px+1,y+77,str(n)+' px',11,'#263d2d' if row==1 else '#d8dfcc')
text(340,804,'grab',12,'#c7b174');text(684,804,'grabbing',12,'#c7b174')
rect(20,824,1000,122,'#152119');text(34,848,'Предыдущая конструкция → новая · реальный размер 40 px',13,'#c7b174')
for i,key in enumerate(('grab','grabbing')):
    x=40+i*293;text(x,875,key,12);img('before-'+key,40,x+105,867);text(x+159,892,'→',20);img('p1-'+key,40,x+190,867)
text(690,875,'Утверждённая сталь / default',12);img('default',40,920,865)
text(34,930,'Новые силуэты и пластины. Большой палец не пересекает тыльную поверхность.',12)
text(24,974,'Прототип для оценки. PNG 1:1 при 100% просмотра. Карта — наложение, не live/native.',12,'#aebba3')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
for f in OUT.glob('*.svg'):ET.parse(f)
print(OUT/'presentation.png')
