# Audi MMI 3G Native CarPlay Research

Research into a native wired CarPlay receiver for Audi MMI 3G Plus. The active
vehicle target is **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

**A real iPhone CarPlay session has not yet been demonstrated on this MMI.**
This repository contains research source, offline tests and evidence summaries.
It is not an installable receiver, firmware image or compatibility claim for
all iPhones and iOS versions.

## Latest results — 2026-11-20

| Area | Result | Current limit |
| --- | --- | --- |
| Local MMI display | RGB patterns and motion video from a local H.264 test played with normal color and returned to the stock UI | Local test media, not iPhone video |
| MMI video decode | Short software decode samples reported about 44.6 fps at 640×360 and 31.0 fps at 800×480 | Short samples only. Sustained CarPlay display rate is unverified |
| iPhone USB | On one MMI capture, the phone advertised six configurations after a mode transition, up from four. Configuration 5 contains two CDC-NCM functions | No successful bidirectional phone IPv6 session or CarPlay authentication |
| Direct receiver r4 | QNX SH build and offline replay passed. The candidate was staged to SD for a real phone picture trial | That real phone trial has not yet been verified |
| HMI interaction policy | 71 scripted state and key-routing checks passed. The isolated policy compiled for QNX SH | No original MMI key or menu adapter, and no tested iPhone App launch command |
| Desktop authentication | iOS 17.7 accepted a separate desktop MFi/iAP2 identification experiment | The MMI has not accepted a real iPhone authentication |
| Cross-platform instrument display | The MHI2 AltScreen project demonstrated live CarPlay maps on a MU1440 Virtual Cockpit through stream 111 and MOST150 | Its MHI2 hardware path has not been verified on K0742 |

See the [current status](carplay/docs/STATUS-20261119.md), [vehicle test roadmap](carplay/docs/ROADMAP-20261119.md), [menu and control specification](carplay/docs/MENU-NAV-TEL-CLUSTER-20261119.md), [MHI2 AltScreen portability review](carplay/docs/MHI2-ALTSCREEN-PORTABILITY-20261120.md), and [source-only publication note](carplay/docs/PUBLICATION-20261119.md).

## Requested user experience

- Connecting an iPhone through AMI should start CarPlay automatically once the wired session and first frame are ready.
- Every physical MEDIA press should open the original media-source menu. The existing AMI source is to be labelled CarPlay. Selecting it returns to the active iPhone session.
- While a usable CarPlay session exists, NAV should open Apple Maps and TEL should open CarPlay Phone. Otherwise, those keys retain their original MMI behavior.
- Instrument guidance should first match fields the vehicle already shows for factory navigation, such as the next-turn arrow, distance and road name. Full map display is a separate hardware and data-path question.

The policy model documents those key-routing rules, but the original MMI menu,
physical-key and instrument adapters are not implemented. Older dated documents
may describe an earlier MEDIA toggle proposal.

## Source and publication scope

- [CarPlay source snapshot and build notes](carplay/current/README.md)
- [Detailed verification status](carplay/docs/STATUS-20261119.md)
- [Remaining work](carplay/docs/ROADMAP-20261119.md)
- [Source provenance and licenses](carplay/current/THIRD_PARTY_NOTICES.md)
- [Earlier emulator work](docs/simulator-status.md)
- [Earlier reproduction notes](docs/reproduction.md)

This is a source-only research project. Original firmware, extracted
proprietary components, QNX SDK/tool archives, raw vehicle logs, credentials,
device identifiers, pairing records and private keys are not published.
Experimental source or a successful local test must not be described as a
real-phone CarPlay session.
