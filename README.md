# Native wired CarPlay research for Audi MMI 3G Plus

## Latest vehicle progress: RX6 / network control (December 14, 2026)

**Lockdown pairing and iAP2 MFi accessory authentication succeeded on the test vehicle starting with RX2.** All six distinct RX2–RX6 sessions reached peer authentication and identification acceptance. RX5 reached a listening TCP endpoint with IPv6 connectivity, but no phone TCP connection; RX6 regressed on the alternate NCM interface. Next priority: [CarPlay network control session](docs/control-session.md). See [RX1–RX6 field results](docs/field-results.md#rx1rx6-vehicle-progress-december-14-2026).

**最新实车版本 RX6；RX5 是目前推进最远的网络基准。Lockdown 配对和 iAP2 MFi 认证已通过实车测试，下一阶段是建立 CarPlay 网络控制连接。公开源码与下载包仍为 RX1，尚未同步 RX2–RX6 源码和二进制，不代表最新实车版本。**

## [Public Review 1 · 下载与测试说明](public-review/README.md)

**[Application ZIP](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1.zip)** · [Matching source](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1-source.zip) · [Checksums](public-review/SHA256SUMS) · [Report a result](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=public-review.md)

首装应用无需旧版接收器。仅适用于已有授权执行入口和兼容 USB 配置的 K0742 开发环境。未改装原厂车机无法仅靠插卡启动。此 RX1 下载包的实车配对未成功；后续 RX2–RX6 已成功配对。实时画面及音频仍待验证。

PR1 installs the application on an authorized K0742 development setup without a previous R7d or clean1 install. Stock SD auto-start and a verified live CarPlay session remain open. Read the [test guide](public-review/README.md#english) before using the package.

The project targets the original MMI 3G Plus, using its AMI USB port and factory display, without an external CarPlay box. The only vehicle target tested so far is **HN+_CN_AU3G_K0742 / QNX 6.3.2 / SH7785 little-endian**.

## End-user goal

Download one verified SD-card package, extract it to an empty compatible SD card, copy the user's own authorized certificate and matching private key into the local `mfi/` folder, insert it into a supported MMI while parked, and follow the on-screen installation instructions. After installation, the CarPlay entry should appear in the factory MEDIA menu and start wired CarPlay. No user-side compiler, terminal, diagnostic bootstrap preparation should be required. Credential files are supplied by the owner; the installer handles local import automatically.

**This is the intended workflow, not an available feature. Do not insert a GitHub source ZIP or the current updater into a stock vehicle as an installer.**

[Installation status and release requirements](docs/install.md) · [Current SD updater scripts](r11/card/) · [MFi credential folder](r11/card/mfi/) · [R11 source and build](r11/README.md)

## Milestone completed: MFi identity import (vehicle-tested)

The SD-card MFi credential-import interface has been implemented and successfully tested on the physical K0742 MMI. The December 13 installer recorded `mfi_import=success` and exit 0; a subsequent receiver run recorded `identity_source=provisioned` and `r11_local_identity=opened`. The local import and subsequent receiver loading are completed milestones, not pending feature development. The published consolidated importer still needs a regression run against the vehicle; a cold-power-cycle persistence test was not recorded.

**Next development priority: network control session.** RX2–RX6 succeeded in Lockdown and iAP2 authentication. RX5 has a listener and IPv6 but no inbound phone TCP connection. RX6 regressed at neighbor discovery.

## Progress through December 14, 2026

| Area | Status |
| --- | --- |
| Existing project installation | R11 clean1 receiver and menu icon update reported on K0742 |
| MFi credential import and local loading | **Completed / vehicle-tested** on K0742 (local import and subsequent receiver open succeeded) |
| Peer MFi / iAP2 authentication | Vehicle-tested success starting RX2 (AA05 + 1D02) |
| USB and IPv6 | USBMUX connection and IPv6 neighbor discovery observed |
| Lockdown pairing | Vehicle-tested success in six RX2–RX6 runs |
| Network control session | **Next research priority** — RX5 no inbound SYN/accepted socket, exit 52 |
| Other blocker | USB configuration zero caused a separate run to stop |
| Display/audio | Local video observed in earlier tests; live iPhone picture and audible phone audio not verified |
| Public source/package | pair-rx1 cross-compiled and reproduced; RX1 vehicle pairing failed. RX2–RX6 source/package not yet published |
| Fresh SD installation | PR1 application installer passed 20 simulated scenarios. No stock bootstrap or vehicle validation |

The repository exposes one current receiver tree, [r11/](r11/). Earlier portable implementations and their build entry points remain available in Git history, not as competing install options. Shared NCM/audio test fixtures remain in [tests/](tests/).

For development, clone with submodules and run `python3 r11/check.py --cc gcc`. See [field evidence](docs/field-results.md), [factory controls](docs/controls.md), [build instructions](docs/build.md) and [licenses](docs/licenses.md).

PR1 includes the target runtime and menu assets listed in its [distribution notice](public-review/NOTICE.txt). Firmware, the diagnostic bootstrap, QNX SDK, owner credentials, phone pairing records and raw vehicle logs are excluded.
