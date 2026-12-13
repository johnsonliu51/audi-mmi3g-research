#!/usr/bin/env python3
"""Verify the public R11 source inventory and compile synthetic transport and audio tests."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('--cc', default=os.environ.get('CC', 'gcc'))
args = parser.parse_args()
spec = json.loads((root / 'build-inputs.json').read_bytes())
units = (root / 'qnx-sources.txt').read_text().splitlines()
if units != spec['sources'] or len(set(units)) != 98:
    raise SystemExit('Unexpected translation unit list or order')
expected = json.loads((root / 'source-hashes.json').read_bytes())
for name, checksum in expected.items():
    path = root / name
    if not path.is_file():
        raise SystemExit(f'Missing {name}. Initialize the pinned lwIP submodule first.')
    data = path.read_bytes().replace(b'\r\n', b'\n')
    if hashlib.sha256(data).hexdigest() != checksum:
        raise SystemExit('Source differs from R11 inventory: ' + name)
if set(units) - set(expected):
    raise SystemExit('Source inventory is incomplete')
print(f'Checked {len(expected)} files including all {len(units)} QNX translation units.')
port = root / 'port'
tests = root.parent / 'tests'
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    # The R11 trace callback retains one unused compatibility argument.
    adapter = work / 'test_ncm.c'
    fixture = (tests / 'test_ncm.c').read_text()
    adapter.write_text(fixture.replace('trace_feed(&stream, ', 'trace_feed(&stream, NULL, '))
    for name, files in [
        ('ncm', [adapter, port/'ncm_ntb16.c', port/'ncm_stream.c']),
        ('audio', [tests/'test_audio_ring.c', port/'audio_ring.c']),
    ]:
        exe = work / (name + ('.exe' if os.name == 'nt' else ''))
        subprocess.run([args.cc, '-std=c99', '-Wall', '-I' + str(port), *files, '-o', exe], check=True)
        subprocess.run([exe], check=True, timeout=20)
        print(name + ' passed')
