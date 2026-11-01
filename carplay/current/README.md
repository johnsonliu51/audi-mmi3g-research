# Native CarPlay research snapshot — 2026-11-01

Target: Audi MMI 3G Plus, HN+_CN_AU3G_K0742, QNX 6.3.2, SH7785 little-endian.

**A real iPhone CarPlay session has not been demonstrated on this MMI.**
This is a source-only research snapshot, not a firmware image or installable product.

## Layout

- `native-carplay/`: bounded C receiver modules, tests, Monocypher and H264BSD.
- `protocol/`: iAP2, USBMUX, Lockdown framing, NTB16 and AVC helpers.
- `experiments/media-bridge/`: isolated 0.6 session/TCP/video/GF adapter sources.
- `experiments/diagnostics/`: shared USB mode reads and socket capability inventory.
- `experiments/ipv6/`: NO_SYS lwIP port and offline Ethernet test adapter.
- `tests/run_portable.py`: standalone compiler-based synthetic unit tests.

## Portable tests

Install Python 3.10+ and a C99 compiler, then run from this directory:

```sh
python tests/run_portable.py --cc cc
```

On Windows, a locally provided TinyCC can be selected with `--cc PATH/TO/tcc.exe`.
No phone, vehicle, QNX SDK or accessory identity is needed for these tests.
They test state machines and parsers with synthetic peers, not phone acceptance.
Keep assertions enabled; the runner does not define NDEBUG.

## Platform build limitations

The private development workspace built the original receiver and experimental
0.6 executable with QNX GCC 3.3.5/SH tools, and checked binary hashes and imports.
The proprietary SDK, system libraries, build VM, binaries and raw evidence are
not redistributed here. The experiment sources preserve development include
layout; they require integration into an appropriately licensed QNX build.
This snapshot does not claim a clean-clone full SH receiver build.

The current IPv4 receiver cannot use a lwIP raw PCB as a libc socket descriptor.
USB/NCM transport and receiver API integration are still missing. The IPv6
test adapter uses deterministic test TCP sequence numbers and must not be
exposed as a production network service.

See [verification status](../docs/STATUS-20261101.md),
[next steps](../docs/ROADMAP-20261101.md), and
[license/provenance](THIRD_PARTY_NOTICES.md).
