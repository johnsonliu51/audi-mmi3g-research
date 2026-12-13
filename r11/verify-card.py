#!/usr/bin/env python3
"""Read-only preflight for the historical clean1 development-card payload."""
import argparse
from pathlib import Path
import subprocess
import sys

PAYLOAD = "joint-diag/carplay-phone-first-20261119/"
EXPECTED = {
    "R11.sh": (3690593769, 9833),
    "joint-diag/run.sh": (335465310, 2161),
    "provision-mfi.sh": (2851679923, 2577),
    "r11-space": (3112215014, 5900),
    "joint-diag/r11-menu/menu-overlay.jar": (369140356, 41762),
    "joint-diag/r11-menu/carplay-icon-v1.png": (532695309, 1299),
    PAYLOAD + "bounded.sh": (774447657, 1709),
    PAYLOAD + "checksums.txt": (357746808, 214),
    PAYLOAD + "config-sync": (2508607911, 7805),
    PAYLOAD + "crypto-selftest": (3705516203, 14563),
    PAYLOAD + "libmmi-tlscrypto.so": (3262183104, 2309384),
    PAYLOAD + "lifecycle.sh": (3292970878, 1824),
    PAYLOAD + "mmi-carplay-live": (3342078228, 514102),
    PAYLOAD + "random": (3202544878, 23264),
    PAYLOAD + "run-live.sh": (577963787, 12135),
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("card", type=Path)
    p.add_argument("--trial", action="store_true", help="also check the original trial media sample")
    args = p.parse_args()
    expected = dict(EXPECTED)
    if args.trial:
        expected["R9DSP.MP4"] = (2212021868, 552097)
    if not args.card.is_dir():
        p.error("card root is not a directory")
    failures = 0
    for name, want in expected.items():
        path = args.card / name
        # Refuse symlink components within the provided card root.
        parts = Path(name).parts
        if any((args.card.joinpath(*parts[:i])).is_symlink() for i in range(1, len(parts) + 1)) or not path.is_file():
            print("MISSING/INVALID", name)
            failures += 1
            continue
        try:
            with path.open("rb") as stream:
                output = subprocess.check_output(["cksum"], stdin=stream, text=True)
            actual = tuple(map(int, output.split()[:2]))
        except (OSError, ValueError, subprocess.CalledProcessError) as exc:
            print("CHECK ERROR", name, exc)
            failures += 1
            continue
        if actual != want:
            print("MISMATCH", name, "expected", want, "actual", actual)
            failures += 1
        else:
            print("OK", name)
    print("Historical clean1 payload:", "FAILED" if failures else "MATCHED")
    print("Fresh-install bootstrap, authorization and CarPlay operation are NOT verified.")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
