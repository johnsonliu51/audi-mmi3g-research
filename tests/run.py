"""Compile synthetic unit suites without QNX, phones or credentials."""
from pathlib import Path
import argparse,os,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--cc',default=os.environ.get('CC','cc'));a=p.parse_args()
root=Path(__file__).resolve().parents[1];out=root/'build/portable';out.mkdir(parents=True,exist_ok=True)
native=root/'src/native';protocol=root/'src/protocol'
suites={
 'ncm':[root/'tests/test_ncm.c',root/'src/ncm_ntb16.c',root/'src/ncm_stream.c'],
 'audio':[root/'tests/test_audio_ring.c',root/'src/audio_ring.c'],
 'core':[native/'tests/test_core.c',native/'src/auth.c',native/'src/der.c',native/'src/identity_openssl.c',protocol/'iap2_csm.c'],
 'session':[native/'tests/test_session.c',native/'src/app.c',native/'src/plist.c'],
 'entry':[native/'interaction/test_entry.c',native/'interaction/entry.c'],
}
for name,files in suites.items():
 exe=out/(name+('.exe' if sys.platform=='win32' else ''))
 cmd=[a.cc,'-std=c99','-Wall','-Wno-misleading-indentation','-I'+str(root/'src'),*map(str,files),'-o',str(exe)]
 if sys.platform.startswith('linux'):cmd+=['-ldl']
 subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
 print(name+': passed (synthetic unit tests)',flush=True)
for script in ('test_qnx_bulk_io.py', 'test_usb_close_order.py'):
 subprocess.run([sys.executable, str(root/'tests'/script), '--cc', a.cc], check=True)
