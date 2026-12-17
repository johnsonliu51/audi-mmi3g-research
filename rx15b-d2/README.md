# RX15b-d2 developer review

December 17, 2026 · HN+_CN_AU3G_K0742 · QNX 6.3.2 · SH7785 little-endian

**RX13 and RX14 received H.264 video configuration from an iPhone. We have yet to confirm a live phone picture on the factory display.** RX15a is the last confirmed installation. RX15b-d2 passed offline tests and SD readback. Vehicle testing is pending.

[Download the source ZIP](R11-pair-rx15b-d2-source.zip) · [SHA-256](SHA256SUMS) · [Space checks](delta/space.c) · [Updater](delta/ready/R11.sh) · [Earlier builds](../archive/README.md)

This source snapshot is for developers. The incremental installer requires a verified RX15a installation and matching rollback files. **Do not copy this ZIP to a vehicle SD card.** It excludes target binaries, the SDK, firmware, a diagnostic bootstrap, credentials, pairing records and raw vehicle logs. Public Review 1 remains the historical RX1 package.

## Vehicle evidence

| Build | Observation | What remains open |
| --- | --- | --- |
| RX2–RX6 | Six runs completed Lockdown pairing and iAP2 accessory authentication. | Reliability on later builds |
| RX10–RX12 | The code selects USB configuration 6, control interface 3 and data interface 4. It handles notifications on `0x87` and projection control messages. | Compatibility with other device layouts |
| RX13 | Pairing passed. The receiver reached `video_session` with `profile=100 level=30` (High Profile 3.0). The earlier decoder path stopped at configuration with exit 52. | Decoding the first phone frame |
| RX14 | The receiver logged `oem_skip=high_config` with one SPS/PPS pair and exited 52 during video setup. | Factory player support for this stream |
| RX15 | Two installation attempts stopped with exit 65. | No confirmed run of this build |
| RX15a | Attempt 39 installed the receiver. Attempt 40 confirmed it. The next phone session reported `pair_check_attempt=1 result=-3` and exited 56 at `phone_pair_check`. | Pairing failed before video setup |
| RX15b-d1 | Attempt 41 exited 72 before copying. Available space was 1,985 KiB against a 2,051 KiB requirement. Cache cleanup removed zero files. | RX15a remained installed |
| RX15b-d2 | All eight SD files matched their expected hashes. The receiver is identical to d1. | Installation receipt and a new phone session |

Read the exit code together with the build and stage. RX5 exited 52 while waiting for network control. RX13 and RX14 reached video configuration before the same exit code.

## Changes and limits

- **Video.** RX15 added libavc software decoding for low-delay High Profile 3.0/3.1 at 720×432, 8-bit 4:2:0. The limits are 128 KiB per access unit and 6 MiB for decoder allocations. Host tests cannot establish the display output or real-time frame rate on the vehicle.
- **Timing.** RX15b adjusts timing on SH4 builds compiled with GCC 3.3.5. Trust settings, protocol behavior and timeout values remain unchanged. A vehicle run must confirm whether exit 56 recurs.
- **Storage.** During staging, d2 reduces the reserve from 1,600 to 1,344 KiB, adds eight allocation units and budgets for the larger of the old and new file sets. At attempt 41's `unit=1`, the threshold is 1,799 KiB, leaving about 186 KiB of headroom. Actual free space may change.
- **Recovery.** The updater replaces two files, reuses seven and cleans up identified staging files on pre-commit failure. After synchronization and verification it checks for 1,600 KiB plus eight allocation units. If it reports `verified_but_free_space_low`, the verified replacement is already active. The installer returns 72 without starting another copy.
- **Installer tests.** All 57 simulations passed, including installation and rollback at 1,985 KiB, a one-byte shortfall, loss of space before commit, interrupted updates and file conflicts. These simulations rely on local historical fixtures excluded from the ZIP.

## Reproduce the offline checks

On Linux use Python 3.10+, GCC, pthreads, AddressSanitizer and FFmpeg with libx264. Start in the directory containing the ZIP and checksum file.

```sh
sha256sum -c SHA256SUMS
unzip R11-pair-rx15b-d2-source.zip
cd R11-pair-rx15b
sha256sum -c SHA256SUMS
python3 r11/check.py
(cd offline && sh validate.sh)
gcc -Wall -Werror -DSPACE_TEST delta/space.c -o check-space
./check-space
```

The offline run passed eight Baseline/High combinations, a 120-frame stream-switch test, a 300-frame sequence and negative cases. The two-picture synthetic test reported a peak of 6,074,442 bytes for decoder allocations. This excludes the rest of the receiver and operating system.

The ZIP root retains the RX15b receiver name. Use `delta/` for d2. The embedded `r11/card/` scripts are historical. The four files in [delta/](delta/) mirror the ZIP. See the ZIP's README for SH4 build settings and `r11/port/libavc/PROVENANCE.md` for decoder changes. Project code uses GPL-3.0-only. The archive includes third-party notices, including libavc's Apache-2.0 license and NOTICE.

## Next vehicle check

1. Confirm `release=pair-rx15b-d2`, `r11_delta=verified` and `result=receiver_updated exit=0`. SD readback alone cannot confirm installation.
2. Record the new session's build, `pair_check_attempt`, stage and exit code. If exit 56 recurs, investigate pairing first.
3. If the receiver reaches video setup, record `video_backend`, `decoder_first_picture`, `decoder_frames` and what appeared on the display separately. Exclude synthetic self-test frames from live results.
4. Share only the build, stage, counters, error codes and visual observations. Keep logs, device identifiers, pairing records and credentials private.
