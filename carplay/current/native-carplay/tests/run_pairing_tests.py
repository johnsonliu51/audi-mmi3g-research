"""Independent SRP client math and cryptography controller for the real C server."""
from pathlib import Path
import sys,subprocess,struct,json,hashlib,uuid,re,secrets,threading
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
ROOT=Path(__file__).resolve().parents[2];out=ROOT/'work/native-carplay'/('pairing-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
source=ROOT/'native-carplay';tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe'
files=[source/x for x in ('tests/test_pairing.c','src/pairing.c','src/control_cipher.c','vendor/monocypher/monocypher.c','vendor/monocypher/monocypher-ed25519.c')]
binary=out/'test-pairing.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror',*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
crypto=Path(sys.executable).parent/'DLLs/libcrypto-3-x64.dll'
controller=ed25519.Ed25519PrivateKey.generate();public=controller.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
pub=out/'controller-public.bin';pub.write_bytes(public)
own=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(32))).public_key()
def sha(data):return hashlib.sha512(data).digest()
def hkdf(key,salt,info):return HKDF(algorithm=hashes.SHA512(),length=32,salt=salt.encode(),info=info.encode()).derive(key)
def label(s):return bytes(4)+s.encode()
def tlv(items):
 out=bytearray()
 for kind,value in items:
  for pos in range(0,len(value) or 1,255):out.extend(bytes([kind,len(value[pos:pos+255])])+value[pos:pos+255])
 return bytes(out)
def parse(b):
 out={};pos=0
 while pos<len(b):
  kind,n=b[pos:pos+2];pos+=2;assert pos+n<=len(b);out[kind]=out.get(kind,b'')+b[pos:pos+n];pos+=n
 return out
def launch(mode):
 p=subprocess.Popen([str(binary),mode,str(crypto),str(pub)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
 timer=threading.Timer(15,p.kill);timer.start();return p,timer
def exchange(p,data):
 p.stdin.write(struct.pack('>I',len(data))+data);p.stdin.flush();head=p.stdout.read(4);assert len(head)==4
 n=struct.unpack('>I',head)[0];response=p.stdout.read(n);assert len(response)==n;return response
def finish(p,timer,expected=0):
 try:
  p.wait(timeout=5);error=p.stderr.read();assert p.returncode==expected,(p.returncode,error)
 finally:
  timer.cancel()
  if p.poll() is None:p.kill();p.wait()
# Read the group from the independently pinned Kotlin reference, not the C port.
reference=ROOT/'work/diplay-reference-20261029/source/shared/src/main/java/com/shilapi/xcertplay/airplay/Srp6a.kt'
N=int(''.join(re.findall(r'"([0-9A-F]{32,})"',reference.read_text())),16);assert N.bit_length()==3072
pad=lambda v:v.to_bytes(384,'big')
k=int.from_bytes(sha(pad(N)+pad(5)),'big')
cases=[]
for case in ('setup_complete','setup_bad_srp_proof','setup_zero_A','setup_bad_controller_signature'):
 p,timer=launch('setup')
 try:
  m2=parse(exchange(p,tlv([(6,b'\x01')])));assert m2[6]==b'\x02' and len(m2[3])==384 and len(m2[2])==16
  B=int.from_bytes(m2[3],'big');salt=m2[2];a=secrets.randbits(256);A=pow(5,a,N)
  x=int.from_bytes(sha(salt+sha(b'Pair-Setup:3939')),'big');u=int.from_bytes(sha(pad(A)+pad(B)),'big')
  S=pow((B-k*pow(5,x,N))%N,a+u*x,N);session=sha(S.to_bytes((S.bit_length()+7)//8,'big'))
  proof=sha(bytes(x^y for x,y in zip(sha(pad(N)),sha(b'\x05')))+sha(b'Pair-Setup')+salt+pad(A)+pad(B)+session)
  if case=='setup_bad_srp_proof':proof=bytes([proof[0]^1])+proof[1:]
  result=exchange(p,tlv([(6,b'\x03'),(3,bytes(384) if case=='setup_zero_A' else pad(A)),(4,proof)]))
  if case in ('setup_bad_srp_proof','setup_zero_A'):assert not result;finish(p,timer,3);cases.append(case);continue
  m4=parse(result);assert m4[4]==sha(pad(A)+proof+session)
  encryption=hkdf(session,'Pair-Setup-Encrypt-Salt','Pair-Setup-Encrypt-Info')
  sign_key=hkdf(session,'Pair-Setup-Controller-Sign-Salt','Pair-Setup-Controller-Sign-Info');signature=controller.sign(sign_key+b'controller'+public)
  if case=='setup_bad_controller_signature':signature=signature[:-1]+bytes([signature[-1]^1])
  sub=tlv([(1,b'controller'),(3,public),(10,signature)])
  response=exchange(p,tlv([(6,b'\x05'),(5,ChaCha20Poly1305(encryption).encrypt(label('PS-Msg05'),sub,None))]))
  if case=='setup_bad_controller_signature':assert not response;finish(p,timer,3);cases.append(case);continue
  m6=parse(response);assert m6[6]==b'\x06';sub=parse(ChaCha20Poly1305(encryption).decrypt(label('PS-Msg06'),m6[5],None))
  assert sub[1]==b'MMI3G-TEST-ACCESSORY' and sub[3]==own.public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
  own.verify(sub[10],hkdf(session,'Pair-Setup-Accessory-Sign-Salt','Pair-Setup-Accessory-Sign-Info')+sub[1]+sub[3]);finish(p,timer);cases.append(case)
 finally:
  timer.cancel()
  if p.poll() is None:p.kill();p.wait()
for case in ('verify_complete','verify_unknown_controller','verify_bad_signature','verify_zero_shared','verify_wrong_order','verify_duplicate_state'):
 p,timer=launch('verify')
 try:
  peer=x25519.X25519PrivateKey.generate();peer_pub=peer.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
  first=tlv([(6,b'\x01'),(3,bytes(32) if case=='verify_zero_shared' else peer_pub)])
  if case=='verify_wrong_order':first=tlv([(6,b'\x03')])
  if case=='verify_duplicate_state':first+=tlv([(6,b'\x01')])
  result=exchange(p,first)
  if case in ('verify_zero_shared','verify_wrong_order','verify_duplicate_state'):assert not result;finish(p,timer,3);cases.append(case);continue
  m2=parse(result);server_pub=m2[3];shared=peer.exchange(x25519.X25519PublicKey.from_public_bytes(server_pub));key=hkdf(shared,'Pair-Verify-Encrypt-Salt','Pair-Verify-Encrypt-Info')
  sub=parse(ChaCha20Poly1305(key).decrypt(label('PV-Msg02'),m2[5],None));assert sub[1]==b'MMI3G-TEST-ACCESSORY';own.verify(sub[10],server_pub+sub[1]+peer_pub)
  identity=b'unknown' if case=='verify_unknown_controller' else b'controller';signature=controller.sign(peer_pub+identity+server_pub)
  if case=='verify_bad_signature':signature=bytes([signature[0]^1])+signature[1:]
  sub=tlv([(1,identity),(10,signature)]);response=exchange(p,tlv([(6,b'\x03'),(5,ChaCha20Poly1305(key).encrypt(label('PV-Msg03'),sub,None))]))
  if case!='verify_complete':assert not response;finish(p,timer,3);cases.append(case);continue
  assert parse(response)[6]==b'\x04';assert p.stdout.read(4)==struct.pack('>I',64);keys=p.stdout.read(64)
  assert keys==hkdf(shared,'Control-Salt','Control-Write-Encryption-Key')+hkdf(shared,'Control-Salt','Control-Read-Encryption-Key');finish(p,timer);cases.append(case)
 finally:
  timer.cancel()
  if p.poll() is None:p.kill();p.wait()
read_key=bytes(range(32));write_key=bytes(reversed(range(32)));plaintext=bytes(range(256))*130
packets=[]
for counter,pos in enumerate(range(0,len(plaintext),16384)):
 part=plaintext[pos:pos+16384];header=struct.pack('<H',len(part));packets.append(header+ChaCha20Poly1305(read_key).encrypt(bytes(4)+struct.pack('<Q',counter),part,header))
for case,data,expected in [('control_duplex',b''.join(packets),0),('control_tag_rejected',packets[0][:-1]+bytes([packets[0][-1]^1]),3),
 ('control_nonce_replay',packets[0]+packets[0],3),('control_truncated',packets[0][:-1],3),('control_oversize',struct.pack('<H',16385),3)]:
 path=out/(case+'.input');path.write_bytes(data);output=out/(case+'.output');r=subprocess.run([str(binary),'cipher',str(path),str(output)],capture_output=True);assert r.returncode==expected,(case,r.stderr)
 if not expected:
  encoded=output.read_bytes();counter=0;plain=b''
  while encoded:
   n=struct.unpack('<H',encoded[:2])[0];plain+=ChaCha20Poly1305(write_key).decrypt(bytes(4)+struct.pack('<Q',counter),encoded[2:18+n],encoded[:2]);encoded=encoded[18+n:];counter+=1
  assert plain==plaintext
 cases.append(case)
report={'passed':True,'independent_controller_cases':cases,'srp3072_sha512_verified':True,'ed25519_x25519_verify_and_control_keys_verified':True,
 'real_phone':False,'qnx_execution':False,'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+[Path(__file__).resolve(),source/'include/cp_pairing.h',source/'include/cp_control_cipher.h',reference]}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-pairing-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2));print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
