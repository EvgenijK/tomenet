#!/usr/bin/env python3
"""Scratch grab/grabbing cursor pairs P1/P2. Build only, no client writes."""
from pathlib import Path
from base64 import b64encode
import subprocess

OUT=Path(__file__).resolve().parent
ROOT=OUT.parents[3]
DEFS='''<defs>
<linearGradient id="steel" gradientUnits="userSpaceOnUse" x1="9" y1="9" x2="29" y2="29"><stop stop-color="#edf0e1"/><stop offset=".24" stop-color="#c9d2c0"/><stop offset=".48" stop-color="#a4b09d"/><stop offset=".69" stop-color="#d9dece"/><stop offset="1" stop-color="#758b74"/></linearGradient>
<linearGradient id="cuff" x1="0" y1="0" x2="1" y2=".3"><stop stop-color="#7f927a"/><stop offset=".25" stop-color="#e8ecdc"/><stop offset=".6" stop-color="#bbc8b0"/><stop offset="1" stop-color="#5b745e"/></linearGradient>
<linearGradient id="arrow" x1="0" y1="0" x2="1" y2=".6"><stop stop-color="#f1f1e4"/><stop offset=".32" stop-color="#c8d1bc"/><stop offset=".65" stop-color="#8d9e84"/><stop offset="1" stop-color="#c3d0b7"/></linearGradient>
</defs>'''
OPEN='''M14 30 C12 28 10 25 9 22 L6.5 18.5 C5 16 7 14.6 8.6 16 L12 19.2 L10.8 10 C10.3 7.5 13.2 6.9 13.9 9.1 L15.4 16 L15.5 5.8 C15.5 3.4 18.7 3.4 18.9 5.8 L19.4 15.3 L20.8 7 C21.2 4.6 24.3 5.2 24 7.6 L23.4 17 L26.1 11 C26.9 9 29.7 10.1 29.1 12.2 L27.7 23.5 C27.3 26.3 26.8 28.4 25.4 30 L26.2 34 H14.2 Z'''
CLOSED='''M14 29 C11 27 9 24.4 9 20 L9 16 C9 13 12.5 12.3 14 14 C14 11.3 17.3 10.7 18.7 12.5 C20.1 10.7 23.2 11.4 23.4 13.6 C25.4 12.4 28 13.8 28 16.3 V23 C28 26 26.7 28.5 25 30 L26 34 H14 Z'''


def gauntlet(closed):
    silhouette=CLOSED if closed else OPEN
    art=f'<path d="{silhouette}" fill="url(#steel)" stroke="#2c4134" stroke-width=".9" stroke-linejoin="round"/>'
    if closed:
        art+='''<path d="M14 14 V18 M18.7 12.8 V18 M23.4 14 V19" fill="none" stroke="#647d65" stroke-width=".6" stroke-linecap="round"/>
<path d="M10.4 15 Q11.7 13.6 13.2 15 M15.1 13.2 Q16.3 12.4 17.8 13.4 M19.8 13 Q21 12.6 22.4 14 M24.4 14.9 Q25.8 14.3 27 16" fill="none" stroke="#e9eddb" stroke-width=".45" stroke-linecap="round"/>
<path d="M10.2 19 C11 17.7 12.7 17.7 14.2 18.6 L20.2 21.3 C22 22.2 21 25 19.2 24.7 L14.5 23 C13 24 12 25 12.2 26" fill="url(#cuff)" stroke="#5d765f" stroke-width=".65" stroke-linejoin="round"/>
<path d="M11.2 19 Q12.1 18.5 13.4 19.2 L19.5 21.8" fill="none" stroke="#f0efdf" stroke-width=".35" stroke-linecap="round"/>'''
    else:
        art+='''<path d="M12.2 10.4 L13 14 M17 6.6 L17.4 13 M22.1 7.7 L21.7 14 M27.4 12 L26.3 17" fill="none" stroke="#eef0df" stroke-width=".5" stroke-linecap="round"/>
<path d="M11.3 12.8 L13.9 12.3 M15.7 10.2 L18.8 10 M20.1 12 L23.5 12.3 M25.4 15.4 L28.4 16.2" fill="none" stroke="#647b62" stroke-width=".55"/>
<path d="M14.3 19 Q19.8 16.8 25 19.8 L24.3 25.1 Q19.8 28.3 14.5 25 Z" fill="url(#cuff)" stroke="#687e65" stroke-width=".65"/>
<path d="M15.2 19.6 Q19.7 18.2 24.2 20.3 M14.9 24.8 Q19.3 26.5 23.6 24.9" fill="none" stroke="#e4e9d5" stroke-width=".4"/>
<path d="M7.4 17.1 L11.2 21 M11.6 22.4 Q12.2 25.4 14.2 27" fill="none" stroke="#e4e9d6" stroke-width=".45" stroke-linecap="round"/>'''
    art+='''<path d="M13.5 29.9 Q20 31.4 26.2 29.9 L26.8 35 Q20 36.1 13.6 35 Z" fill="url(#cuff)" stroke="#304635" stroke-width=".85"/>
<path d="M14.2 30.8 Q20 32 25.7 30.8 M14.2 34.1 Q20 35.1 26 34.1" fill="none" stroke="#dfe6d1" stroke-width=".4"/>
<path d="M15.7 32.1 L15.9 33.7 M24.1 32.1 L24.3 33.7" stroke="#71856a" stroke-width=".45"/>'''
    return art


def compass(closed):
    arm='''<path d="M20 4.8 L25 10.6 H21.8 V15.6 H18.2 V10.6 H15 Z" fill="url(#arrow)" stroke="#2c4333" stroke-width=".7" stroke-linejoin="round"/>
<path d="M20 6.1 L20 14.8 M16.4 10 L20 6.1" fill="none" stroke="#eaf0dd" stroke-width=".4"/>'''
    arrows=''.join(f'<g transform="rotate({angle} 20 20)">{arm}</g>' for angle in (0,90,180,270))
    if not closed:
        return arrows
    return f'''<g transform="translate(20 20) scale(.78) translate(-20 -20)">{arrows}</g><path d="M20 16.5 L23.5 20 L20 23.5 L16.5 20 Z" fill="url(#cuff)" stroke="#2c4333" stroke-width=".8"/><path d="M17.5 20 L20 17.5 L22.5 20" fill="none" stroke="#e9eed9" stroke-width=".4"/>'''


forms={'p1-grab':gauntlet(False),'p1-grabbing':gauntlet(True),
       'p2-grab':compass(False),'p2-grabbing':compass(True)}


def render(source,target,size=None):
    args=['rsvg-convert',str(source),'-o',str(target)]
    if size:args+=['-w',str(size),'-h',str(size)]
    subprocess.run(args,check=True)


for key,art in forms.items():
    svg=OUT/f'{key}.svg'
    hotspot='20,21' if key.startswith('p1') else '20,20'
    svg.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="40" height="40" viewBox="0 0 40 40"><title>TomeNET SV grab prototype — {key}</title><desc>Pair state {key}; hotspot {hotspot}. Scratch artwork, not a native feature.</desc>{DEFS}{art}</svg>')
    for size in (32,40,48,200):render(svg,OUT/f'{key}-{size}.png',size)


def uri(path):
    kind='jpeg' if path.suffix=='.jpg' else 'png'
    return f'data:image/{kind};base64,'+b64encode(path.read_bytes()).decode()


parts=['''<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="892"><rect width="1000" height="892" fill="#0b130e"/>
<style>text{font-family:DejaVu Sans,sans-serif;fill:#dedfcf;font-size:13px}.sub{fill:#c9af66;font-size:12px}.small{fill:#aebaa3;font-size:11px}</style>
<text x="24" y="38" style="font-size:26px">TomeNET SV / захват и перетаскивание</text>
<text x="24" y="65" class="sub">Два направления · парные состояния · неизменная точка захвата</text>''']


def png(key,size,x,y):
    parts.append(f'<image x="{x}" y="{y}" width="{size}" height="{size}" href="{uri(OUT/f"{key}-{size}.png")}"/>')


capture=ROOT/'.scratch/sv-c012/browser-visual/html-wide-final.jpg'
for i,(prefix,title,note) in enumerate([
    ('p1','P1 · Латная перчатка','Рекомендую: жест захвата узнаётся по руке.'),
    ('p2','P2 · Указатель движения','Компактнее; может напоминать resize/move.'),
]):
    x=16+i*492
    parts.append(f'<rect x="{x}" y="86" width="476" height="742" fill="#111b14" stroke="#3e4b34"/>')
    parts.append(f'<text x="{x+14}" y="118" style="font-size:20px">{title}</text>')
    for state,offset,label in [('grab',14,'До захвата'),('grabbing',252,'Перетаскивание')]:
        px=x+offset;key=f'{prefix}-{state}'
        parts.append(f'<text x="{px+8}" y="148" class="sub">{label}</text>')
        png(key,200,px+5,155)
        parts.append(f'<text x="{px+8}" y="376" class="small">Увеличено ×5</text>')
        for row,bg in enumerate(('#040a06','#e1e2d5')):
            y=395+row*91
            parts.append(f'<rect x="{px}" y="{y}" width="210" height="80" fill="{bg}" stroke="#3e4b34"/>')
            for j,size in enumerate((32,40,48)):
                sx=px+9+j*64;png(key,size,sx,y+6)
                color='#aebaa3' if row==0 else '#344731'
                parts.append(f'<text x="{sx+3}" y="{y+70}" style="fill:{color};font-size:10px">{size} px</text>')
        parts.append(f'<text x="{px+2}" y="604" class="sub">На карте · 40 px</text>')
        parts.append(f'<svg x="{px}" y="621" width="210" height="112" viewBox="780 594 210 112"><image width="1932" height="1208" href="{uri(capture)}"/></svg>')
        hx,hy=20,(21 if prefix=='p1' else 20)
        png(key,40,px+105-hx,621+56-hy)
    parts.append(f'<text x="{x+14}" y="777" class="small">{note}</text>')
    hot='(20,21)' if prefix=='p1' else '(20,20)'
    parts.append(f'<text x="{x+14}" y="803" class="small">Canvas 40 · hotspot {hot} в обоих состояниях</text>')
parts.append('''<text x="24" y="855" class="small">PNG 32/40/48 показаны 1:1 при 100% просмотра; карта — historical HTML capture.</text>
<text x="24" y="879" class="sub">Прототипы для выбора. В клиент не встроено; способы включения grab/grabbing ещё не утверждены.</text></svg>''')
sheet=OUT/'presentation.svg';sheet.write_text(''.join(parts));render(sheet,OUT/'presentation.png')
panels=''
for key,title,hy in [('P1','Латная перчатка',17),('P2','Указатель движения',16)]:
    low=key.lower()
    panels+=f'''<section data-key="{key}" hidden><h1>{key} · {title}</h1><p>Зажми мышь на карте и потяни. Открытый курсор сменится на захват.</p><div class="map" style="--grab:url('{low}-grab-32.png') 16 {hy},grab;--grabbing:url('{low}-grabbing-32.png') 16 {hy},grabbing;background-image:url('{uri(capture)}')"></div><p class="state">Можно захватить</p></section>'''
html='''<!doctype html><html lang="ru"><meta charset="utf-8"><title>SV — прототип перетаскивания</title>
<style>*{box-sizing:border-box}body{margin:0;padding:28px 24px 100px;background:#0b130e;color:#dedfcf;font:16px system-ui}main{max-width:850px;margin:auto}h1{font-size:28px;font-weight:500}p{color:#aebaa3}.map{height:330px;border:1px solid #768367;background-position:-630px -500px;background-repeat:no-repeat;cursor:var(--grab);touch-action:none;user-select:none}.map.dragging{cursor:var(--grabbing)}.state{color:#c9af66}nav{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);display:flex;align-items:center;gap:9px;padding:10px;background:#d9ddcd;color:#17261b;border-radius:12px;white-space:nowrap}button{padding:9px 14px;border:1px solid #728466;background:transparent;cursor:pointer}button[aria-pressed=true]{background:#5b4825;color:#f5e3b4}#status{font-size:13px;padding:0 8px}</style>
<main><p>ПРОТОТИП · Только сравнение курсоров · PNG 32 px</p>'''+panels+'''</main><nav><button id="prev">←</button><button data-variant="P1">P1</button><button data-variant="P2">P2</button><button id="next">→</button><span id="status"></span></nav>
<script>const keys=['P1','P2'];let current='P1';
document.querySelectorAll('.map').forEach(map=>{let active=null,px=0,py=0,ox=-630,oy=-500;const state=map.nextElementSibling;function end(){if(active===null)return;const id=active;active=null;map.classList.remove('dragging');state.textContent='Можно захватить';if(map.hasPointerCapture(id))map.releasePointerCapture(id)}map.reset=()=>{end();ox=-630;oy=-500;map.style.backgroundPosition=ox+'px '+oy+'px'};map.onpointerdown=e=>{if(e.button!==0||active!==null)return;e.preventDefault();active=e.pointerId;px=e.clientX;py=e.clientY;map.setPointerCapture(active);map.classList.add('dragging');state.textContent='Перетаскивание'};map.onpointermove=e=>{if(e.pointerId!==active)return;ox+=e.clientX-px;oy+=e.clientY-py;px=e.clientX;py=e.clientY;map.style.backgroundPosition=ox+'px '+oy+'px'};map.onpointerup=e=>{if(e.pointerId===active)end()};map.onpointercancel=map.onlostpointercapture=end});
function show(key){current=keys.includes(key)?key:'P1';document.querySelectorAll('[data-key]').forEach(p=>{p.querySelector('.map').reset();p.hidden=p.dataset.key!==current});document.querySelectorAll('[data-variant]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.variant===current));const u=new URL(location.href);u.searchParams.set('variant',current);history.replaceState(null,'',u);document.querySelector('#status').textContent=current+' · grab / grabbing'}function step(){show(current==='P1'?'P2':'P1')}document.querySelectorAll('[data-variant]').forEach(b=>b.onclick=()=>show(b.dataset.variant));document.querySelector('#prev').onclick=step;document.querySelector('#next').onclick=step;document.addEventListener('keydown',e=>{if(e.target.closest('input,textarea,[contenteditable]'))return;if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();step()}});show(new URLSearchParams(location.search).get('variant'));</script></html>'''
(OUT/'prototype.html').write_text(html)
print(OUT/'presentation.png')
if '--serve' in __import__('sys').argv:
    import http.server
    from functools import partial
    print('Open http://localhost:8769/prototype.html?variant=P1')
    http.server.ThreadingHTTPServer(('127.0.0.1',8769),partial(http.server.SimpleHTTPRequestHandler,directory=str(OUT))).serve_forever()
