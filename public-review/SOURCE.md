# R11 pair-rx1 · Public Review 1 sources

The SD archive contains the K0742 development application. It needs an authorized
local execution entry and a compatible USB policy. The public application does
not provide a factory bootstrap, install a boot hook or change USB settings.

## Verify and build

On Linux with Python 3.10+, GCC, POSIX semaphores and mksh, run these commands
from this directory. Supply the path to the original distributed SD archive.

```sh
python3 r11/check.py --cc gcc
python3 public-review/test_install.py /path/to/R11-pair-rx1-PR1.zip
```

For the target build, set QNX_HOST and QNX_TARGET to a licensed 6.3.2 Linux
SH toolchain and target libraries. Use a Linux filesystem for 32-bit tools.

```sh
export LWIP_ROOT="$PWD/r11/lwip"
sh r11/build-qnx.sh
python3 public-review/build-space.py
sha256sum build/r11/mmi-carplay-live review-space
```

Expected receiver SHA-256
`5d2aebb44d07995ac5be6c36feae87c9e94282a3c5cf4c98f637d4730858f40d`.
The receiver is built from 98 translation units. The pinned lwIP source is
included. The receiver build does not rebuild third-party binaries, menu
resources or the historical helper programs. The public-review directory
includes the executed installer, its template and a host simulation harness.
Use the shipped payload checksums for this release only. For another build,
regenerate the receiver checksums, installer table and archive hashes.
Historical r11/card files target clean1. Do not run them for a PR1 installation.

Project sources are under GPL-3.0-only. See LICENSE and docs/licenses.md.
The SD package contains third-party notices. The platform random service,
licensed runtime and vehicle-specific UI components are supplied as separate
binary dependencies. The complete QNX SDK and vehicle firmware are excluded.
No owner identity or pairing material is included.
