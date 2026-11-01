"""Cross-library crypto and real H.264 receive-byte checks; no MMI decoding claim."""
from pathlib import Path
import sys,subprocess,struct,json,hashlib,uuid,datetime,re
from cryptography import x509
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ec,utils,x25519,ed25519
from cryptography.hazmat.primitives.serialization import pkcs7
from cryptography.hazmat.primitives.ciphers import Cipher,algorithms,modes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.x509.oid import NameOID
ROOT=Path(__file__).resolve().parents[2];out=ROOT/'work/native-carplay'/('media-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe';source=ROOT/'sources/native-runtime/native-runtime/source/src'
files=[ROOT/'native-carplay'/x for x in ('tests/test_media.c','src/screen.c','src/rtsp.c','src/sap.c','src/selftest.c','src/plist.c','src/identity_openssl.c','src/der.c','vendor/monocypher/monocypher.c','vendor/monocypher/monocypher-ed25519.c')]+[source/'protocol/avc_nal.c']
files += [ROOT/'native-carplay/src'/name for name in ('h264.c','h264_memory.c')]+sorted(p for p in (ROOT/'native-carplay/vendor/h264bsd').glob('h264bsd_*.c') if p.name!='h264bsd_sei.c')
binary=out/'test-media.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(source),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
cases=[]
r=subprocess.run([str(binary),'selftest'],capture_output=True);assert r.returncode==0,r.stdout+r.stderr;cases.append('on_target_selftest_code_on_windows')
def run(mode,name,data,expected=0):
 path=out/(name+'.input');path.write_bytes(data);output=out/(name+'.output')
 r=subprocess.run([str(binary),mode,str(path),str(output)],capture_output=True)
 assert r.returncode==expected,(name,r.returncode,r.stderr)
 cases.append(name);return output.read_bytes(),r.stderr
payload=b'\x00\x01\xffhello'
req=b'POST /info RTSP/1.0\r\nCSeq: 12\r\nContent-Length: '+str(len(payload)).encode()+b'\r\n\r\n'+payload
body,metadata=run('rtsp','fragmented_binary_body_and_pipelining',req+b'OPTIONS * RTSP/1.0\r\nCSeq: 13\r\n\r\n')
assert payload in body and b'CSeq: 12\r\n' in body and b'CSeq: 13\r\n' in body and b'rtsp_callbacks=2' in metadata
for name,data in [('duplicate_length',b'POST /info RTSP/1.0\r\nContent-Length: 0\r\nContent-Length: 1\r\n\r\n'),
 ('duplicate_cseq',b'POST /info RTSP/1.0\r\nCSeq: 1\r\nCSeq: 2\r\n\r\n'),
 ('chunked_unsupported',b'POST /info RTSP/1.0\r\nTransfer-Encoding: chunked\r\n\r\n'),
 ('oversize_body',b'POST /info RTSP/1.0\r\nContent-Length: 131073\r\n\r\n'),
 ('header_limit',b'OPTIONS * RTSP/1.0\r\nX: '+b'x'*16384+b'\r\n\r\n'),
 ('truncated_body',req[:-1]),('bare_lf',b'POST /info\nINJECT RTSP/1.0\r\n\r\n')]:run('rtsp',name,data,3)
# Use the actual prepared 800x480 H.264 fixture, not arbitrary video bytes.
video=ROOT/'work/carplay-validation-20261030/media/target-800x480-30-baseline.h264'
nals=[n for n in re.split(b'\x00\x00\x00\x01|\x00\x00\x01',video.read_bytes()) if n]
sps=next(n for n in nals if n[0]&31==7);pps=next(n for n in nals if n[0]&31==8)
idr=next(n for n in nals if n[0]&31==5);pred=next(n for n in nals if n[0]&31==1)
avcc=b'\x01'+sps[1:4]+b'\xff\xe1'+struct.pack('>H',len(sps))+sps+b'\x01'+struct.pack('>H',len(pps))+pps
def header(kind,length):
 b=bytearray(128);struct.pack_into('<I',b,0,length);b[4]=kind;return bytes(b)
config=header(1,len(avcc))+avcc
key=bytes(range(32));aead=ChaCha20Poly1305(key)
def frame(nal,counter):
 plain=struct.pack('>I',len(nal))+nal;head=header(0,len(plain)+16)
 return head+aead.encrypt(bytes(4)+struct.pack('<Q',counter),plain,head)
result,meta=run('screen','authenticated_h264_stream_fragmentation',config+frame(pred,0)+frame(idr,1)+frame(pred,2))
expected=b'\0\0\0\1'+sps+b'\0\0\0\1'+pps+b'\0\0\0\1'+idr+b'\0\0\0\1'+pred
assert result==expected and b'frames=2' in meta
decoded=out/'received-native.h264';decoded.write_bytes(result)
ffmpeg=ROOT/'work/windows-tools/imageio-ffmpeg-0.7.0/ffmpeg-win-x86_64-v7.1.exe'
r=subprocess.run([str(ffmpeg),'-v','error','-f','h264','-i',str(decoded),'-f','framemd5','-'],capture_output=True)
assert r.returncode==0,r.stderr
assert sum(bool(line.strip()) and not line.startswith(b'#') for line in r.stdout.splitlines())==2
(out/'received-native.framemd5').write_bytes(r.stdout);cases.append('received_h264_two_frames_pc_decoded')
actual_pixels,metadata=run('screen-decode','encrypted_screen_to_real_c_decoder',config+frame(idr,0)+frame(pred,1))
reference_pixels=subprocess.run([str(ffmpeg),'-v','error','-f','h264','-i',str(decoded),'-pix_fmt','yuv420p','-f','rawvideo','-'],capture_output=True,check=True).stdout
assert actual_pixels==reference_pixels and b'real_cpu_decoder_frames=2' in metadata
for name,data in [('screen_truncated',config+frame(idr,0)[:-1]),('screen_aead_tag_rejected',config+frame(idr,0)[:-1]+bytes([frame(idr,0)[-1]^1])),
 ('screen_nonce_replay_rejected',config+frame(idr,0)+frame(idr,0)),('screen_before_configuration',frame(idr,0)),
 ('screen_oversize_rejected',header(0,524305)),('screen_bad_config',header(1,5)+b'\x01\x00\x00\x00\x00')]:run('screen',name,data,3)
# Primitive cross checks use a separately maintained crypto implementation.
message=b'MMI portable crypto test';result,_=run('primitive','ed25519_and_hkdf_sha512',message)
private=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(32)))
assert result[:32]==private.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
assert result[32:96]==private.sign(message)
assert result[96:]==HKDF(algorithm=hashes.SHA512(),length=32,salt=b'salt',info=b'info').derive(b'ikm')
# Actual C /auth-setup: X25519 -> SHA1 derivation -> AES-CTR -> real P256 digest signature.
identity=out/'SYNTHETIC-MFI-SHAPE-NOT-TRUSTED';identity.mkdir();signing=ec.generate_private_key(ec.SECP256R1())
name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'SYNTHETIC SAP TEST ONLY')]);now=datetime.datetime.now(datetime.timezone.utc)
cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(signing.public_key()).serial_number(1).not_valid_before(now-datetime.timedelta(days=1)).not_valid_after(now+datetime.timedelta(days=1)).sign(signing,hashes.SHA256()))
(identity/'identity.pk8').write_bytes(signing.private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
cert_blob=pkcs7.serialize_certificates([cert],serialization.Encoding.DER);(identity/'certificate.p7b').write_bytes(cert_blob)
peer=x25519.X25519PrivateKey.generate();peer_pub=peer.public_key().public_bytes(serialization.Encoding.Raw,serialization.PublicFormat.Raw)
crypto=Path(sys.executable).parent/'DLLs/libcrypto-3-x64.dll'
for name,request,success in [('sap_actual_crypto',b'\x01'+peer_pub,True),('sap_invalid_version',b'\x02'+peer_pub,False),('sap_zero_shared_secret',b'\x01'+bytes(32),False)]:
 inp=out/(name+'.input');inp.write_bytes(request);output=out/(name+'.output')
 r=subprocess.run([str(binary),'sap',str(identity),str(crypto),str(inp),str(output)],capture_output=True)
 assert r.returncode==(0 if success else 3),(name,r.stderr)
 if success:
  response=output.read_bytes();public=response[:32];n=struct.unpack_from('>I',response,32)[0];assert response[36:36+n]==cert_blob
  assert struct.unpack_from('>I',response,36+n)[0]==64
  shared=peer.exchange(x25519.X25519PublicKey.from_public_bytes(public));aes_key=hashlib.sha1(b'AES-KEY'+shared).digest()[:16];iv=hashlib.sha1(b'AES-IV'+shared).digest()[:16]
  raw=Cipher(algorithms.AES(aes_key),modes.CTR(iv)).decryptor().update(response[40+n:]);assert len(raw)==64
  der=utils.encode_dss_signature(int.from_bytes(raw[:32],'big'),int.from_bytes(raw[32:],'big'))
  signing.public_key().verify(der,hashlib.sha256(public+peer_pub).digest(),ec.ECDSA(utils.Prehashed(hashes.SHA256())))
 cases.append(name)
report={'passed':True,'cases':cases,'real_c_crypto_verified':True,'h264_received_bytes_verified':True,
 'mmi_decoder_executed':False,'real_phone':False,'synthetic_keys_only':True,
 'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+list((ROOT/'native-carplay/include').glob('*.h'))+[Path(__file__).resolve()]}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-media-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
