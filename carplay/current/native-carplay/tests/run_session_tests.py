"""Cross-check the real C codecs against Python plistlib; no phone is simulated as success."""
from pathlib import Path
import hashlib,json,plistlib,subprocess,uuid,random
ROOT=Path(__file__).resolve().parents[2]
out=ROOT/'work/native-carplay'/('session-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe'
files=[ROOT/'native-carplay'/x for x in ('tests/test_session.c','src/app.c','src/plist.c')]
binary=out/'test-session.exe'
c=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror',*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(c.stdout+c.stderr);assert c.returncode==0,c.stderr.decode(errors='replace')
r=subprocess.run([str(binary)],capture_output=True,check=True);(out/'policy.txt').write_bytes(r.stdout);print(r.stdout.decode().strip())
values=[{},[],{'Request':'GetValue','Label':'MMI3G','Key':'DevicePublicKey'},
        {'A':'中文 🚘 & < >','B':b'\x00\xff\x01','C':True,'D':False,'E':0,'F':2**64-1},
        {'nested':[{'value':b'X'*2048},[1,2,3],[]],'empty':'','bytes':bytes(range(256))},
        {'streams':[{'type':110,'width':800,'height':480,'fps':30}],'features':2**53+17},
        {'real':1.25,'negative':False}, {'speechMode':-1,'minimum':-(2**63),'maximum':2**63-1}]
count=0
for index,value in enumerate(values):
 for fmt in (plistlib.FMT_XML,plistlib.FMT_BINARY):
  if 'real' in value and fmt==plistlib.FMT_XML: continue
  inp=out/f'{index}-{fmt.name}.plist';inp.write_bytes(plistlib.dumps(value,fmt=fmt,sort_keys=False))
  xml=out/'out.xml';bp=out/'out.bplist'
  r=subprocess.run([str(binary),'plist',str(inp),'-' if 'real' in value else str(xml),str(bp)],capture_output=True)
  assert r.returncode==0,(inp,r.stderr)
  assert plistlib.loads(bp.read_bytes())==value
  if 'real' not in value: assert plistlib.loads(xml.read_bytes())==value
  count+=1
bad=[b'<plist version="1.0"><dict><key>a</key><true/><key>a</key><false/></dict></plist>',
 b'<!DOCTYPE x [<!ENTITY secret SYSTEM "file:///etc/passwd">]><plist version="1.0"><string>&secret;</string></plist>',
 b'<plist version="1.0"><string>&evil;</string></plist>',
 b'<plist version="1.0"><data>AB==</data></plist>',
 b'<plist version="1.0"><integer>18446744073709551616</integer></plist>',
 b'<plist version="1.0"><integer>-9223372036854775809</integer></plist>',
 b'<plist version="1.0">'+b'<array>'*20+b'<true/>'+b'</array>'*20+b'</plist>',
 b'<plist version="1.0"><dict><key>x</key></dict></plist>']
seed=plistlib.dumps({'value':[1,'two',b'abc']},fmt=plistlib.FMT_BINARY)
bad.extend([seed[:-1],seed[:8]+b'\xff'*len(seed[8:]),seed[:-32]+bytes(32)])
rejected=0
for index,data in enumerate(bad):
 inp=out/f'bad-{index}.plist';inp.write_bytes(data)
 r=subprocess.run([str(binary),'plist',str(inp),'-',str(out/'bad-output')],capture_output=True)
 assert r.returncode==3,(index,r.returncode);rejected+=1
report={'passed':True,'ami_policy_scenarios':10,'plist_cross_checks':count,'malformed_cases_rejected':rejected,
 'actual_mmi_source_events':False,'real_phone_tested':False,
 'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+[Path(__file__).resolve(),ROOT/'native-carplay/include/cp_app.h',ROOT/'native-carplay/include/cp_plist.h']}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-session-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
