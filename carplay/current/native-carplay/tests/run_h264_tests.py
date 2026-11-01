"""Real C software decoding, pixel-for-pixel compared with independent FFmpeg."""
from pathlib import Path
import subprocess,hashlib,json,uuid
ROOT=Path(__file__).resolve().parents[2];out=ROOT/'work/native-carplay'/('h264-tests-'+uuid.uuid4().hex[:8]);out.mkdir(parents=True)
native=ROOT/'native-carplay';source=ROOT/'sources/native-runtime/native-runtime/source/src'
files=sorted(p for p in (native/'vendor/h264bsd').glob('h264bsd_*.c') if p.name!='h264bsd_sei.c')+[native/'src'/n for n in ('h264.c','h264_memory.c','h264_bench.c')]
tcc=ROOT/'work/windows-tools/tcc-0.9.27/tcc/tcc.exe';binary=out/'test-h264.exe'
r=subprocess.run([str(tcc),'-std=c99','-Wall','-Werror','-I'+str(source),*map(str,files),'-o',str(binary)],capture_output=True)
(out/'compiler.txt').write_bytes(r.stdout+r.stderr);assert r.returncode==0,r.stderr.decode(errors='replace')
media=ROOT/'work/carplay-validation-20261030/media';manifest=json.loads((media/'manifest.json').read_text())
ffmpeg=ROOT/'work/windows-tools/imageio-ffmpeg-0.7.0/ffmpeg-win-x86_64-v7.1.exe';cases=[];total=0
for item in manifest['video']:
 path=media/(item['name']+'.h264');yuv=out/(item['name']+'.yuv')
 r=subprocess.run([str(binary),str(path),str(yuv)],capture_output=True)
 (out/(item['name']+'.txt')).write_bytes(r.stdout+r.stderr)
 baseline='baseline' in item['name']
 assert r.returncode==(0 if baseline else 2),(item['name'],r.returncode,r.stdout,r.stderr)
 if baseline:
  decoded=subprocess.run([str(ffmpeg),'-v','error','-i',str(path),'-pix_fmt','yuv420p','-f','rawvideo','-'],capture_output=True,check=True)
  actual=yuv.read_bytes();assert actual==decoded.stdout,item['name']
  assert len(actual)==item['width']*item['height']*3//2*item['expected_frames']
  assert b'decoder_heap_after_shutdown=0' in r.stdout;total+=item['expected_frames']
  digest=hashlib.sha256(actual).hexdigest();yuv.unlink() # Keep hashes, avoid retaining hundreds of MB of raw fixtures.
 else:
  assert yuv.stat().st_size==0;yuv.unlink();digest=None
 cases.append({'name':item['name'],'result':'all_pixels_equal_to_ffmpeg' if baseline else 'unsupported_profile_rejected','frames':item['expected_frames'] if baseline else 0,'decoded_sha256':digest})
report={'passed':True,'software_decoder_cases':cases,'pc_decoded_frames_pixel_verified':total,
 'mmi_fps_tested':False,'mmi_display_tested':False,'software_decoder_maximum':'800x480 baseline, 6MiB decoder allocation cap',
 'sources':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files+[native/'include/cp_h264.h',Path(__file__).resolve()]}}
(out/'report.json').write_text(json.dumps(report,indent=2));(ROOT/'work/native-carplay/latest-h264-tests.json').write_text(json.dumps({'directory':str(out.relative_to(ROOT)),**report},indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
