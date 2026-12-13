"""Build the Public Review preflight with the receiver's SH toolchain."""
from pathlib import Path
import os, subprocess, tempfile
here = Path(__file__).resolve().parent
source = here.parent / 'r11'
with tempfile.TemporaryDirectory() as tmp:
    tree = Path(tmp)
    (tree / 'port').mkdir()
    (tree / 'port/space.c').write_bytes((here / 'space.c').read_bytes())
    (tree / 'qnx-sources.txt').write_text('port/space.c\n')
    (tree / 'build-qnx.sh').write_bytes((source / 'build-qnx.sh').read_bytes())
    (tree / 'lwip/src/include').mkdir(parents=True)
    env = dict(os.environ, LWIP_ROOT=str(tree / 'lwip'))
    subprocess.run(['sh', tree / 'build-qnx.sh', tree / 'build'], env=env, check=True)
    (Path.cwd() / 'review-space').write_bytes((tree / 'build/mmi-carplay-live').read_bytes())
