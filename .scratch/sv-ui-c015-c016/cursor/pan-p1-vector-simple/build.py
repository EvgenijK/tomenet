#!/usr/bin/env python3
"""Hand-built, simplified SVG interpretation of the approved P1 raster.

python3 .scratch/sv-ui-c015-c016/cursor/pan-p1-vector-simple/build.py
Requires rsvg-convert and Pillow. No tracing package, no game/desktop launch.
"""
from pathlib import Path
from base64 import b64encode
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
NS = 'http://www.w3.org/2000/svg'
DEFS = '''<defs>
<linearGradient id="steel" x1="0" y1="0" x2="1" y2=".65">
 <stop stop-color="#e9ebdf"/><stop offset=".32" stop-color="#bdc6b7"/>
 <stop offset=".64" stop-color="#8b9b87"/><stop offset="1" stop-color="#60755f"/>
</linearGradient>
<linearGradient id="face" x1="0" y1=".15" x2="1" y2=".65">
 <stop stop-color="#dce1d1"/><stop offset=".28" stop-color="#b7c2af"/>
 <stop offset=".65" stop-color="#91a18a"/><stop offset="1" stop-color="#667b64"/>
</linearGradient>
<linearGradient id="return" x1="0" y1="0" x2="1" y2="1">
 <stop stop-color="#93a28b"/><stop offset="1" stop-color="#465e48"/>
</linearGradient>
<linearGradient id="cuff" x1="0" y1=".1" x2="1" y2=".7">
 <stop stop-color="#788d74"/><stop offset=".38" stop-color="#d4dcc9"/>
 <stop offset=".63" stop-color="#a7b59d"/><stop offset="1" stop-color="#627a61"/>
</linearGradient>
</defs>'''


def path(ident, d, fill, stroke=None, width=5):
    return (f'<path id="{ident}" d="{d}" fill="{fill}"' +
            (f' stroke="{stroke}" stroke-width="{width}" '
             'stroke-linejoin="round" stroke-linecap="round"' if stroke else '') + '/>')


def edge(ident, d, width=5, color='#eef0df'):
    return path(ident, d, 'none', color, width)


def plate(ident, d, highlight=None, fill='url(#steel)'):
    # A plate is one broad fill, a narrow dark join and one selected light lip.
    result = path(ident, d, fill, '#3b5040', 6)
    if highlight:
        result += edge(ident + '-lit-edge', highlight)
    return result


def group(ident, body):
    return f'<g id="{ident}">{body}</g>'


def wrist():
    return group('wrist',
        path('wrist-underlap', 'M429 723 Q504 672 578 651 Q648 624 689 639 '
             'L715 662 L719 691 Q573 733 455 786 L436 765 Z', '#293e30') +
        path('cuff-outline', 'M436 752 Q552 675 701 645 Q743 685 763 738 '
             'L782 760 L773 784 Q632 805 506 869 L459 843 Z', '#344a38') +
        plate('cuff-face', 'M449 754 Q559 685 703 657 Q733 689 755 742 '
              'Q621 765 503 848 L469 830 Z',
              'M451 755 Q559 687 702 660', fill='url(#cuff)') +
        path('cuff-lower-return', 'M469 830 L503 848 Q621 765 755 742 '
             'L768 761 Q622 786 506 857 Z', 'url(#return)') +
        edge('cuff-lower-lip', 'M477 831 L503 839 Q619 762 752 748', 5) +
        '<circle id="cuff-rivet" cx="518" cy="774" r="12" '
        'fill="#cdd6c2" stroke="#526b52" stroke-width="5"/>')


def open_fingers():
    little = path('little-underlay',
        'M532 189 Q563 188 588 221 L616 269 Q644 296 655 346 '
        'L657 387 L619 390 L577 335 L548 272 L529 225 Z', '#334b39')
    little += plate('little-distal',
        'M541 204 Q567 201 584 226 L610 266 Q591 263 570 281 L551 252 Z',
        'M546 207 Q563 205 576 220')
    little += plate('little-proximal',
        'M574 286 Q593 270 611 276 Q640 309 646 351 L648 376 '
        'L621 361 L605 325 Z', 'M580 286 Q592 280 606 280', fill='url(#face)')

    ring = path('ring-underlay',
        'M409 100 Q445 100 479 126 Q512 146 531 181 L559 237 '
        'L589 302 L596 350 L548 363 L511 319 L474 256 L442 203 L417 154 Z',
        '#334b39')
    ring += plate('ring-distal',
        'M424 114 Q462 115 491 145 Q519 173 534 208 '
        'Q506 211 482 234 L463 195 L433 155 Z',
        'M432 117 Q463 122 483 142')
    ring += plate('ring-proximal',
        'M487 241 Q509 219 534 220 Q558 257 578 298 '
        'Q561 307 549 323 L529 309 L508 273 Z',
        'M493 240 Q512 225 532 225', fill='url(#face)')

    middle = path('middle-underlay',
        'M223 26 Q257 33 294 36 Q336 33 371 52 Q418 70 444 117 '
        'L477 183 L510 245 L535 299 L519 335 L478 341 L444 300 '
        'L408 253 L377 204 L349 143 L311 116 L270 100 '
        'Q231 83 216 63 Q202 38 223 26 Z', '#334b39')
    middle += plate('middle-distal',
        'M222 34 Q259 42 298 42 Q322 42 339 48 '
        'Q302 57 285 87 L276 98 Q240 85 220 62 Q208 42 222 34 Z',
        'M222 35 Q262 43 300 44')
    middle += plate('middle-middle',
        'M344 51 Q389 62 418 100 L447 151 Q421 159 396 184 '
        'L371 148 L334 120 L292 104 Q303 69 344 51 Z',
        'M345 55 Q382 66 406 94')
    middle += plate('middle-proximal',
        'M405 191 Q424 170 452 165 L481 218 L515 287 '
        'Q493 289 473 312 L451 283 L429 241 Z',
        'M409 192 Q430 176 450 173', fill='url(#face)')

    index = path('index-underlay',
        'M122 125 Q158 121 194 127 L241 143 Q298 154 326 190 '
        'L352 233 L379 277 L408 321 L402 363 L356 402 '
        'L318 379 L298 335 L275 298 L247 252 L224 232 '
        'L181 213 L142 194 Q114 180 111 155 Q106 134 122 125 Z', '#334b39')
    index += plate('index-distal',
        'M124 133 Q160 129 197 136 L216 145 Q190 151 178 180 '
        'L175 196 Q139 185 121 166 Q109 142 124 133 Z',
        'M124 135 Q157 132 191 138')
    index += plate('index-middle',
        'M222 145 Q275 151 309 182 L329 211 Q282 219 248 253 '
        'L226 228 L186 206 Q186 164 222 145 Z',
        'M222 150 Q265 155 296 178')
    index += plate('index-proximal',
        'M260 261 Q288 231 328 225 L355 270 L386 314 '
        'Q348 320 319 348 L299 311 Z',
        'M265 260 Q292 235 325 232', fill='url(#face)')
    return group('little-finger', little) + group('ring-finger', ring) + \
        group('middle-finger', middle) + group('index-finger', index)


def open_thumb():
    return group('thumb',
        path('thumb-underlay', 'M68 387 Q104 362 140 379 Q188 400 215 451 '
             'Q254 478 299 488 L328 516 L335 641 Q294 656 254 623 '
             'L197 577 Q143 541 130 508 Q113 468 77 435 Q50 412 68 387 Z',
             '#334b39') +
        plate('thumb-distal', 'M70 399 Q97 379 127 390 Q165 406 191 453 '
              'Q157 469 145 511 Q127 477 98 449 Q62 420 70 399 Z',
              'M73 400 Q101 385 125 396 Q157 410 181 452') +
        plate('thumb-proximal', 'M183 479 Q198 465 212 475 '
              'Q242 494 278 507 Q250 550 266 612 '
              'L204 568 Q164 544 152 521 Q153 497 183 479 Z',
              'M186 480 Q225 507 269 512', fill='url(#face)') +
        path('thumb-root-return', 'M287 520 L319 518 Q336 571 323 631 '
             'Q295 638 276 614 Q259 570 287 520 Z', 'url(#return)'))


def closed_fingers():
    parts = path('finger-underlay',
        'M202 339 L221 284 Q241 236 281 214 Q305 201 332 213 '
        'Q357 174 395 165 Q430 176 458 207 Q488 186 514 201 '
        'Q540 219 559 245 Q585 249 608 282 L632 320 L659 343 '
        'L670 382 L665 447 L626 482 L303 472 L264 412 Z', '#334b39')
    # Back-to-front: the little/ring plates are partially behind the middle.
    for ident, d, light, fill in [
        ('little-distal', 'M557 260 Q577 259 596 283 Q619 309 627 333 '
         'L609 348 Q591 320 568 306 L550 287 Z',
         'M563 264 Q579 265 591 281', 'url(#face)'),
        ('little-proximal', 'M610 347 L631 335 Q650 351 658 377 '
         'L657 412 L624 398 L611 376 Z',
         'M615 348 L630 342 L643 356', 'url(#return)'),
        ('ring-distal', 'M463 219 Q488 197 508 206 Q539 226 558 257 '
         'L573 278 Q546 280 521 302 L502 276 L482 250 Z',
         'M469 219 Q488 204 503 212', 'url(#steel)'),
        ('ring-proximal', 'M528 311 Q550 291 573 290 L596 323 L613 352 '
         'L597 377 L564 367 L541 342 Z',
         'M533 310 Q552 297 571 297', 'url(#face)'),
        ('middle-distal', 'M342 217 Q358 187 393 175 Q426 186 452 219 '
         'L478 259 Q442 262 413 296 L395 314 L379 285 Z',
         'M348 216 Q365 193 393 182 Q421 192 442 217', 'url(#steel)'),
        ('middle-proximal', 'M416 305 Q443 275 474 271 '
         'Q497 292 518 323 L493 351 L457 359 L435 334 Z',
         'M422 304 Q447 281 473 278', 'url(#face)'),
        ('index-distal', 'M231 287 Q249 243 283 221 Q301 213 316 221 '
         'Q348 237 373 274 L389 307 Q351 314 321 350 L294 374 '
         'Q260 343 241 312 Z',
         'M238 284 Q254 248 285 228 Q300 221 313 228', 'url(#steel)'),
        ('index-proximal', 'M305 375 Q330 342 359 329 L385 320 '
         'Q405 340 419 367 L393 401 L343 419 L319 401 Z',
         'M312 374 Q337 345 362 338', 'url(#face)'),
    ]:
        parts += plate(ident, d, light, fill)
    return group('closed-fingers', parts)


def closed_thumb():
    # Entire thumb is behind the dorsal shell; only its lateral side remains.
    return group('thumb-behind-hand',
        path('thumb-underlay', 'M142 430 Q173 393 193 345 Q205 322 221 336 '
             'Q235 360 221 407 Q239 445 268 475 L290 491 L288 578 '
             'Q281 608 270 616 Q226 607 198 570 Q164 531 149 485 '
             'Q130 457 142 430 Z', '#334b39') +
        plate('thumb-tip', 'M147 424 Q177 391 199 348 Q206 337 214 346 '
              'Q224 371 212 400 L202 410 Q174 407 147 424 Z',
              'M151 421 Q174 405 203 402', fill='url(#face)') +
        plate('thumb-bent-segment', 'M148 444 Q176 416 208 423 '
              'Q226 451 256 474 Q214 503 203 550 '
              'Q171 517 156 478 Z',
              'M153 443 Q178 424 206 429') +
        path('thumb-root', 'M232 510 Q249 493 275 495 L279 576 '
             'Q274 598 268 602 Q235 592 214 553 Q216 529 232 510 Z',
             'url(#return)'))


def back(state):
    if state == 'grab':
        outline = ('M318 348 Q356 321 393 313 L422 333 Q474 346 506 303 '
                   'L540 334 Q579 352 602 329 L653 362 Q673 441 663 506 '
                   'L675 564 L704 606 L711 641 L684 662 L450 746 L419 727 '
                   'Q402 693 378 678 L330 657 L289 642 L237 603 L214 568 '
                   'L238 496 Q273 508 301 484 Q334 457 318 398 Z')
        shell = ('M334 399 Q372 374 399 330 Q424 351 451 351 Q486 350 510 316 '
                 'Q535 344 554 351 Q581 358 601 341 L652 377 '
                 'Q660 432 657 483 L669 565 Q693 595 700 625 '
                 'Q583 639 481 709 L465 695 L427 729 Q408 692 378 675 '
                 'L332 648 L328 542 Q355 495 354 460 Q352 425 334 399 Z')
        left = ('M343 404 Q375 380 400 348 C434 407 468 501 548 583 '
                'Q497 620 465 695 Q429 623 338 553 Q369 480 343 404 Z')
        right = ('M513 334 Q562 378 601 355 L648 383 L664 565 '
                 'Q604 558 550 583 Q540 478 513 334 Z')
        rim = ('M337 400 Q375 375 399 337 Q424 358 451 358 Q486 357 511 325 '
               'Q535 351 554 358 Q581 365 601 349 L647 380')
        ribs = ('M400 350 C438 423 467 498 548 583 '
                'M513 337 Q540 481 550 583')
    else:
        outline = ('M307 374 L387 309 Q455 351 510 295 L552 329 L599 326 '
                   'L663 349 Q682 428 669 507 L674 563 L701 602 L710 641 '
                   'L684 662 L450 746 L418 726 Q402 692 379 675 '
                   'L345 657 L289 628 L283 578 L298 526 Q331 480 325 436 Z')
        shell = ('M315 394 Q351 369 386 323 Q415 347 449 342 Q487 335 511 308 '
                 'Q535 334 556 345 Q578 354 600 335 L659 360 '
                 'Q676 429 666 508 L666 557 Q692 591 700 625 '
                 'Q581 643 469 711 L453 695 L418 724 Q407 689 381 670 '
                 'L299 624 L298 526 Q328 492 329 459 Q329 424 315 394 Z')
        left = ('M324 400 Q357 374 387 341 C423 403 470 499 551 589 '
                'Q498 627 453 695 Q418 622 307 534 Q345 477 324 400 Z')
        right = ('M514 326 Q562 378 600 350 L653 367 Q666 430 661 501 '
                 'L661 557 Q605 555 551 589 Q542 480 514 326 Z')
        rim = ('M319 395 Q355 369 386 331 Q415 354 449 349 Q486 344 511 317 '
               'Q537 343 556 353 Q577 361 600 344 L653 365')
        ribs = ('M387 343 C427 416 472 503 551 589 '
                'M514 330 Q542 479 551 589')
    return group('dorsal-shell',
        path('hand-underlay', outline, '#334b39') +
        path('shell-main', shell, 'url(#face)', '#3b5040', 7) +
        path('shell-left-plane', left, 'url(#steel)') +
        path('shell-ulnar-plane', right, 'url(#return)') +
        edge('knuckle-leading-edge', rim, 7) +
        edge('two-structural-ridges', ribs, 5, '#d6dfca') +
        path('wrist-bevel', 'M427 729 Q492 615 589 581 Q639 558 669 566 '
             'L697 618 Q574 637 481 704 L465 690 Z', 'url(#cuff)') +
        edge('wrist-leading-edge', 'M433 719 Q504 611 591 586 Q635 567 663 571', 5))


def document(state):
    # Back underlay must be behind the fingers, whereas its metal shell covers
    # the proximal finger edges and the hidden portion of the thumb.
    dorsal = back(state)
    split = dorsal.index('<path id="shell-main"')
    underlay = dorsal[:split] + '</g>'
    shell = '<g id="dorsal-plates">' + dorsal[split:]
    fingers = open_fingers() if state == 'grab' else closed_fingers()
    thumb = open_thumb() if state == 'grab' else closed_thumb()
    body = underlay + thumb + fingers + shell + wrist()
    return (f'<svg xmlns="{NS}" width="40" height="40" viewBox="0 0 40 40">'
            f'<title>TomeNET SV / simplified P1 {state}</title>'
            '<desc>Manually drawn, simplified interpretation of the approved raster. '
            'Major anatomical plates, four gradients, no texture or tracing. '
            'Shared hotspot20,21. Only the visible side of the thumb is exposed. '
            'Prototype, not integrated.</desc>' + DEFS +
            '<g id="gauntlet" transform="translate(1.6 1) scale(0.04)">' +
            body + '</g></svg>')


def render(source, size=None):
    target = source.with_name(f'{source.stem}-{size}.png') if size else source.with_suffix('.png')
    command = ['rsvg-convert', str(source), '-o', str(target)]
    if size:
        command += ['-w', str(size), '-h', str(size)]
    subprocess.run(command, check=True)


def uri(path):
    mime = 'jpeg' if path.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(path.read_bytes()).decode()


def sheet():
    parts = [f'<svg xmlns="{NS}" width="1120" height="1110">',
             '<rect width="1120" height="1110" fill="#0d160f"/>']

    def text(x, y, s, n=14, c='#dce1d4'):
        parts.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" '
                     f'font-size="{n}" fill="{c}">{s}</text>')

    def rect(x, y, w, h, c):
        parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" '
                     f'fill="{c}" stroke="#384936"/>')

    def img(path, x, y, w, h=None):
        parts.append(f'<image x="{x}" y="{y}" width="{w}" height="{h or w}" '
                     f'href="{uri(path)}"/>')

    text(24, 36, 'P1 / упрощённый вектор по растровому прототипу', 25)
    text(24, 65, 'Крупные пластины · четыре градиента · без фактуры и цветной трассировки',
         14, '#c7b174')
    for i, state in enumerate(('grab', 'grabbing')):
        x = 20 + i * 550
        rect(x, 86, 530, 397, '#152019')
        text(x + 16, 115, 'Открытая кисть / grab' if i == 0 else 'Захват / grabbing', 19)
        img(OUT / f'p1-{state}-320.png', x + 100, 121, 320)
        text(x + 16, 466, 'SVG · увеличение ×8 от canvas40', 12, '#aebba3')
    text(24, 515, 'Реальный размер 1:1 · 32 / 40 / 48 px в каждой группе', 18)
    capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
    for row, (label, bg) in enumerate([
        ('Тёмный фон', '#07110a'), ('Светлый фон', '#e1e3d7'),
        ('Карта · исторический HTML', None)
    ]):
        y = 536 + row * 101
        text(24, y + 25, label, 12, '#b6c1aa')
        for i, state in enumerate(('grab', 'grabbing')):
            x = 340 + i * 384
            if bg:
                rect(x, y, 356, 86, bg)
            else:
                parts.append(f'<svg x="{x}" y="{y}" width="356" height="86" '
                             'viewBox="780 594 356 86">')
                img(capture, 0, 0, 1932, 1208)
                parts.append('</svg>')
            for j, n in enumerate((32, 40, 48)):
                px = x + 32 + j * 112
                img(OUT / f'p1-{state}-{n}.png', px, y + 8, n)
                text(px + 1, y + 73, f'{n} px', 11,
                     '#263d2d' if row == 1 else '#d8dfcc')
    rect(20, 850, 1080, 211, '#152019')
    text(35, 877, 'Форма растра → упрощённая векторная трактовка', 16, '#c7b174')
    for i, state in enumerate(('grab', 'grabbing')):
        x = 40 + i * 460
        text(x, 907, state, 12)
        img(OUT.parent / f'pan-p1-raster-vector/reference-{state}.png',
            x + 75 + 4.8, 898 + 3, 887 * .12)
        text(x + 194, 953, '→', 23)
        img(OUT / f'p1-{state}-320.png', x + 224, 898, 120)
    text(979, 907, 'Семейство', 12)
    img(OUT.parent / 'forged-head-vector/forged-head-48.png', 993, 931, 48)
    text(35, 1043, 'Сохранены ракурс, жест и перекрытия. Материал передан плоскостями и светлыми кромками.', 12)
    text(24, 1090, 'Прототип SVG/PNG · общий hotspot(20,21)/canvas40 · в клиент пока не встроено', 13, '#aebba3')
    p = OUT / 'presentation.svg'
    p.write_text(''.join(parts) + '</svg>')
    render(p)


def main():
    report = {'hotspot_40': [20, 21], 'hand_drawn': True, 'assets': {}}
    for state in ('grab', 'grabbing'):
        p = OUT / f'p1-{state}.svg'
        p.write_text(document(state))
        tree = ET.parse(p).getroot()
        assert not tree.findall(f'.//{{{NS}}}image')
        paths = tree.findall(f'.//{{{NS}}}path')
        assert len(paths) < 80
        assert len(tree.findall(f'.//{{{NS}}}linearGradient')) == 4
        ids = [e.attrib['id'] for e in tree.iter() if 'id' in e.attrib]
        assert len(ids) == len(set(ids))
        report['assets'][state] = {'paths': len(paths), 'bytes': p.stat().st_size}
        for n in (32, 40, 48, 320):
            render(p, n)
            im = Image.open(OUT / f'p1-{state}-{n}.png')
            assert im.mode == 'RGBA' and im.size == (n, n)
            a = im.getchannel('A')
            assert a.getextrema() == (0, 255)
            box = a.getbbox()
            assert box and 0 < box[0] and 0 < box[1] and box[2] < n and box[3] < n
    (OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))
    sheet()
    print(OUT / 'presentation.png')


if __name__ == '__main__':
    main()
