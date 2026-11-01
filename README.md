# Audi MMI 3G research

Native CarPlay receiver research, QNX/SH runtime experiments, and historical
MMI emulator work. The active vehicle target is **HN+_CN_AU3G_K0742 / QNX 6.3.2 /
SH7785 little-endian**.

**No real iPhone CarPlay session has been demonstrated on the MMI.** This
repository is research source and documentation, not an installable CarPlay
product, a firmware update, or evidence of universal iPhone/iOS compatibility.

## Latest results — 2026-11-01

| Area | Verified result | Limit |
| --- | --- | --- |
| Native display | Visible RGB patterns and local H.264 motion video; normal return to the original interface | Local samples, not phone video; failure-path restoration remains incomplete |
| Decode/display pipeline | 800×480 H.264 sample to 320×192 displayed output, about 11.6 fps in one short run | Not full-screen, sustained performance, or CarPlay compatibility |
| Native crypto | QNX random service enabled P-256 and synthetic TLS 1.2 tests without a PC-provided seed; owned service cleanup passed | No production entropy assessment and no phone authentication on the MMI |
| iPhone USB | Three settled reads confirmed configuration 2 and original phone-specific audio/media owners | No safe release/rebuild backend or verified NCM link |
| Session integration | Desktop Pair-Verify, encrypted RTSP, TCP video, AEAD and H.264 integration tests passed | Synthetic wired peer/identity, not a real-phone session |
| IPv6 | Eight host Ethernet-frame scenarios passed; SH executable built | Original/private MMI stacks reject IPv6 sockets; corrected SH replay still untested |

An independent Windows-to-iPhone authentication experiment previously received
positive iAP2 results. That evidence is separate from MMI execution and from a
complete CarPlay session. Accessory identities are not distributed.

## Source and documentation

- [Current source snapshot and portable checks](carplay/current/README.md)
- [Detailed verification status](carplay/docs/STATUS-20261101.md)
- [Remaining work](carplay/docs/ROADMAP-20261101.md)
- [Source provenance and licenses](carplay/current/THIRD_PARTY_NOTICES.md)
- [Earlier emulator work](docs/simulator-status.md)
- [Earlier reproduction notes](docs/reproduction.md)

The long-term goal is an iPhone connected through AMI, native CarPlay display,
MEDIA-key switching back to the original system, and original behavior when no
phone is present. Automatic switching, Bluetooth handoff, native audio/knob
integration and SD-free startup networking are not implemented and verified.

## Publication scope

This update publishes English documentation and reviewed research source.
Original firmware, extracted proprietary components, QNX SDK/tools, raw vehicle
logs, memory dumps, account credentials, device identifiers, private keys and
pairing records are excluded. No vehicle flashing or automatic deployment is
performed by publishing this repository. Third-party source retains its license.

Older documents remain historical records. Use the dated current status above
when older notes disagree. Experimental code and successful builds must never
be reported as real-phone CarPlay success.
