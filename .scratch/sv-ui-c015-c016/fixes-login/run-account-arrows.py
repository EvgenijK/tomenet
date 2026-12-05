from pathlib import Path
import subprocess
import sys
root=Path(__file__).resolve().parents[3]
work=Path(__file__).resolve().parent
flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl3'],text=True).split()
command=['clang','-std=c99','-D_DEFAULT_SOURCE','-DCLIENT=','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Isrc/client/sv',str(work/'account-arrows.c'),'src/client/sv/settings/config.c','src/client/sv/login/flow.c','src/client/sv/login/servers/endpoint.c','src/client/sv/login/account/credentials.c','src/client/sv/login/characters/native-login.c',*flags,'-o',str(work/'account-arrows')]
build=subprocess.run(command,cwd=root,text=True,capture_output=True)
(work/'account-arrows-build.log').write_text(build.stdout+build.stderr)
if build.returncode:
    print(build.stdout+build.stderr)
    sys.exit(build.returncode)
outputs=[]
failed=False
for case in ['account-default','account-explicit','arrows-repeat']:
    run=subprocess.run([sys.executable,'tests/sv_test_display.py','--mode','headless','--',str(work/'account-arrows'),case],cwd=root,text=True,capture_output=True)
    result=f'CASE {case} exit={run.returncode}\n{run.stdout}{run.stderr}'
    outputs.append(result)
    print(result,end='')
    failed=failed or run.returncode!=0
(work/'account-arrows-green.log').write_text('\n'.join(outputs))
sys.exit(1 if failed else 0)
