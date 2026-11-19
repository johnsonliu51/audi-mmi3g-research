# Native CarPlay research snapshot

Target: Audi MMI 3G Plus, HN+_CN_AU3G_K0742, QNX 6.3.2, SH7785 little-endian.

**A real iPhone CarPlay session has not been demonstrated on this MMI.** This
source-only research snapshot is not firmware or an installable product.

## Contents

- native-carplay/: receiver modules, session state, interaction policy and synthetic-peer tests.
- protocol/: iAP2, USBMUX, Lockdown framing, NTB16 and AVC helpers.
- experiments/media-bridge/: isolated session, TCP, video and display research.
- experiments/diagnostics/: USB mode observations and socket capability inventory.
- experiments/ipv6/: NO_SYS lwIP port and offline Ethernet test adapter.
- tests/run_portable.py: compiler-based synthetic tests, including entry-policy checks.

## Recent interaction policy

The current key-routing target is documented in
[MENU-NAV-TEL-CLUSTER-20261119.md](../docs/MENU-NAV-TEL-CLUSTER-20261119.md).
Its portable state model specifies that MEDIA always opens the original media
source menu, selection of the AMI item labelled CarPlay returns to the session,
and NAV/TEL request Apple Maps or Phone only when the active session supports
the action. These rules have not been connected to the vehicle's physical-key,
source-menu or iPhone app-control interfaces.

Run the portable checks with Python 3.10+ and a C99 compiler. From this
directory, run: python tests/run_portable.py --cc cc

On Windows, supply a locally installed TinyCC with --cc PATH/TO/tcc.exe.
No vehicle, phone, QNX SDK or accessory identity is needed for these synthetic
unit tests. Passing them does not verify a live phone session.
