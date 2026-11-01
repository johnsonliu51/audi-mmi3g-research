"""Compile synthetic unit suites without QNX, phones or credentials."""
from pathlib import Path
import argparse,os,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--cc',default=os.environ.get('CC','cc'));a=p.parse_args()
root=Path(__file__).resolve().parents[1];out=root/'build/portable';out.mkdir(parents=True,exist_ok=True)
native=root/'native-carplay';protocol=root/'protocol'
suites={
 'core':[native/'tests/test_core.c',native/'src/auth.c',native/'src/der.c',native/'src/identity_openssl.c',protocol/'iap2_csm.c'],
 'session':[native/'tests/test_session.c',native/'src/app.c',native/'src/plist.c'],
 'entry':[native/'interaction/test_entry.c',native/'interaction/entry.c'],
}
for name,files in suites.items():
 exe=out/(name+('.exe' if sys.platform=='win32' else ''))
 cmd=[a.cc,'-std=c99','-Wall','-Werror','-I'+str(root),*map(str,files),'-o',str(exe)]
 if sys.platform.startswith('linux'):cmd+=['-ldl']
 subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
 print(name+': passed (synthetic unit tests)',flush=True)
print('All portable suites passed. Phone/vehicle success is not tested.')
