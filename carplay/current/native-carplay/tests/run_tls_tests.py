"""Real OpenSSL C memory-BIO interoperability against Python TLS, synthetic keys only."""
from pathlib import Path
import sys,subprocess,ssl,struct,json,hashlib,uuid,datetime,threading
from cryptography import x509
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.x509.oid import NameOID
ROOT=Path(__file__).resolve().parents[2]
out=ROOT/'work/native-carplay'/('tls-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe';source=ROOT/'sources/native-runtime/native-runtime/source/src'
files=[ROOT/'native-carplay/tests/test_tls.c',ROOT/'native-carplay/src/tls_openssl.c']
binary=out/'test-tls.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(source),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'MMI SYNTHETIC TLS PEER')])
now=datetime.datetime.now(datetime.timezone.utc)
cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key()).serial_number(1).not_valid_before(now-datetime.timedelta(days=1)).not_valid_after(now+datetime.timedelta(days=1)).sign(key,hashes.SHA256()))
key_path=out/'SYNTHETIC-TLS-ONLY.key';cert_path=out/'SYNTHETIC-TLS-ONLY.pem'
key_path.write_bytes(key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
cert_path.write_bytes(cert.public_bytes(serialization.Encoding.PEM))
ssl_lib=Path(sys.executable).parent/'DLLs/libssl-3-x64.dll';crypto_lib=ssl_lib.with_name('libcrypto-3-x64.dll')
context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.minimum_version=ssl.TLSVersion.TLSv1_2;context.load_cert_chain(cert_path,key_path)
cases=[]
for case in ('duplex','handshake_timeout','handshake_eof','mismatched_pairing_root'):
 i,o=ssl.MemoryBIO(),ssl.MemoryBIO();peer=context.wrap_bio(i,o,server_side=True);ready=False;plain=b'';queue=bytearray()
 kp=key_path
 if case=='mismatched_pairing_root':
  kp=out/'SYNTHETIC-MISMATCH.key';kp.write_bytes(rsa.generate_private_key(public_exponent=65537,key_size=2048).private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
 p=subprocess.Popen([str(binary),str(kp),str(cert_path),str(ssl_lib),str(crypto_lib)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
 timer=threading.Timer(15,p.kill);timer.start()
 try:
  while True:
   head=p.stdout.read(4)
   if not head: break
   assert len(head)==4
   n=struct.unpack('>I',head)[0];assert n<65536
   if n:
    packet=p.stdout.read(n);assert len(packet)==n;i.write(packet)
    try:
     if not ready: peer.do_handshake();ready=True
     if ready:
      try:
       plain+=peer.read(4096)
       if plain==b'MMI_TLS_TEST':peer.write(b'ACK_MMI!')
      except ssl.SSLWantReadError:pass
    except ssl.SSLWantReadError:pass
    queue.extend(o.read())
   else:
    if case=='handshake_timeout':p.stdin.write(struct.pack('>I',0xffffffff))
    elif case=='handshake_eof':p.stdin.write(struct.pack('>I',0))
    else:
     assert queue,'C requested input without pending TLS output'
     part=queue[:4096];del queue[:len(part)];p.stdin.write(struct.pack('>I',len(part))+part)
    p.stdin.flush()
  p.wait(timeout=5);error=p.stderr.read()
  expected=0 if case=='duplex' else 3
  assert p.returncode==expected,(case,p.returncode,error)
  if case=='duplex':assert plain==b'MMI_TLS_TEST' and b'PASS' in error
  cases.append(case)
 finally:
  timer.cancel()
  if p.poll() is None:p.kill();p.wait()
report={'passed':True,'actual_c_tls_cases':cases,'synthetic_keys_only':True,'real_phone':False,'qnx_execution':False,
 'sources':{str(f.relative_to(ROOT)):hashlib.sha256(f.read_bytes()).hexdigest() for f in files+[ROOT/'native-carplay/include/cp_tls.h',Path(__file__).resolve()]}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-tls-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
