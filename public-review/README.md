# R11 Public Review 1

> **December 17, 2026** · [RX15b-d2 source and test results](../rx15b-d2/README.md). This page covers earlier builds. No first-install package is available for stock units.

This historical download contains RX1. Use it only for the original application test on `HN+_CN_AU3G_K0742` with QNX 6.3.2 and a little-endian SH7785. Keep existing R7d, clean1 and later installations intact.

**Public Review 1 is a first installation of the application for an authorized K0742 development setup.** It needs a local diagnostic execution entry and a compatible USB policy. It does not bootstrap a stock unit, alter firmware or register an OEM menu. Existing non-PR1 installations are refused.

Download the [application ZIP](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1.zip) or [matching source](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1-source.zip). Verify [SHA-256](SHA256SUMS). Follow [START-HERE](START-HERE.txt). With the car parked, run CHECK, INSTALL and VERIFY separately. PROVISION is an optional owner action. RUN starts the receiver without the menu. DISABLE and RESTORE are reversible. REMOVE after DISABLE preserves personal data.

Earlier hardware runs showed local identity loading, USBMUX, IPv6 and local video. Pairing stopped at exit 56 and a separate run stopped at exit 45. The delayed ACK scenario now passes offline. PR1 installation, actual pairing, peer authentication, live video and audio remain unverified on the vehicle. Please report only redacted results via the [issue form](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=public-review.md).

## Offline results

In the [delayed acknowledgement comparison](../docs/field-results.md#pair-rx1-host-comparison), clean1 returned −2 at five seconds and the previous candidate returned −3 at five seconds. PR1 returned 0 at twelve seconds. The final Pair acknowledgement can use the remainder of the initial 45-second budget. The receiver still requires a complete acknowledgement and valid reply. Ordinary requests and USB driver timing are unchanged.

The 517,306-byte receiver matched the test card. The release passed 15 pairing simulations, USB configuration, network and audio checks and 20 installer scenarios. Simulations use substitutes for hardware and local import. See [build instructions](SOURCE.md) and [distribution notices](NOTICE.txt).

## Confirm the result

Verify the latest `REVIEW-RESULT.txt` entry and corresponding `joint-diag/logs/pr1-N/review.txt`. A missing entry leaves execution unconfirmed. Platform rejection may occur before a receipt. Both INSTALL and VERIFY must report `exit=0`. The application directory is `/mnt/efs-persist/mmi-carplay-lab/menu-r7d`. Menu availability depends on existing registration.

| Result | What to check |
| --- | --- |
| 12 / 45 | CHECK or RUN stage and whether USB configuration recovered from zero |
| 40 / 76 | Local identity availability and import status only |
| 56 / 57 | Stage, trust prompt, elapsed time, `pair_request_result`, `pair_ack_remaining_ms` and `mux_ack_timeout` |
| 67 / 69 / 71 / 72 / 74 | Busy receiver, integrity failure, conflicting installation, storage or write and sync failure, respectively |
| `carkit_tls` or later | Last stage, decoded frames, actual picture and sound, and return to the factory interface |

After interruption run VERIFY first. Retry INSTALL only if the staging files match, activation has not occurred and the lock has been released normally. Never force deletion of locks or directories. Keep personal details, vehicle identifiers, raw logs, screenshots and card contents private.
