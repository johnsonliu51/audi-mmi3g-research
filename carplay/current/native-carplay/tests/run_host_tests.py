"""Compile and execute the real C modules on Windows using synthetic identities."""
from datetime import datetime,timezone,timedelta
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import uuid
from cryptography import x509
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import ec,utils
from cryptography.hazmat.primitives.serialization import pkcs7
from cryptography.x509.oid import NameOID

ROOT=Path(__file__).resolve().parents[2]
out=ROOT/'work/native-carplay'/('host-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe'
crypto=Path(sys.executable).parent/'DLLs/libcrypto-3-x64.dll'
assert crypto.is_file()
source=ROOT/'sources/native-runtime/native-runtime/source/src'
files=[ROOT/'native-carplay/tests/test_core.c']+[ROOT/'native-carplay/src'/name for name in ('auth.c','der.c','identity_openssl.c')]+[source/'protocol/iap2_csm.c']
binary=out/'test-core.exe'
compiled=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(source),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(compiled.stdout+compiled.stderr)
assert compiled.returncode==0,compiled.stderr.decode(errors='replace')
result=subprocess.run([str(binary)],capture_output=True,check=True)
(out/'core-tests.txt').write_bytes(result.stdout+result.stderr)
print(result.stdout.decode().strip())
usb_source=ROOT/'native-carplay/src/usb_qnx.c'
usb_original=usb_source.read_text()
usb_model=usb_original.replace('#include "../include/cp_usb.h"','#include "cp_usb.h"')
headers='#include <sys/usbdi.h>\n#include <dlfcn.h>\n#include <pthread.h>\n#include <time.h>\n#include <errno.h>'
assert usb_model.count(headers)==1
usb_model=usb_model.replace(headers,'#include "usb_test_compat.h"')
(out/'backend-under-test.c').write_text(usb_model)
usb_test=ROOT/'native-carplay/tests/test_usb.c'
usb_compat=ROOT/'native-carplay/tests/usb_test_compat.h'
usb_binary=out/'test-usb.exe'
usb_compiled=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(out),
    '-I'+str(ROOT/'native-carplay/include'),'-I'+str(usb_test.parent),str(usb_test),'-o',str(usb_binary)],capture_output=True)
(out/'usb-compiler.txt').write_bytes(usb_compiled.stdout+usb_compiled.stderr)
assert usb_compiled.returncode==0,usb_compiled.stderr.decode(errors='replace')
usb_result=subprocess.run([str(usb_binary)],capture_output=True,check=True)
(out/'usb-tests.txt').write_bytes(usb_result.stdout+usb_result.stderr)
print(usb_result.stdout.decode().strip())
key=ec.generate_private_key(ec.SECP256R1())
name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,'MMI3G SYNTHETIC TEST ONLY')])
cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key()).serial_number(1)
      .not_valid_before(datetime(2025,1,1,tzinfo=timezone.utc)).not_valid_after(datetime(2030,1,1,tzinfo=timezone.utc)).sign(key,hashes.SHA256()))
valid=out/'SYNTHETIC-NOT-MFI';valid.mkdir()
encoded_key=key.private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.PKCS8,serialization.NoEncryption())
encoded_cert=pkcs7.serialize_certificates([cert],serialization.Encoding.DER)
(valid/'identity.pk8').write_bytes(encoded_key);(valid/'certificate.p7b').write_bytes(encoded_cert)
signed=subprocess.run([str(binary),'identity',str(valid),str(crypto)],capture_output=True,check=True)
raw=bytes.fromhex(signed.stdout.decode().strip().split('=')[1]);assert len(raw)==64
der=utils.encode_dss_signature(int.from_bytes(raw[:32],'big'),int.from_bytes(raw[32:],'big'))
key.public_key().verify(der,b'\x42'*32,ec.ECDSA(utils.Prehashed(hashes.SHA256())))
cases=['real_c_p256_digest_signature_verified_without_double_hash','pkcs7_single_certificate_and_key_match']
for case in ('mismatched_key','malformed_certificate','missing_key','oversize_key','non_p256_key'):
    directory=out/case;directory.mkdir()
    (directory/'certificate.p7b').write_bytes(encoded_cert)
    data=encoded_key
    if case=='mismatched_key': data=ec.generate_private_key(ec.SECP256R1()).private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.PKCS8,serialization.NoEncryption())
    elif case=='malformed_certificate': (directory/'certificate.p7b').write_bytes(encoded_cert[:-1])
    elif case=='oversize_key': data=b'X'*16385
    elif case=='non_p256_key': data=ec.generate_private_key(ec.SECP384R1()).private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.PKCS8,serialization.NoEncryption())
    if case!='missing_key': (directory/'identity.pk8').write_bytes(data)
    rejected=subprocess.run([str(binary),'identity',str(directory),str(crypto)],capture_output=True)
    assert rejected.returncode==3,(case,rejected.stdout,rejected.stderr)
    cases.append(case+'_rejected')
report={'passed':True,'real_c_tests':result.stdout.decode().strip(),'identity_cases':cases,
        'usb_semantic_tests':usb_result.stdout.decode().strip(),
        'usb_model_scope':'Production backend logic, host-only USB types/loader/clock. Not QNX ABI, concurrency, or real USB verification.',
        'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
        'sources':{str(path.relative_to(ROOT)):hashlib.sha256(path.read_bytes()).hexdigest() for path in files},
        'synthetic_identity_only':True,'real_phone_tested':False,'qnx_execution':False,
        'note':'Fixture private keys are generated test material, never packaged as runtime identity.'}
for path in (usb_source,usb_test,usb_compat,Path(__file__).resolve()):
    report['sources'][str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
(out/'report.json').write_text(json.dumps(report,indent=2))
(ROOT/'work/native-carplay/latest-host-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2))
print(json.dumps({'passed':True,'identity_cases':len(cases),'evidence':str(out),'phone_acceptance':False},indent=2))
