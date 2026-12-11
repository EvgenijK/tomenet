#!/usr/bin/env python3
"""Vector conversion of the approved P1 raster. Scratch assets, no game code.

python3 build.py                       # SVG -> PNG and comparison sheet
python3 build.py --retrace --tracer /tmp/sv-p1-vector-cli/vtracer

Retracing uses VTracer CLI 1.0.0-alpha.4. Rendering uses rsvg-convert and Pillow.
"""
from pathlib import Path
from base64 import b64encode
import argparse
import json
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
SOURCE = OUT.parent / 'pan-p1-raster/p1-raster-concept.png'
NS = 'http://www.w3.org/2000/svg'
ET.register_namespace('', NS)
SIZES = (32, 40, 48, 320)
SETTINGS = dict(hierarchical='stacked', mode='spline',
                filter_speckle=12, color_precision=7, gradient_step=4,
                simplify=0.8, path_precision=2, optimize=2)


def trace(tracer):
    original = Image.open(SOURCE).convert('RGBA')
    for state, x in [('grab', 0), ('grabbing', 900)]:
        # The two wrists in the approved sheet share local coordinates after
        # subtracting 900 from the second hand. Never independently auto-fit.
        part = original.crop((x, 0, x + 887, 887))
        part.save(OUT / f'reference-{state}.png')
        # Tracers treat nonzero alpha as an opaque region. Generated PNGs have
        # almost invisible alpha speckles outside the hand; exclude those from
        # the silhouette rather than turning them into opaque black islands.
        clean = part.copy()
        clean.putalpha(part.getchannel('A').point(lambda a: 255 if a >= 128 else 0))
        trace_input = OUT / f'trace-input-{state}.png'
        clean.save(trace_input)
        raw = OUT / f'trace-{state}.svg'
        command = [tracer, str(trace_input), str(raw)]
        for key, value in SETTINGS.items():
            command += ['--' + key.replace('_', '-'), str(value)]
        subprocess.run(command, check=True)
        traced = ET.parse(raw).getroot()
        svg = ET.Element(f'{{{NS}}}svg', width='40', height='40',
                         viewBox='0 0 40 40')
        ET.SubElement(svg, f'{{{NS}}}title').text = f'TomeNET SV / P1 {state}'
        ET.SubElement(svg, f'{{{NS}}}desc').text = (
            'Vector paths traced from the approved steel-gauntlet raster. '
            'Shared hotspot (20,21) on canvas40; consistent wrist placement. '
            'No embedded raster. Thumb is laterally visible and occluded '
            'where it passes behind the hand. Prototype, not integrated.')
        group = ET.SubElement(svg, f'{{{NS}}}g', id=f'{state}-steel-gauntlet',
                              transform='translate(1.6 1) scale(0.04)')
        for index, child in enumerate(traced):
            child.set('id', f'{state}-region-{index:04}')
            group.append(child)
        ET.ElementTree(svg).write(OUT / f'p1-{state}.svg', encoding='utf-8',
                                 xml_declaration=True)
        raw.unlink()
        trace_input.unlink()
    (OUT / 'trace-settings.json').write_text(
        json.dumps(SETTINGS, indent=2) + '\n')


def render(source, size=None):
    target = (source.with_name(f'{source.stem}-{size}.png')
              if size else source.with_suffix('.png'))
    command = ['rsvg-convert', str(source), '-o', str(target)]
    if size:
        command += ['-w', str(size), '-h', str(size)]
    subprocess.run(command, check=True)
    return target


def uri(path):
    mime = 'jpeg' if path.suffix == '.jpg' else 'png'
    return f'data:image/{mime};base64,' + b64encode(path.read_bytes()).decode()


def presentation():
    elements = [f'<svg xmlns="{NS}" width="1120" height="1090">',
                '<rect width="1120" height="1090" fill="#0d160f"/>']

    def text(x, y, value, size=14, color='#dce1d4'):
        elements.append(f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" '
                        f'font-size="{size}" fill="{color}">{value}</text>')

    def rect(x, y, w, h, fill):
        elements.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" '
                        f'fill="{fill}" stroke="#384936"/>')

    def image(path, x, y, w, h):
        elements.append(f'<image x="{x}" y="{y}" width="{w}" height="{h}" '
                        f'href="{uri(path)}"/>')

    text(24, 36, 'P1 / вектор по одобренному растровому концепту', 25)
    text(24, 65, 'Одна форма, материал и жест · SVG состоит из контуров, без встроенного PNG',
         14, '#c7b174')
    for i, state in enumerate(('grab', 'grabbing')):
        x = 20 + i * 550
        rect(x, 86, 530, 406, '#152019')
        text(x + 16, 114, 'Открытая кисть / grab' if i == 0 else 'Захват / grabbing', 19)
        image(OUT / f'p1-{state}-320.png', x + 100, 122, 320, 320)
        text(x + 16, 474, 'SVG · увеличение ×8 от canvas 40', 12, '#aebba3')

    text(24, 522, 'Реальные PNG из SVG · 32 / 40 / 48 px в каждой группе', 18)
    capture = ROOT / '.scratch/sv-c012/browser-visual/html-wide-final.jpg'
    for row, (label, background) in enumerate([
        ('Тёмный фон', '#07110a'), ('Светлый фон', '#e1e3d7'),
        ('Карта · исторический HTML', None)
    ]):
        y = 544 + row * 102
        text(24, y + 25, label, 12, '#b6c1aa')
        for i, state in enumerate(('grab', 'grabbing')):
            x = 340 + i * 384
            if background:
                rect(x, y, 356, 86, background)
            else:
                elements.append(f'<svg x="{x}" y="{y}" width="356" height="86" '
                                'viewBox="780 594 356 86">')
                image(capture, 0, 0, 1932, 1208)
                elements.append('</svg>')
            for j, size in enumerate((32, 40, 48)):
                px = x + 32 + j * 112
                image(OUT / f'p1-{state}-{size}.png', px, y + 8, size, size)
                text(px + 1, y + 73, f'{size} px', 11,
                     '#263d2d' if row == 1 else '#d8dfcc')

    rect(20, 865, 1080, 171, '#152019')
    text(35, 891, 'Сверка формы: одобренный растр → SVG · одинаковый масштаб', 15, '#c7b174')
    for i, state in enumerate(('grab', 'grabbing')):
        x = 45 + i * 540
        text(x, 922, state, 13)
        # References show the complete square, with the same placement as SVG.
        # The original local raster maps to translate(1.6,1)+scale(.04).
        image(OUT / f'reference-{state}.png', x + 100 + 4.8, 910 + 3,
              887 * .12, 887 * .12)
        text(x + 226, 966, '→', 23)
        image(OUT / f'p1-{state}-320.png', x + 265, 910, 120, 120)
    text(24, 1068, 'Прозрачные SVG/PNG · общий hotspot (20,21) при 40 px · в клиент ещё не встроено',
         13, '#aebba3')
    path = OUT / 'presentation.svg'
    path.write_text(''.join(elements) + '</svg>')
    render(path)


def validate():
    report = {'hotspot_40': [20, 21], 'scale': 'same transform for both states',
              'assets': {}}
    for state in ('grab', 'grabbing'):
        path = OUT / f'p1-{state}.svg'
        root = ET.parse(path).getroot()
        assert root.attrib['viewBox'] == '0 0 40 40'
        assert not root.findall(f'.//{{{NS}}}image'), 'Embedded raster is forbidden'
        paths = root.findall(f'.//{{{NS}}}path')
        assert paths
        report['assets'][state] = {'paths': len(paths), 'bytes': path.stat().st_size}
        for n in SIZES:
            im = Image.open(OUT / f'p1-{state}-{n}.png')
            assert im.size == (n, n) and im.mode == 'RGBA'
            alpha = im.getchannel('A')
            assert alpha.getextrema() == (0, 255)
            assert all(alpha.getpixel(p) == 0 for p in (
                (0, 0), (n - 1, 0), (0, n - 1), (n - 1, n - 1)))
            box = alpha.getbbox()
            assert box and 0 < box[0] and 0 < box[1] and box[2] < n and box[3] < n
    (OUT / 'validation.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--retrace', action='store_true')
    parser.add_argument('--tracer', default='vtracer')
    args = parser.parse_args()
    if args.retrace:
        trace(args.tracer)
    for state in ('grab', 'grabbing'):
        for n in SIZES:
            render(OUT / f'p1-{state}.svg', n)
    validate()
    presentation()
    print(OUT / 'presentation.png')
