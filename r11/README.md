# R11 pair-rx1 for Audi MMI 3G Plus

This directory contains the complete R11 receiver source for HN+_CN_AU3G_K0742 on QNX 6.3.2, little-endian SH7785. It also contains the application updater scripts and the source for three supporting utilities.

**Verification on December 13, 2026.** The original clean1 receiver matched the 514,102-byte receiver on the prepared diagnostic card byte for byte before the pairing changes. The [field results](../docs/field-results.md) now include installation and two R11 clean1 phone sessions. The MFi credential-import interface and subsequent local identity loading passed a vehicle test. Later RX2–RX6 vehicle logs confirm Lockdown pairing and iAP2 peer authentication. Live CarPlay remains unverified. The consolidated importer requires separate vehicle regression testing.

## Historical RX1 pairing candidate (public source, not latest vehicle build)

Local MFi import is a completed feature milestone on the test vehicle, with successful installer and receiver-open logs. The historical RX1 protocol blocker was the Lockdown pairing response at `phone_pair_check` (56). RX2 resolved it in vehicle tests. See the [field evidence](../docs/field-results.md). The separate USB configuration-zero issue also requires validation.

Once the entire Pair request is on the wire, its final USBMUX segment can
receive its cumulative ACK within the remaining Pair budget. The first attempt
has 45 seconds total. The receiver requires both the ACK and a matching,
successful Lockdown reply. The usual five-second ACK limit still applies to
earlier segments and other requests. USB read timers are unchanged. Only
explicit pending responses permit a retry.

After a mode change or configuration selection, the receiver can observe a
zero configuration for up to ten polls, with a five-second scheduling budget.
It checks the bus, phone identity and network layout before accepting a new
snapshot. The observation code never writes a configuration. See the
[host comparison and diagnostic markers](../docs/field-results.md#pair-rx1-host-comparison).

The original binary digest and card checksums below describe clean1 only.
Build and test the modified receiver before use. The existing installer scripts
intentionally remain unchanged and will reject a changed binary until a new
verified application package is prepared. The [PR1 receiver](../public-review/README.md) was cross-compiled for SH4 and reproduced from the source archive. RX1 vehicle pairing still failed; subsequent RX2–RX6 tests succeeded. This checkout is RX1, not the matching RX6 source. See [network control investigation](../docs/control-session.md).

## Check out the source

Use Git with submodules. GitHub's source ZIP omits the contents of the pinned lwIP submodule.

```sh
git clone --recurse-submodules https://github.com/johnsonliu51/audi-mmi3g-research.git
cd audi-mmi3g-research
```

For an existing checkout, run `git submodule update --init -- r11/lwip`. The pinned lwIP 2.1.3 commit is `6ca936f6b588cee702c638eee75c2436e6cf75de`.

## Check the source and run host tests

From the repository root, use Python 3.10+ and GCC.

```sh
python r11/check.py --cc gcc
```

The check compares the ordered list of 98 translation units with [build-inputs.json](build-inputs.json), checks 470 file digests after normalizing line endings, and runs synthetic pairing, USB configuration, NCM stream and PCM ring tests. The pairing fixture uses POSIX clocks and semaphores. Linux or Ubuntu under WSL is recommended. The tests use the R11 implementation and the shared fixtures in [tests](../tests/). These checks need no phone, credentials or QNX SDK.

## Cross-compile the receiver

Use a Linux host capable of running the 32-bit QNX 6.3.2 SDK tools. Set `QNX_HOST` and `QNX_TARGET` to your licensed SDK's host and target directories. The build uses the SH little-endian target and GCC 3.3.5 components.

```sh
export LWIP_ROOT="$(pwd)/r11/lwip"
sh r11/build-qnx.sh
sha256sum build/r11/mmi-carplay-live
```

The December 13 verification build produced the following SHA-256 digest.

```text
a41bfeafa604b39299b64095ab351d28ce3a1885a6ad8e9411a96cb5d0204d10
```

The build script compiles the receiver only. It uses [qnx-sources.txt](qnx-sources.txt) for link order. The earlier root-level portable receiver and build are preserved in Git history, not in the current checkout.

## Build environment checkpoint (December 13, 2026)

The developer prepared a Windows WSL2 Ubuntu environment, obtained the QNX Momentics 6.3.2 Linux installation image (`6.3.2-linux-200709062316.iso`), mounted it read-only and successfully started its InstallShield console installer. Installation stopped at the license-key prompt. The installed SDK, SH compiler, target libraries and cross-build have not yet been verified. SDK installation and cross-compilation are deferred pending a valid license and further testing.

On December 14 the developer used a separate available offline SDK to reproduce clean1 and build PR1. Both the PR1 receiver and its volume check matched the independent rebuild from the published source archive. Do not substitute the candidate binary into the original clean1 card package without updating and verifying the package. The SDK installer, license keys, credentials and private diagnostic data are not part of the repository.

## Source map

| Directory | Contents |
| --- | --- |
| [port/stack_test.c](port/stack_test.c) | R11 entry point, USB lifecycle, network stack and session reporting |
| [port/native](port/native/) | USB, pairing and authentication interfaces, control, display and H.264 |
| [port/protocol](port/protocol/) | iAP2, USBMUX, Lockdown framing and AVC conversion |
| [port](port/) | NCM framing, lwIP integration, media player, video routing and audio buffering |
| [card](card/) | Application updater, receiver launcher, and optional local identity-import script |
| [helpers](helpers/) | Source for the storage check, file synchronization and crypto self-test utilities |

## Scope and dependencies

The card scripts include the observed clean1 application/menu updater and optional local authorized identity importer. They check the original payload checksums and expect an existing project diagnostic environment and matching resident R7d menu. Copying this source tree to a blank SD card will not install the receiver. The importer contains no credentials and does not provide accessory authorization. Place the owner's authorized matching `identity.pk8` and `certificate.p7b` in the local SD card's root-level [mfi/](card/mfi/) folder before running the supported updater; the updater invokes the importer automatically. See [installation status and release requirements](../docs/install.md).

The source tree excludes firmware, the diagnostic bootstrap, the QNX SDK, owner credentials, phone records and vehicle logs. The PR1 application download additionally provides the compiled helpers, target runtime and menu assets. The development runtime used OpenSSL 1.1.1w with a separate SH build of its SHA-512 implementation. An authorized accessory identity and phone acceptance remain separate requirements for a live session.

See the [project license](../LICENSE), [third-party notices](../docs/licenses.md), [source references](port/PROVENANCE.md), [lwIP license](../licenses/lwIP-COPYING), [H264BSD license](port/native/vendor/h264bsd/LICENSE) and [Monocypher license](port/native/vendor/monocypher/LICENCE.md).
