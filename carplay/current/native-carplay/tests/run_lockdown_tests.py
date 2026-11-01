"""Verify exact plaintext pairing requests and independent certificate signatures."""
from pathlib import Path
import sys,json,plistlib,subprocess,struct,uuid,hashlib
from cryptography import x509
from cryptography.hazmat.primitives import serialization,hashes
from cryptography.hazmat.primitives.asymmetric import rsa,padding
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from create_lockdown_pair_record import generate
out=ROOT/'work/native-carplay'/('lockdown-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe';source=ROOT/'sources/native-runtime/native-runtime/source/src'
files=[ROOT/'native-carplay'/x for x in ('tests/test_lockdown.c','src/lockdown.c','src/plist.c','src/tls_openssl.c')]+[source/'protocol/lockdown_channel.c']
binary=out/'test-lockdown.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(source),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
device=rsa.generate_private_key(public_exponent=65537,key_size=2048)
values={'DevicePublicKey':device.public_key().public_bytes(serialization.Encoding.PEM,serialization.PublicFormat.PKCS1),'WiFiAddress':'02:00:00:00:00:01'}
public,private=generate(values)
root=x509.load_pem_x509_certificate(private['RootCertificate']);root_key=serialization.load_pem_private_key(private['RootPrivateKey'],None)
assert root.public_key().public_numbers()==root_key.public_key().public_numbers()
for name in ('RootCertificate','HostCertificate','DeviceCertificate'):
 cert=x509.load_pem_x509_certificate(private[name]);root.public_key().verify(cert.signature,cert.tbs_certificate_bytes,padding.PKCS1v15(),hashes.SHA256())
assert x509.load_pem_x509_certificate(private['DeviceCertificate']).public_key().public_numbers()==device.public_key().public_numbers()
pair=out/'SYNTHETIC-PAIRING-ONLY.plist';pair.write_bytes(plistlib.dumps(private,sort_keys=False))
def packet(value):
 b=plistlib.dumps(value,sort_keys=False);return struct.pack('>I',len(b))+b
cases=[]
for case,mode,error,expected in [('pair_accepted','pair',None,0),('pair_pending','pair','PairingDialogResponsePending',1),
 ('pair_denied','pair','UserDeniedPairing',2),('phone_locked','pair','PasswordProtected',3),('pair_remote_error','pair','InvalidHostID',-20),
 ('public_key_get','get',None,0),('wrong_reply_request','get',None,-21)]:
 answer={'Request':'Pair' if mode=='pair' else 'GetValue'}
 if error:answer['Error']=error
 if mode=='get':answer['Value']=values['DevicePublicKey']
 if case=='wrong_reply_request':answer['Request']='Unrelated'
 data=(packet({'Request':'SetValue'}) if mode=='pair' else b'')+packet(answer)
 responses=out/(case+'-response.bin');responses.write_bytes(data);requests=out/(case+'-requests.bin')
 r=subprocess.run([str(binary),str(responses),str(requests),str(pair),mode,str(expected)],capture_output=True)
 assert r.returncode==0,(case,r.returncode,r.stderr)
 raw=requests.read_bytes();messages=[]
 while raw:
  n=struct.unpack('>I',raw[:4])[0];messages.append(plistlib.loads(raw[4:4+n]));raw=raw[4+n:]
 if mode=='pair':
  assert messages[0]['Key']=='UntrustedHostBUID' and messages[0]['Value']==private['SystemBUID']
  assert messages[1]['PairRecord']==public and messages[1]['ProtocolVersion']=='2' and messages[1]['PairingOptions']['ExtendedPairingErrors'] is True
  assert b'PRIVATE KEY' not in requests.read_bytes()
 else:assert messages[0]['Key']=='DevicePublicKey' and messages[0]['Request']=='GetValue'
 cases.append(case)
report={'passed':True,'native_lockdown_cases':cases,'synthetic_pairing_certificates_verified':3,
 'private_key_sent_in_pair_request':False,'real_phone':False,'qnx_execution':False,
 'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+[ROOT/'tools/create_lockdown_pair_record.py',Path(__file__).resolve()]}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-lockdown-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2));print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
