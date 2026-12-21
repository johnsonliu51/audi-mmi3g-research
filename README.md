# Native wired CarPlay research for Audi MMI 3G Plus

[Shared research by vehicle and firmware](docs/shared-research.md) · [Submit a test report](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=vehicle-report.md)

## RX22 developer review

**Wired CarPlay has displayed a live iPhone picture on the factory K0742 screen.** The tester could return to the CarPlay Home screen and open Apple Maps. Selecting other apps produced no visible response in the last reported test.

RX22 is ready for a parked vehicle test. It tries the factory media player after the first software-decoded frame and can return to software decoding. Hardware acceleration, improved responsiveness, wired audio and the revised controls still need vehicle confirmation.

[RX22 results and open issues](rx22/README.md) · [Source ZIP](rx22/R11-pair-rx22-source.zip) · [SHA-256](rx22/SHA256SUMS)

## Start here

- **Owners** — No first-install package is available for stock units. Keep the source ZIP off the vehicle SD card. [Installation requirements](docs/install.md)
- **Developers** — [Build history, offline checks and next vehicle test](rx22/README.md) · [Field results](docs/field-results.md)
- **Earlier versions** — [Archive index](archive/README.md). Public Review 1 covers RX1.

The project targets the original MMI 3G Plus, using its AMI USB port and factory display, without an external CarPlay box. The first vehicle tested was a 2014 Audi S5 (B8.5) running **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

## End-user goal

Download one verified SD-card package, extract it to an empty compatible SD card, copy the user's own authorized certificate and matching private key into the local `mfi/` folder, insert it into a supported MMI while parked, and follow the on-screen installation instructions. After installation, the CarPlay entry should appear in the factory MEDIA menu and start wired CarPlay. No user-side compiler, terminal, diagnostic bootstrap preparation should be required. Credential files are supplied by the owner; the installer handles local import automatically.

**This is the intended workflow, not an available feature. Do not insert a GitHub source ZIP or the current updater into a stock vehicle as an installer.**

[Installation status and release requirements](docs/install.md) · [Historical RX1 updater scripts](r11/card/) · [MFi credential folder](r11/card/mfi/) · [RX1 source and build](r11/README.md)

## Milestone completed: MFi identity import (vehicle-tested)

The SD-card MFi credential-import interface has been implemented and successfully tested on the physical K0742 MMI. The December 13 installer recorded `mfi_import=success` and exit 0; a subsequent receiver run recorded `identity_source=provisioned` and `r11_local_identity=opened`. The local import and subsequent receiver loading are completed milestones, not pending feature development. The published consolidated importer still needs a regression run against the vehicle; a cold-power-cycle persistence test was not recorded.

## Progress through RX22

| Area | Status |
| --- | --- |
| Existing project installation | R11 clean1 receiver and menu icon update reported on K0742 |
| MFi credential import and local loading | **Completed / vehicle-tested** on K0742 (local import and subsequent receiver open succeeded) |
| Peer MFi / iAP2 authentication | Vehicle-tested success starting RX2 (AA05 + 1D02) |
| USB and IPv6 | USBMUX connection and IPv6 neighbor discovery observed |
| Lockdown pairing | Vehicle-tested success in six RX2–RX6 runs |
| Live video | RX18b produced a partial picture. RX19 reached full-screen display, with low apparent resolution and lag reported |
| App navigation | Home and Apple Maps were visible. Other app selections remain unresolved |
| Installation | RX19 is the last confirmed vehicle installation. RX22 passed SD card readback. Vehicle installation is pending |
| Video decoding | RX22 adds an experimental OEM player path for eligible High Profile streams and software fallback |
| Controls and audio | RX21a panel handling, MEDIA exit and wired PCM output retained in RX22. Offline checks passed |
| Phone trust | Repeated iPhone trust prompts remain unresolved |
| Fresh SD installation | No validated stock installer. PR1 remains a historical RX1 development package |

Use the [RX22 source snapshot and test guide](rx22/README.md) for current development. The top-level [r11/](r11/) and [tests/](tests/) retain the earlier baseline for reproducibility. See [factory controls](docs/controls.md), [earlier build instructions](docs/build.md) and [licenses](docs/licenses.md).

PR1 includes the target runtime and menu assets listed in its [distribution notice](public-review/NOTICE.txt). Firmware, the diagnostic bootstrap, QNX SDK, owner credentials, phone pairing records and raw vehicle logs are excluded.
