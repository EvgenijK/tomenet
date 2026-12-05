from pathlib import Path
import subprocess,shlex
root=Path(__file__).resolve().parents[3]
base=Path(__file__).resolve().parent
build=root/'src/.sv-build/linux/bafdc534e11c1a7cb47f'
objects=[str(p) for p in sorted(build.rglob('*.o')) if p.parent.name!='checks' and p.name!='main.o']
flags=shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','sdl3','sdl3-ttf','sdl3-mixer','freetype2','libpng','libcurl','libsecret-1'],text=True))
subprocess.run(['clang','-std=c99','-O0','-g','-Isrc/client/sv',str(base/'probe.c'),*objects,*flags,'-lm','-Wl,--wrap=sv_font_render_surface','-Wl,--wrap=SDL_RenderRect','-o',str(base/'probe')],cwd=root,check=True)
raise SystemExit(subprocess.run(['python3','tests/sv_test_display.py','--mode','headless','--',str(base/'probe')],cwd=root).returncode)
