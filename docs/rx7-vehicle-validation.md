# RX7 vehicle validation and SD release checklist

> **December 17, 2026** · [RX15b-d2 source and test results](../rx15b-d2/README.md). This page covers earlier builds. No first-install package is available for stock units.

The only tested target is `HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian`. Other regions, firmware and hardware remain unverified.

## Authorized development setup

1. Park with stable power. Keep the working card and a verified RX5 rollback build. RX5 reached IPv6 neighbor discovery and opened a listener. RX6 received no frames after switching interfaces.
2. RX7 targets the matching RX6 source. Use an authorized toolchain and verify the platform, baseline, hashes and recovery plan. Keep the established pairing and authentication settings. Neither RX1 nor clean1 supplies RX7.
3. Compare baseline and candidate on the same authorized phone, cable and head unit. Record interface selection, IPv6 neighbors, listener readiness, inbound SYNs and accepted connections separately. Report counters and exit codes only. Keep payloads, addresses, identifiers, pairing records and credentials private.
4. If no neighbor appears, investigate the interface change. If a neighbor appears without a phone SYN, check addressing, endpoint readiness and phone initiation. If a SYN arrives without an accepted connection, check the local listener and stack. Verify control messages and live media only after the phone connects. Host loopback alone cannot confirm vehicle behavior.

| Check | Required evidence |
| --- | --- |
| Network | Phone IPv6 neighbor and listener matching the advertised endpoint |
| Connection | Accepted phone-initiated TCP connection |
| Control | Actual phone requests, responses and session establishment |
| Live operation | Phone picture on the factory screen, audible audio and working controls |
| Recovery | Factory UI and audio return after disconnection without a forced restart. Reconnection succeeds. |

## Requirements for a stock SD release

- An authorized entry point for the firmware must work without a development menu. Never use the firmware update screen.
- Default to inspection only. Refuse writes on platform, storage or integrity mismatch. Separate installation, verification, activation and rollback. Preserve existing builds and identities and provide a receipt free of personal data.
- Test first installation, repeat installation, power-loss recovery, removal and all live functions on a clean target. Confirm safe refusal on unsupported hardware.
- Match distributable binaries with source, third-party notices and SHA-256 checksums. Exclude firmware, personal data and raw logs.

Use the [RX1 guide](../public-review/README.md) only for that historical package. Do not use it to upgrade later builds. See the [RX7 investigation](control-session.md).
