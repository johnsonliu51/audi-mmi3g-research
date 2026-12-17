# Native wired CarPlay research for Audi MMI 3G Plus

## RX15b-d2 developer review · 2026-12-17

**RX13 reached H.264 High Profile video configuration. Live display remains unconfirmed.** RX15a is the last verified installation. RX15b includes a timing correction and d2 revises installer space checks. Neither change has been confirmed on the vehicle.

[Developer review and test results](rx15b-d2/README.md) · [RX15b-d2 source ZIP](rx15b-d2/R11-pair-rx15b-d2-source.zip) · [SHA-256](rx15b-d2/SHA256SUMS)

## Start here

- **Owners** — No first-install package is available for stock units. Keep the source ZIP off the vehicle SD card. [Installation requirements](docs/install.md)
- **Developers** — [Build history, offline checks and next vehicle test](rx15b-d2/README.md) · [Field results](docs/field-results.md)
- **Earlier versions** — [Archive index](archive/README.md). Public Review 1 covers RX1.

The project targets the original MMI 3G Plus, using its AMI USB port and factory display, without an external CarPlay box. The only vehicle target tested so far is **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

## End-user goal

Download one verified SD-card package, extract it to an empty compatible SD card, copy the user's own authorized certificate and matching private key into the local `mfi/` folder, insert it into a supported MMI while parked, and follow the on-screen installation instructions. After installation, the CarPlay entry should appear in the factory MEDIA menu and start wired CarPlay. No user-side compiler, terminal, diagnostic bootstrap preparation should be required. Credential files are supplied by the owner; the installer handles local import automatically.

**This is the intended workflow, not an available feature. Do not insert a GitHub source ZIP or the current updater into a stock vehicle as an installer.**

[Installation status and release requirements](docs/install.md) · [Historical RX1 updater scripts](r11/card/) · [MFi credential folder](r11/card/mfi/) · [RX1 source and build](r11/README.md)

## Milestone completed: MFi identity import (vehicle-tested)

The SD-card MFi credential-import interface has been implemented and successfully tested on the physical K0742 MMI. The December 13 installer recorded `mfi_import=success` and exit 0; a subsequent receiver run recorded `identity_source=provisioned` and `r11_local_identity=opened`. The local import and subsequent receiver loading are completed milestones, not pending feature development. The published consolidated importer still needs a regression run against the vehicle; a cold-power-cycle persistence test was not recorded.

## Progress through December 17, 2026

| Area | Status |
| --- | --- |
| Existing project installation | R11 clean1 receiver and menu icon update reported on K0742 |
| MFi credential import and local loading | **Completed / vehicle-tested** on K0742 (local import and subsequent receiver open succeeded) |
| Peer MFi / iAP2 authentication | Vehicle-tested success starting RX2 (AA05 + 1D02) |
| USB and IPv6 | USBMUX connection and IPv6 neighbor discovery observed |
| Lockdown pairing | Vehicle-tested success in six RX2–RX6 runs |
| Network and video | RX13 and RX14 reached video configuration, then exited 52 in `video_session` |
| Latest vehicle run | RX15a exited 56 at `phone_pair_check` |
| Installation | RX15b-d1 stopped before copying. The d2 installer passed 57 simulated cases. Vehicle confirmation pending |
| Display/audio | Synthetic High Profile decoding passed offline. Live phone picture and audible phone audio remain unverified |
| Fresh SD installation | No validated stock installer. PR1 remains a historical RX1 development package |

Use the [RX15b-d2 source snapshot and test guide](rx15b-d2/README.md) for current development. The top-level [r11/](r11/) and [tests/](tests/) retain the earlier baseline for reproducibility. See [factory controls](docs/controls.md), [earlier build instructions](docs/build.md) and [licenses](docs/licenses.md).

PR1 includes the target runtime and menu assets listed in its [distribution notice](public-review/NOTICE.txt). Firmware, the diagnostic bootstrap, QNX SDK, owner credentials, phone pairing records and raw vehicle logs are excluded.
