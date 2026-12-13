# Native wired CarPlay research for Audi MMI 3G Plus

**Current development source: R11 pairing reliability candidate. No end-user installation release is available yet.**

The project targets the original MMI 3G Plus, using its AMI USB port and factory display, without an external CarPlay box. The only vehicle target tested so far is **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

## End-user goal

Download one verified SD-card package, extract it to an empty compatible SD card, copy the user's own authorized certificate and matching private key into the local `mfi/` folder, insert it into a supported MMI while parked, and follow the on-screen installation instructions. After installation, the CarPlay entry should appear in the factory MEDIA menu and start wired CarPlay. No user-side compiler, terminal, diagnostic bootstrap preparation should be required. Credential files are supplied by the owner; the installer handles local import automatically.

**This is the intended workflow, not an available feature. Do not insert a GitHub source ZIP or the current updater into a stock vehicle as an installer.**

[Installation status and release requirements](docs/install.md) · [Current SD updater scripts](r11/card/) · [MFi credential folder](r11/card/mfi/) · [R11 source and build](r11/README.md)

## Milestone completed: MFi identity import (vehicle-tested)

The SD-card MFi credential-import interface has been implemented and successfully tested on the physical K0742 MMI. The December 13 installer recorded `mfi_import=success` and exit 0; a subsequent receiver run recorded `identity_source=provisioned` and `r11_local_identity=opened`. The local import and subsequent receiver loading are completed milestones, not pending feature development. The published consolidated importer still needs a regression run against the vehicle; a cold-power-cycle persistence test was not recorded.

**Next development priority: Lockdown pairing.** USBMUX and Lockdown connections were established, the iPhone public key matched, and the driver accepted the trust prompt. The pairing response then failed at `phone_pair_check` (exit 56). Diagnose the response/transport failure and verify successful user-approved pairing before proceeding to peer MFi authentication and live CarPlay. The independent USB configuration-zero blocker (45) also needs regression testing.

## Latest verified progress (December 13, 2026)

| Area | Status |
| --- | --- |
| Existing project installation | R11 clean1 receiver and menu icon update reported on K0742 |
| MFi credential import and local loading | **Completed / vehicle-tested** on K0742 (local import and subsequent receiver open succeeded) |
| Peer MFi authentication | Not yet verified; pairing must first succeed in the current receiver path |
| USB and IPv6 | USBMUX connection and IPv6 neighbor discovery observed |
| Lockdown pairing | **Next research priority** — phone key matched and trust prompt accepted; pairing response failed (56) |
| Other blocker | USB configuration zero caused a separate run to stop |
| Display/audio | Local video observed in earlier tests; live iPhone picture and audible phone audio not verified |
| Candidate fixes | Source updated; not cross-compiled or tested on hardware |
| Fresh SD installation | Not implemented or tested on an unmodified MMI |

The repository exposes one current receiver tree, [r11/](r11/). Earlier portable implementations and their build entry points remain available in Git history, not as competing install options. Shared NCM/audio test fixtures remain in [tests/](tests/).

For development, clone with submodules and run `python3 r11/check.py --cc gcc`. See [field evidence](docs/field-results.md), [factory controls](docs/controls.md), [build instructions](docs/build.md) and [licenses](docs/licenses.md).

This repository does not distribute firmware, QNX SDK, proprietary runtime binaries, private accessory keys, phone pairing records, or raw vehicle logs.
