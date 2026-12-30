from pathlib import Path
import tempfile,subprocess,os,shutil,sys
root=Path.cwd(); evidence=root/'.scratch/sv-ui-c015-c016/fixes-login'
with tempfile.TemporaryDirectory(prefix='sv-login-fix-') as tmp:
 work=Path(tmp); shutil.copytree(root/'lib',work/'lib');(work/'profile').mkdir();(work/'shared').mkdir()
 env=dict(os.environ,SV_C011_NATIVE_EVIDENCE=str(evidence),TOMENET_PATH=str(work/'lib'),TOMENET_SDL3_USER_PATH=str(work/'shared'),DBUS_SESSION_BUS_ADDRESS='unix:path=/tmp/sv-fix-no-bus')
 for name in ['HTTP_PROXY','HTTPS_PROXY','ALL_PROXY','http_proxy','https_proxy','all_proxy']:env[name]='http://127.0.0.1:1'
 env['NO_PROXY']=env['no_proxy']='127.0.0.1,localhost'
 cmd=[sys.executable,'tests/sv_test_display.py','--mode','headless','--',str(evidence/('motd-observe' if os.getenv('SV_FIX_OBSERVE') else 'motd-red' if os.getenv('SV_FIX_BASELINE') else 'motd-trace')),str(work/'profile'),str(work/'lib'),sys.argv[1] if len(sys.argv)>1 else 'c011-preparation']
 run=subprocess.run(cmd,env=env,timeout=30)
 sys.exit(run.returncode)
