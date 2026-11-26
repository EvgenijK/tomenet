#!/usr/bin/env python3
"""Throwaway artwork: does a newly constructed dorsal hand read at 32 px?
One pair, not alternative designs. Run: python <this file>. Requires rsvg-convert.
"""
from pathlib import Path
from base64 import b64encode
import subprocess
import xml.etree.ElementTree as ET

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
DEFS='''<defs>
<linearGradient id="steel" x1="0" y1="0" x2=".85" y2="1"><stop stop-color="#e8e8db"/><stop offset=".5" stop-color="#b2bbad"/><stop offset="1" stop-color="#77877a"/></linearGradient>
<linearGradient id="face" x1="0" y1="0" x2=".8" y2=".7"><stop stop-color="#f0eee1"/><stop offset=".4" stop-color="#c7cec0"/><stop offset="1" stop-color="#9aa89a"/></linearGradient>
<linearGradient id="edge" x1="0" y1="0" x2="1" y2="1"><stop stop-color="#849286"/><stop offset="1" stop-color="#465b4c"/></linearGradient>
</defs>'''
def p(d,fill,ident,stroke=None,width=.55):
    return f'<path id="{ident}" d="{d}" fill="{fill}"'+(f' stroke="{stroke}" stroke-width="{width}" stroke-linejoin="round" stroke-linecap="round"' if stroke else '')+'/>'
def seam(d,ident,width=.5):return p(d,'none',ident,'#405448',width)
def light(d,ident,width=.4):return p(d,'none',ident,'#efeee1',width)

# Thumb remains on the left of a right hand viewed dorsally. The whole hand,
# including wrist, turns 18 degrees; pose changes never move the hotspot.
OPEN='M17.2 34.5 L17 30.8 C13.7 28.6 11.4 25.2 9.6 22.1 L6.5 18.3 Q5.2 16.8 6.4 15.6 Q7.3 14.8 8.6 15.9 L12.1 19.1 Q12.8 19.8 13 18.4 L11.9 12.7 L11.8 8.4 Q11.85 6.9 13.1 6.7 Q14.5 6.6 14.8 8.3 L15.2 12.1 L16.4 16.7 L17 16.3 L16.7 10.4 L17 5.5 Q17.2 4 18.5 4 Q19.9 4.1 20 5.7 L20 10.5 L20.5 15.9 L21.2 16.1 L22 10.6 L22.7 6.8 Q23 5.4 24.2 5.7 Q25.5 5.9 25.3 7.5 L24.8 11.8 L24.7 17.5 L25.4 18 L27 13.1 L28.1 10.4 Q28.7 9.1 29.8 9.7 Q30.9 10.2 30.4 11.8 L29.1 16.8 L28.6 23.5 Q28.1 27.8 25 30.4 L24.7 34.3 Q21 35.1 17.2 34.5 Z'
CLOSED='M17.2 34.5 L17 30.8 Q12.8 28.8 11.6 25 Q10.8 22.9 11 19 L11.4 16.5 Q11.7 14.3 13.4 13.8 Q15.1 13.3 16.3 14.2 Q17.1 12.7 18.8 12.7 Q20.5 12.6 21.4 13.8 Q23 13.2 24.5 14.3 Q25.3 14.8 25.7 15.7 Q27.5 15.9 28.1 17.6 Q29.4 21.7 27.9 25.7 Q26.9 28.4 25 30.4 L24.7 34.3 Q21 35.1 17.2 34.5 Z'

def wrist():
    # Narrow overlapping wrist lames, no detached pedestal/cuff.
    return (p('M16.7 29.3 Q20.7 30.4 25.5 28.9 L25 31.5 Q21.3 33 17.1 31.6 Z','url(#edge)','wrist-underlap')+
      p('M17 30.3 Q21 31.5 25.2 30 L24.9 32.3 Q21.2 33.6 17.2 32.5 Z','url(#steel)','wrist-lame')+
      light('M17.2 30.6 Q21 31.6 24.8 30.45','wrist-lip')+
      p('M17.3 33 Q21 34 24.7 32.9 L24.6 34.2 Q21 35 17.4 34.3 Z','#8b9b8c','wrist-end'))

grab=p(OPEN,'url(#steel)','hand-silhouette','#2d4034',.65)
# Long finger plates are tapered and segmented at functional joints. Their
# overlap is expressed by one dark lip, not bright borders around every piece.
fingers=[
 ('index','M12.35 8.5 Q12.3 7.3 13.2 7.25 Q14.1 7.3 14.25 8.5 L14.6 11.7 L12.55 12.25 Z','M12.6 13 L14.85 12.4 L16.05 17.6 L13.6 18.4 Z','M12.6 12.5 L14.75 12','M13.1 7.9 L13.25 10.9'),
 ('middle','M17.5 5.7 Q17.6 4.55 18.45 4.6 Q19.35 4.6 19.4 5.8 L19.4 9.7 L17.35 9.8 Z','M17.35 10.6 L19.5 10.45 L20 16.6 L17.6 17 Z','M17.2 10.2 L19.65 10.1','M18.0 5.5 L18 8.9'),
 ('ring','M23.25 7 Q23.4 6.2 24.1 6.3 Q24.9 6.4 24.7 7.6 L24.2 10.75 L22.6 10.45 Z','M22.45 11.25 L24.2 11.6 L24.15 18 L21.7 17.4 Z','M22.5 10.85 L24.35 11.2','M23.55 7.15 L23.1 9.7'),
 ('little','M28.6 10.7 Q29 10 29.65 10.35 Q30.05 10.55 29.8 11.6 L28.8 15.3 L27.1 14.75 Z','M26.9 15.5 L28.6 16.1 L28.1 21 L25.7 20 Z','M26.95 15.1 L28.85 15.7','M29 10.85 L28.15 13.6')]
for name,distal,proximal,joint,shine in fingers:
    grab+=p(distal,'url(#face)',name+'-distal')+p(proximal,'url(#face)',name+'-proximal')+seam(joint,name+'-joint',.55)+light(shine,name+'-light',.38)
grab+=p('M7 16.25 Q7.4 15.9 8.15 16.55 L10.2 18.4 L8.7 19.5 L6.9 17.6 Q6.4 16.8 7 16.25 Z','url(#face)','thumb-distal')
grab+=p('M9.25 20.1 L10.8 18.95 L13.55 21.7 L14 25.5 Q11.4 23.5 9.25 20.1 Z','url(#steel)','thumb-proximal')+seam('M8.9 19.7 L10.5 18.7','thumb-joint',.6)
# Articulated knuckle bridge is an asymmetric continuous ridge, not caps.
grab+=p('M13.4 19.1 L16.7 17.5 L20.3 17 L24.6 18.5 L27.5 21.2 L26.7 22.6 L23.6 20.2 L20.2 19.1 L17 19.6 L14.6 21.1 Z','url(#face)','knuckle-bridge')
grab+=seam('M14.55 21.15 L17.1 19.9 L20.2 19.5 L23.4 20.6 L26.45 22.8','knuckle-underlap',.6)
grab+=p('M14.8 21.7 L20.2 20.1 L23.2 21.2 L22.5 28.8 L18.3 30.1 Q15.9 27.8 14.8 21.7 Z','url(#face)','dorsal-radial-plane')
grab+=p('M23.2 21.2 L26.9 23.7 Q26.4 27.1 24.2 29.4 L22.5 28.8 Z','url(#edge)','dorsal-ulnar-plane')
grab+=light('M15.15 22.1 L17.5 21.2 L19.9 20.65','back-crease-light',.45)
grab+=seam('M23.2 21.65 L22.7 27.7','back-ridge-shadow',.45)
grab+=p('M13.6 22.5 Q14.7 27.4 17.5 29.8 L17 30.6 Q13.1 28.3 11.6 24.7 Z','#697d6d','radial-return')
grab+=wrist()

grabbing=p(CLOSED,'url(#steel)','hand-silhouette','#2d4034',.65)
# Four knuckles on one shallow arch. The lower ends merge into the dorsal
# surface; there are no closed oval caps and no transverse dorsal thumb.
grabbing+=p('M11.9 17 Q12.1 14.9 13.55 14.5 L15.8 15.1 L16.6 17.9 L15.3 20 L11.7 20.7 Z','url(#face)','index-knuckle-plane')
grabbing+=p('M16.7 14.9 Q17.7 13.2 19 13.35 L20.7 14.4 L21.4 17.2 L20.4 19.2 L16.5 19.5 Z','url(#face)','middle-knuckle-plane')
grabbing+=p('M21.35 14.6 Q23.3 13.9 24.6 15.5 L25.5 18.2 L24.4 20.4 L21.2 19.6 Z','url(#steel)','ring-knuckle-plane')
grabbing+=p('M25.5 16.4 Q27.35 16.7 27.65 18.6 L27.9 21.4 L25.1 22.2 L24.9 20.6 L26 18.5 Z','url(#edge)','little-knuckle-plane')
grabbing+=seam('M15.9 15.3 L16.4 17.6 L15.6 19.5','index-middle-joint',.6)
grabbing+=seam('M21 14.9 L21.6 17.3 L20.9 19.1','middle-ring-joint',.55)
grabbing+=seam('M25 16.1 L25.9 18.3 L25.2 20.2','ring-little-joint',.55)
grabbing+=light('M12.4 16.7 Q12.75 15.2 13.7 15.15 L15.1 15.6','index-crown',.5)
grabbing+=light('M17.1 14.9 Q18 13.9 18.9 13.95 L20.15 14.65','middle-crown',.5)
grabbing+=light('M22 15.1 Q23.2 14.95 24.1 16.1','ring-crown',.4)
# Bent MCPs compress the longitudinal back, with a diagonal overlap line.
grabbing+=p('M12.3 21.4 L16.1 20.4 L20.5 20 L24.2 21.2 L26.6 23.1 L25.6 25 L22.9 23.2 L19.2 22.4 L15.8 23.2 L13.2 23.9 Z','url(#steel)','flexed-knuckle-underlap')
grabbing+=seam('M13.3 24.1 L16 23.45 L19.2 22.8 L22.8 23.6 L25.35 25.35','flexion-seam',.65)
grabbing+=p('M13.8 24.5 L19.3 23.4 L22.8 24.3 L22.5 28.8 L18.3 30.1 Q15.6 28.3 13.8 24.5 Z','url(#face)','dorsal-radial-plane')
grabbing+=p('M22.8 24.3 L26 25.9 Q25.4 28.1 24.2 29.4 L22.5 28.8 Z','url(#edge)','dorsal-ulnar-plane')
grabbing+=p('M11.7 22.2 Q12.8 27.2 17.5 29.8 L17 30.6 Q12.6 28.5 11.7 24.6 Z','#697d6d','radial-return')
grabbing+=light('M14.5 24.85 L19.25 23.95','back-crease-light',.4)+wrist()

def svg(body,desc):return '<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV P1 redesign</title><desc>'+desc+'</desc>'+DEFS+'<g transform="rotate(-18 20 21)">'+body+'</g></svg>'
for key,body,outline in [('grab',grab,OPEN),('grabbing',grabbing,CLOSED)]:
    (OUT/f'p1-{key}.svg').write_text(svg(body,'Dorsal right gauntlet; hotspot20,21. Thumb hidden behind fist in grabbing. Scratch artwork only.'))
    (OUT/f'silhouette-{key}.svg').write_text(svg(p(outline,'#111914','silhouette','#111914',.65),'Gesture study, same silhouette, no lighting.'))
    (OUT/f'before-{key}.svg').write_text((OUT.parent/f'pan-p1-refined/p1-{key}.svg').read_text())
(OUT/'default.svg').write_text((OUT.parent/'forged-head-vector/forged-head.svg').read_text())
def render(src,n=None):
    dest=src.with_suffix('.png') if n is None else src.with_name(f'{src.stem}-{n}.png')
    args=['rsvg-convert',str(src),'-o',str(dest)]
    if n:args+=['-w',str(n),'-h',str(n)]
    subprocess.run(args,check=True)
for stem in ('p1-grab','p1-grabbing','silhouette-grab','silhouette-grabbing','before-grab','before-grabbing','default'):
    for n in (32,40,48,160,240):render(OUT/f'{stem}.svg',n)
def uri(p):return 'data:image/'+('jpeg' if p.suffix=='.jpg' else 'png')+';base64,'+b64encode(p.read_bytes()).decode()
parts=['<svg xmlns="http://www.w3.org/2000/svg" width="1040" height="1000"><rect width="1040" height="1000" fill="#0d160f"/>']
def text(x,y,s,n=13,c='#dce1d4'):parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" font-size="{n}" fill="{c}">{s}</text>')
def rect(x,y,w,h,c):parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="#384936"/>')
def img(stem,n,x,y):parts.append(f'<image x="{x}" y="{y}" width="{n}" height="{n}" href="{uri(OUT/f"{stem}-{n}.png")}"/>')
text(24,37,'P1 / новая конструкция латной кисти',27)
text(24,64,'Правая рука с тыла · grab → grabbing · большой палец кулака скрыт',14,'#c7b174')
for i,(key,title) in enumerate([('grab','Открытая кисть / grab'),('grabbing','Захват / grabbing')]):
    x=20+i*330;rect(x,86,314,337,'#142019');text(x+15,114,title,19);img('p1-'+key,240,x+34,124);text(x+15,405,'Увеличение ×6 · canvas 40',12,'#b7bea8')
rect(686,86,334,337,'#d9ddcf');text(704,114,'Сначала жест / силуэт',18,'#263d2d')
for i,key in enumerate(('grab','grabbing')):
    img('silhouette-'+key,160,690+i*160,126)
    img('silhouette-'+key,32,749+i*160,316)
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
rect(20,824,1000,122,'#152119');text(34,848,'Было → стало · реальный размер 40 px',13,'#c7b174')
for i,key in enumerate(('grab','grabbing')):
    x=40+i*293;text(x,875,key,12);img('before-'+key,40,x+105,867);text(x+159,892,'→',20);img('p1-'+key,40,x+190,867)
text(690,875,'Утверждённая сталь / default',12);img('default',40,920,865)
text(34,930,'Новый контур кисти, общая дуга костяшек и узкое запястье. Большой палец кулака скрыт.',12)
text(24,974,'Прототип для оценки. Малые PNG 1:1 при 100% просмотра. Карта — наложение, не live/native.',12,'#aebba3')
(OUT/'presentation.svg').write_text(''.join(parts)+'</svg>');render(OUT/'presentation.svg')
for f in OUT.glob('*.svg'):ET.parse(f)
print(OUT/'presentation.png')
