"""Independent controller for wired glue and encrypted RTSP; no vehicle contacted."""
from pathlib import Path
import sys,subprocess,struct,json,hashlib,uuid,threading,plistlib
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
ROOT=Path(__file__).resolve().parents[2];out=ROOT/'work/native-carplay'/('integration-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe';base=ROOT/'sources/native-runtime/native-runtime/source/src'
files=[ROOT/'native-carplay'/x for x in ('tests/test_integration.c','src/wired.c','src/carkit_control.c','src/io.c','src/auth.c','src/airplay.c','src/rtsp.c','src/plist.c','src/pairing.c','src/control_cipher.c','src/sap.c','vendor/monocypher/monocypher.c','vendor/monocypher/monocypher-ed25519.c')]+[base/'protocol/iap2_csm.c',base/'protocol/iap2_link.c']
binary=out/'test-integration.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(base),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
r=subprocess.run([str(binary)],capture_output=True,check=True);print(r.stdout.decode().strip());(out/'units.txt').write_bytes(r.stdout)
crypto=Path(sys.executable).parent/'DLLs/libcrypto-3-x64.dll'
controller=ed25519.Ed25519PrivateKey.generate();pub=controller.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
public=out/'controller-public.bin';public.write_bytes(pub)
own=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(32))).public_key()
def hkdf(key,salt,info):return HKDF(algorithm=hashes.SHA512(),length=32,salt=salt.encode(),info=info.encode()).derive(key)
def tlv(items):return b''.join(bytes([k,len(v)])+v for k,v in items)
def untlv(b):
 d={};i=0
 while i<len(b):k,n=b[i:i+2];i+=2;d[k]=d.get(k,b'')+b[i:i+n];i+=n
 return d
def request(method,path,body=b'',seq=1):return f'{method} {path} RTSP/1.0\r\nCSeq: {seq}\r\nContent-Length: {len(body)}\r\n\r\n'.encode()+body
def decode(data):
 h,body=data.split(b'\r\n\r\n',1);assert int(h.split(b'Content-Length: ')[1].split(b'\r\n')[0])==len(body)
 return int(h.split(b' ')[1]),body
def packet(p):
 h=p.stdout.read(4);assert len(h)==4,(p.poll(),p.stderr.read() if p.poll() is not None else b'')
 n=struct.unpack('>I',h)[0];b=p.stdout.read(n);assert len(b)==n;return b
def send(p,b):p.stdin.write(struct.pack('>I',len(b))+b);p.stdin.flush()
def launch(auth=1):
 p=subprocess.Popen([str(binary),str(crypto),str(public),str(auth)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
 timer=threading.Timer(15,p.kill);timer.start();return p,timer
def finish(p,t,expected=0):
 p.stdin.close();p.wait(timeout=5);err=p.stderr.read();assert p.returncode==expected,(p.returncode,err);t.cancel();return err
cases=[]
for scenario in ('unauthorized','complete','bad_tag','replay','truncated_cipher'):
 auth=0 if scenario=='unauthorized' else 1
 p,t=launch(auth)
 try:
  send(p,request('SETUP','/stream',plistlib.dumps({},fmt=plistlib.FMT_BINARY)));assert decode(packet(p))[0]==400
  send(p,request('GET','/info'));status,b=decode(packet(p));assert status==200 and plistlib.loads(b)=={'speechMode':-1}
  peer=x25519.X25519PrivateKey.generate();peer_pub=peer.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
  send(p,request('POST','/pair-verify',tlv([(6,b'\x01'),(3,peer_pub)])))
  status,b=decode(packet(p));assert status==200;m2=untlv(b);server=m2[3];shared=peer.exchange(x25519.X25519PublicKey.from_public_bytes(server))
  key=hkdf(shared,'Pair-Verify-Encrypt-Salt','Pair-Verify-Encrypt-Info')
  sub=untlv(ChaCha20Poly1305(key).decrypt(bytes(4)+b'PV-Msg02',m2[5],None));own.verify(sub[10],server+sub[1]+peer_pub)
  sub=tlv([(1,b'controller'),(10,controller.sign(peer_pub+b'controller'+server))]);m3=tlv([(6,b'\x03'),(5,ChaCha20Poly1305(key).encrypt(bytes(4)+b'PV-Msg03',sub,None))])
  rk=hkdf(shared,'Control-Salt','Control-Read-Encryption-Key');wk=hkdf(shared,'Control-Salt','Control-Write-Encryption-Key');tx=rx=0
  def encrypt(data):
   global tx
   aad=struct.pack('<H',len(data));b=aad+ChaCha20Poly1305(wk).encrypt(bytes(4)+struct.pack('<Q',tx),data,aad);tx+=1;return b
  def encrypted_response():
   global rx
   b=packet(p);plain=bytearray();i=0
   while i<len(b):
    aad=b[i:i+2];n=struct.unpack('<H',aad)[0];plain.extend(ChaCha20Poly1305(rk).decrypt(bytes(4)+struct.pack('<Q',rx),b[i+2:i+2+n+16],aad));rx+=1;i+=2+n+16
   return decode(bytes(plain))
  # Transition boundary: plaintext final verify and encrypted INFO arrive in one input.
  send(p,request('POST','/pair-verify',m3)+encrypt(request('GET','/info')))
  assert untlv(decode(packet(p))[1])[6]==b'\x04';assert encrypted_response()[0]==200
  if scenario in ('bad_tag','replay','truncated_cipher'):
   encrypted=encrypt(request('GET','/info'))
   if scenario=='bad_tag':encrypted=encrypted[:-1]+bytes([encrypted[-1]^1])
   elif scenario=='truncated_cipher':encrypted=encrypted[:5]
   if scenario=='replay':send(p,encrypted);assert encrypted_response()[0]==200
   send(p,encrypted);err=finish(p,t,3);assert b'closes=1 setups=0 records=0' in err
   cases.append('router_'+scenario+'_cleanup');continue
  ident=2**64-1
  body=plistlib.dumps({'streamConnectionID':ident},fmt=plistlib.FMT_BINARY)
  send(p,encrypt(request('SETUP','/stream',body)));status,b=encrypted_response()
  if auth:
   assert status==200 and plistlib.loads(b)['TEST_ONLY_stream_key']==hkdf(shared,'DataStream-Salt'+str(ident),'DataStream-Output-Encryption-Key')
   send(p,encrypt(request('SETUP','/stream',body)));assert encrypted_response()[0]==200
   send(p,encrypt(request('RECORD','/stream')));assert encrypted_response()[0]==200
  else:assert status==400
  send(p,encrypt(request('TEARDOWN','/stream')));assert encrypted_response()[0]==200
  err=finish(p,t);assert b'closes=1' in err
  if auth:assert b'setups=2 records=1' in err
  else:assert b'setups=0 records=0' in err
  cases.append('verified_control_setup_stream_key_record_teardown' if auth else 'pair_verify_without_iap_auth_rejects_media')
 finally:
  t.cancel()
  if p.poll() is None:p.kill();p.wait()
for name,data in [('malformed_rtsp',b'POST /info RTSP/1.0\r\nContent-Length: 999999\r\n\r\n'),('truncated_request',b'POST /info RTSP/1.0\r\n'),('unverified_record',request('RECORD','/stream'))]:
 p,t=launch()
 try:
  send(p,data)
  if name=='unverified_record':assert decode(packet(p))[0]==400
  finish(p,t,0 if name=='unverified_record' else 3);cases.append(name)
 finally:
  t.cancel()
  if p.poll() is None:p.kill();p.wait()
report={'passed':True,'cases':cases,'wired_and_io_unit_suite':True,'synthetic_identity_only':True,'real_phone_tested':False,'real_ports_bound':False,'mmi_resources_acquired':False,
 'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+[Path(__file__).resolve()]+list((ROOT/'native-carplay/include').glob('cp_*.h'))}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-integration-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2));print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
