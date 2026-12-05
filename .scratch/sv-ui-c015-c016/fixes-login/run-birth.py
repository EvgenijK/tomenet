from pathlib import Path
import tempfile,subprocess,os,shutil,sys
root=Path.cwd(); evidence=root/'.scratch/sv-ui-c015-c016/fixes-login'
with tempfile.TemporaryDirectory(prefix='sv-birth-fix-') as tmp:
 work=Path(tmp);shutil.copytree(root/'lib',work/'lib');(work/'profile/sv').mkdir(parents=True);(work/'profile/sv/tomenet.cfg').write_text('svSchemaVersion 1\nsound 0\n')
 env=dict(os.environ,DBUS_SESSION_BUS_ADDRESS='unix:path=/tmp/sv-fix-no-bus')
 mode=sys.argv[1] if len(sys.argv)>1 else 'ack'
 cmd=[sys.executable,'tests/sv_test_display.py','--mode','headless','--',str(evidence/'birth-motd'),str(work/'profile'),str(work/'lib'),mode,str(root/'tests/sv/fixtures/birth-current.hex'),str(evidence/f'birth-{mode}')]
 sys.exit(subprocess.run(cmd,env=env,timeout=20).returncode)
