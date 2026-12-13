# Native wired CarPlay research for Audi MMI 3G Plus

**Current development source: R11 pairing reliability candidate. No end-user installation release is available yet.**

The project targets the original MMI 3G Plus, using its AMI USB port and factory display, without an external CarPlay box. The only vehicle target tested so far is **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

## End-user goal

Download one verified SD-card package, extract it to an empty compatible SD card, copy the user's own authorized certificate and matching private key into the local `mfi/` folder, insert it into a supported MMI while parked, and follow the on-screen installation instructions. After installation, the CarPlay entry should appear in the factory MEDIA menu and start wired CarPlay. No user-side compiler, terminal, diagnostic bootstrap preparation should be required. Credential files are supplied by the owner; the installer handles local import automatically.

**This is the intended workflow, not an available feature. Do not insert a GitHub source ZIP or the current updater into a stock vehicle as an installer.**

[Installation status and release requirements](docs/install.md) · [Current SD updater scripts](r11/card/) · [MFi credential folder](r11/card/mfi/) · [R11 source and build](r11/README.md)

## Latest verified progress (December 13, 2026)

| Area | Status |
| --- | --- |
| Existing project installation | R11 clean1 receiver and menu icon update reported on K0742 |
| Accessory identity | Local import reported success; peer authorization not verified |
| USB and IPv6 | USBMUX connection and IPv6 neighbor discovery observed |
| Phone pairing | Phone public key matched; user reported accepting the trust dialog; pairing response failed |
| Other blocker | USB configuration zero caused a separate run to stop |
| Display/audio | Local video observed in earlier tests; live iPhone picture and audible phone audio not verified |
| Candidate fixes | Source updated; not cross-compiled or tested on hardware |
| Fresh SD installation | Not implemented or tested on an unmodified MMI |

The repository exposes one current receiver tree, [r11/](r11/). Earlier portable implementations and their build entry points remain available in Git history, not as competing install options. Shared NCM/audio test fixtures remain in [tests/](tests/).

For development, clone with submodules and run `python3 r11/check.py --cc gcc`. See [field evidence](docs/field-results.md), [factory controls](docs/controls.md), [build instructions](docs/build.md) and [licenses](docs/licenses.md).

This repository does not distribute firmware, QNX SDK, proprietary runtime binaries, private accessory keys, phone pairing records, or raw vehicle logs.
