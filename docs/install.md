# SD installation status

> **December 17, 2026** · [RX15b-d2 source and test results](../rx15b-d2/README.md). This page covers earlier builds. No first-install package is available for stock units.

## [Public Review 1](../public-review/README.md)

PR1 is an application-level first install for an authorized development environment. It requires a compatible USB policy and a local operator entry. Use its own ACTION.txt workflow. The historical updater instructions below do not apply to PR1. No factory SD bootstrap is provided.

## For vehicle owners

**There is no supported end-user installer yet.** The goal is one SD-card archive requiring no user-side development tools. The files currently in [r11/card](../r11/card/) are research updater sources for a head unit that already has the project's diagnostic entry and resident menu. They are not a fresh installation package.

The current target is HN+_CN_AU3G_K0742 on QNX 6.3.2 / SH7785. Other firmware trains and hardware are not supported by the present evidence. Do not use the source ZIP on a factory head unit, enter firmware update mode, or attempt installation while driving.

## Supply your MFi identity — implemented and vehicle-tested

The local SD-card import interface passed a real-vehicle test on December 13, 2026. Installation completed with `mfi_import=success` and exit 0, and a later receiver run opened the provisioned identity. This is a completed feature milestone. RX2–RX6 later confirmed Lockdown pairing and iAP2 peer authentication. The next task is the network control session. The public RX1 package and historical clean1 updater do not reproduce RX6. See [field evidence](field-results.md).

Copy your own authorized, matching `identity.pk8` and `certificate.p7b` into the root-level `mfi/` directory on the local SD card, not to GitHub. The directory and filename instructions are included in [r11/card/mfi/README.md](../r11/card/mfi/README.md). When the existing diagnostic entry runs the updater successfully, `joint-diag/run.sh` automatically invokes `provision-mfi.sh` to import both files. An empty folder or missing file stops the credential step. A different existing identity will not be overwritten. On a subsequent connection the receiver uses the imported identity for the accessory authentication exchange; successful import is not proof that the iPhone accepts it or completes CarPlay authentication.

## Existing development card (historical clean1 scripts)

The owner has since successfully applied RX2–RX6 delta updates in the existing installation, as documented in [field results](field-results.md). The matching RX6 application/source archives and stock bootstrap have not been published.

The checked-in updater sources correspond to the clean1 card and its local credential-import revision. They include:

- `R11.sh`: version/architecture checks, existing application and menu checks, verified staging, rollback and menu icon update.
- `joint-diag/run.sh`: existing diagnostic entry job, installation receipt, optional local import after a successful updater result.
- `provision-mfi.sh`: optional owner-supplied authorized identity import; it does not create an identity or authorize CarPlay.
- `joint-diag/carplay-phone-first-20261119/`: receiver helper shell sources.

The observed vehicle lacks the `sync` command in this shell environment; the updater logged warnings. The original scripts are preserved for reproduction, not presented as production-quality installation code. The import receipt and subsequent receiver open establish successful import and later loading; a separate cold-power-cycle durability test and peer acceptance have not been established. The consolidated public importer needs a separate vehicle regression test. Private credentials must not be included in any public package.

The scripts expect the original clean1 binary and exact POSIX checksums, an existing project diagnostic entry, a matching resident R7d menu, the project menu assets and separately supplied runtime files. They deliberately refuse an unexpected application or payload. A plain SD card cannot invoke these scripts on a stock head unit.

For developers with a separately prepared card, `python3 r11/verify-card.py /path/to/card` checks the expected clean1 updater and public/restricted payload file lengths and checksums without executing them or modifying the card. The check is not an authenticity signature, does not validate the bootstrap, and cannot certify a fresh install. The optional `--trial` flag also checks the original diagnostic media sample.

## Release requirements

Before publishing a single downloadable end-user SD archive:

1. Build the current receiver using the licensed SH SDK, run source and host checks, and test the updated pairing and USB recovery paths on the vehicle.
2. Verify a complete real session: authorized accessory authentication, user-approved phone pairing, decoded and visible iPhone video, controls, audio, and return to factory UI.
3. Implement and validate an authorized, firmware-specific installation entry for an unmodified compatible MMI. Do not rely on the earlier project menu already being installed.
4. Include the redistributable compiled receiver, required helpers and runtime, menu assets, validated manifest, automatic compatibility/storage checks, transactional installation, rollback/uninstall, and a usable result receipt. Handle missing sync or power interruption explicitly. Reject unsupported firmware without changing it.
5. Regression-test the already vehicle-validated automatic MFi import interface in the consolidated public installer and eventual fresh-install package, with no shared private keys or manual terminal workflow. Respect runtime and firmware redistribution terms.
6. Test a fresh install on a stock supported unit, repeated installation, unsupported targets, interrupted install, recovery, removal and complete live functionality. Publish the archive and SHA-256 only after passing these checks.

The clean1 binary checksums remain intentionally unchanged. The PR1 development build has been cross-compiled. Its application installer has only been tested in simulation. The end-user release requirements remain open.
