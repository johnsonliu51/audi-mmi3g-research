#!/usr/bin/env python3
"""Offline PR1 file check. Reads only the paths in the distributed manifest."""
from pathlib import Path, PurePosixPath
import hashlib, sys, stat

def inspect(root):
    bad = []
    seen = set()
    for row in (root/'SHA256SUMS').read_text('ascii').splitlines():
        expected, rel = row.split('  ',1)
        parts = PurePosixPath(rel).parts
        if (not parts or rel in seen or rel.startswith('/') or ':' in rel or '\\' in rel
                or '..' in parts or any(p.casefold().rstrip(' .') == 'mfi' for p in parts)
                or len(expected)!=64 or any(c not in '0123456789abcdef' for c in expected)):
            raise ValueError('Invalid manifest entry')
        seen.add(rel)
        try:
            p = root
            for name in parts:
                p = p/name
                meta = p.lstat()
                if stat.S_ISLNK(meta.st_mode) or getattr(meta,'st_file_attributes',0)&1024:
                    raise ValueError('Linked component')
            if not stat.S_ISREG(meta.st_mode) or hashlib.sha256(p.read_bytes()).hexdigest()!=expected:
                bad.append(rel)
        except (OSError, ValueError):
            bad.append(rel)
    if not {'ACTION.txt','joint-diag/run.sh','joint-diag/review/app/receiver/mmi-carplay-live'}<=seen:
        raise ValueError('Incomplete manifest')
    for rel in bad: print('MISSING OR CHANGED',rel)
    print(len(seen),'release files checked,',len(bad),'mismatches')
    return int(bool(bad))

if __name__=='__main__':
    sys.exit(inspect(Path(__file__).resolve().parent))
