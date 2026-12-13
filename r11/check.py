#!/usr/bin/env python3
"""Verify R11 sources and run synthetic USB, pairing, NCM and audio tests."""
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
    # Compile the actual RX implementation against scripted usbdi callbacks.
    # The rest of the backend requires proprietary QNX headers.
    native = port / 'native' / 'src'
    protocol = port / 'protocol'
    usb = (native / 'usb_qnx.c').read_text()
    (work / 'rx.inc').write_text(usb[usb.index('int cp_usb_read('):])
    for name, files in [
        ('ncm', [adapter, port/'ncm_ntb16.c', port/'ncm_stream.c']),
        ('audio', [tests/'test_audio_ring.c', port/'audio_ring.c']),
        ('configuration', [tests/'test_phone_config.c']),
        ('pair', [tests/'test_pair_transport.c', native/'lockdown.c', native/'plist.c',
                  native/'tls_openssl.c', protocol/'lockdown_channel.c',
                  protocol/'usbmux_host.c', protocol/'usbmux_codec.c']),
    ]:
        exe = work / (name + ('.exe' if os.name == 'nt' else ''))
        flags = ['-std=c99', '-Wall', '-I' + str(port), '-I' + str(work)]
        if name == 'pair':
            flags += ['-Wno-misleading-indentation', '-pthread']
        libs = ['-ldl'] if name == 'pair' and os.name != 'nt' else []
        subprocess.run([args.cc, *flags, *files, *libs, '-o', exe], check=True)
        result = subprocess.run([exe], capture_output=True, timeout=20)
        if result.returncode:
            print((result.stdout + result.stderr).decode(errors='replace'))
            result.check_returncode()
        print(name + ' passed')
