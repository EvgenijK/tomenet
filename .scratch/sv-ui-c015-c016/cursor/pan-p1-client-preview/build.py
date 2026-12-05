#!/usr/bin/env python3
"""Build the real SV client with a scratch-only P1 A cursor preview module.

No production source/asset is modified. Everything except the cursor module
links from the normal makefile's explicit production closure.
"""
from pathlib import Path
import subprocess

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[3]
SOURCE = ROOT / 'src/client/sv/ui/cursor.c'
ART = OUT.parent / 'pan-p1-contrast'

header = ['/* P1 A preview only; generated from the selected comparison assets. */']
entries = []
for size in (32, 40, 48, 64):
    for state, svg in [('grab', 'a-dark-grab.svg'), ('grabbing', 'a-dark-grabbing.svg')]:
        data = subprocess.check_output(['rsvg-convert', '-w', str(size), '-h', str(size), str(ART / svg)])
        name = f'preview_{state}_{size}'
        header.append(f'static const unsigned char {name}[] = {{')
        header.extend('    ' + ','.join(f'0x{b:02x}' for b in data[i:i+16]) + ','
                      for i in range(0, len(data), 16))
        header.append('};')
    # The production module has three slots: normal, interactive, text.
    # For this preview only they hold grab, grabbing and grab respectively.
    for state in ('grab', 'grabbing', 'grab'):
        name = f'preview_{state}_{size}'
        entries.append(f'    {{{size}, {name}, sizeof({name})}},')
header.append('static const struct { int size; const unsigned char *png; size_t length; } cursor_images[] = {')
header.extend(entries)
header.append('};')
(OUT / 'preview-images.h').write_text('\n'.join(header) + '\n')


def change_once(text, old, new):
    assert text.count(old) == 1, f'Production cursor source changed: {old}'
    return text.replace(old, new)


code = SOURCE.read_text()
code = change_once(code, '#include "ui/cursors/images.h"', '#include "preview-images.h"')
code = change_once(code,
    'int hx=state==CURSOR_TEXT?size/2:(int)SDL_roundf(size*.1f);',
    'int hx=(int)SDL_roundf(size*.5f);')
code = change_once(code,
    'int hy=state==CURSOR_TEXT?size/2:(int)SDL_roundf(size*.075f);',
    'int hy=(int)SDL_roundf(size*.525f);')
code = change_once(code,
    'SDL_Cursor *next=c->pointers[c->selected];',
    '/* Visual preview only. Modifier is observed; input is not consumed. */\n'
    '    unsigned preview_state=(SDL_GetModState() & SDL_KMOD_SHIFT)?CURSOR_INTERACTIVE:CURSOR_NORMAL;\n'
    '    SDL_Cursor *next=c->pointers[preview_state];')
code = change_once(code,
    'if(!r || owner(r))return;',
    'if(!r || owner(r))return;\n'
    '    SDL_SetWindowTitle(SDL_GetRenderWindow(r),"TomeNET SV - P1 A preview (hold Shift)");\n'
    '    SDL_Log("P1 A cursor preview: grab by default; hold Shift for grabbing. No drag action is added.");')
(OUT / 'preview-cursor.c').write_text('/* Scratch-only visual override of production ui/cursor.c. */\n' + code)

subprocess.run(['make', '-C', str(ROOT / 'src'), '-f', 'makefile.sv',
                '-f', str(OUT / 'preview.mk'), '-j4', 'cursor-preview', 'cursor-preview-probe'], check=True)
print(OUT / 'tomenet-sv-cursor-preview')
