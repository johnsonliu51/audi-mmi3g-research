# Field results

> **December 17, 2026** · [RX15b-d2 source and test results](../rx15b-d2/README.md). This page covers earlier builds. No first-install package is available for stock units.
>
> RX13 and RX14 reached video configuration. RX15a installed but stopped at phone pairing (56). RX15b-d1 stopped before copying (72). RX15b-d2 awaits vehicle testing.

Updated December 14, 2026. These observations apply to one K0742 head unit and a Lightning iPhone. RX2–RX6 confirm Lockdown pairing and iAP2 accessory authentication; network control connection and live phone media remain unverified.

## Vehicle runs

The counts below are Ethernet frames from the MMI's perspective. A dash means the run did not reach that test.

| Revision | Received / sent | IPv6 neighbor | Where the run stopped |
| --- | --- | --- | --- |
| R7d | 1 / 2 | No | A 24-byte USB completion failed NCM parsing. The log did not preserve those bytes. |
| R7e | 3 / 2 | No | A 2,845-byte completion lacked the expected NCM transfer header. The receiver exited with code 32. |
| R8 | 19 / 4 | Yes | USBMUX version negotiation succeeded. A read timed out before the first pairing request. The session reported 44, then the process terminated with a segmentation fault (139). |
| R9 hw1 | - | - | The mode request timed out at USB full speed. A later USBMUX write transferred zero of 20 bytes. The process exited with code 142. |
| R10 av2 | 17 / 4 | Yes | A missing local accessory identity stopped the session with code 40. USBMUX and pairing were never attempted. The launcher completed. |
| R11 clean1, pairing run | 11 / 4 | Yes | Phone key matched; pairing response failed after a zero-byte USB completion (`phone_pair_check`, 56). |
| R11 clean1, configuration run | - | - | A post-mode-change snapshot reported configuration zero (`usb_configuration`, 45). |

R8 and R10 used configuration 6, CDC-NCM control interface 5 and data interface 6. Both restored USB configuration 1. These short runs establish link-local connectivity. Sustained network throughput and the R8 timeout and crash remain open questions.

R9 used a direct AMI-to-Lightning cable. R10 used an AMI-to-USB adapter and a USB-to-Lightning cable, negotiated high speed and completed the mode request on the first try. Both software and cabling changed, so these runs cannot isolate the effect of the cable.

## What the driver could see and hear

- **MEDIA menu.** The R7d installer reported success. Before the R7e SD run, the driver saw the CarPlay item with the card removed. Launching the receiver by selecting that item remains unverified.
- **Display.** The driver saw local RGB patterns and H.264 motion video in normal color, followed by the factory interface. Short software decode samples measured about 44.6 fps at 640x360 and 31.0 fps at 800x480. These measurements exclude live phone transport.
- **Audio and OEM player.** R9 submitted 24,225 PCM frames at 48 kHz. The driver heard no tone. R10 recorded 1.5 seconds of mixer progress with audibility uncertain. Both runs stopped at media-store lookup before the OEM player could start the sample.

## R11 clean1 - offline and SD evidence

The QNX SH candidate passed seven offline checks. The tests included 28 simulated receiver scenarios, 60 playback scenarios, 15 stream-read checks and four audio cases. Replay used simulated endpoints and matched 75 reference frames with FFmpeg. The media-store query fix has only been tested offline.

The application updater passed 23 simulated installation and recovery cases. Readback matched all 14 application files and four existing diagnostic entry files. It requires the existing diagnostic environment and a matching resident R7d menu. Normal menu launches skip the test tone and sample. These offline results predate the vehicle runs below.

## R11 clean1 - vehicle update and phone sessions (December 13, 2026)

The updater initially encountered a shell syntax error. A subsequent attempt reported `receiver_updated` and `icon_updated`, but its local identity import stopped because the project directory was missing. A later installer receipt reported `already_current`, `mfi_import=success`, and exit 0; the receipt also reported that sync was unavailable. This is a successful real-vehicle test of the MFi credential-import interface. Subsequent receiver runs recorded `identity_source=provisioned`, and the pairing run recorded `r11_local_identity=opened identity_is_not_peer_acceptance=1`. Together these establish successful local import and subsequent identity loading. No independent cold-power-cycle persistence test was recorded, and the consolidated public importer has not yet had a separate vehicle regression run. Peer accessory authentication remains unverified. Credentials, pairing records and original vehicle logs are not published.

**Completed milestone: local MFi import and loading.** The next excerpt summarizes non-secret markers from the actual installation, launcher and receiver logs (separate runs):

```text
mfi_persistence=/mnt/efs-persist
mfi_import=success
phase=finished release=r11-clean1 exit=0 result=already_current
identity_source=provisioned
r11_local_identity=opened identity_is_not_peer_acceptance=1
```

**Historical clean1 blocker: Lockdown pairing.** The following phone-session evidence describes the earlier blocker; RX2 subsequently resolved it.

In one phone session, USBMUX opened, the phone public key was retrieved, and a RAM pairing record was generated. The driver reported seeing the iPhone trust dialog and accepting it. The log recorded `pair_device_key_match=1`, a zero-byte USB completion, `pair_check_attempt=1 result=-2`, and `phone_pair_check` exit 56. The subsequent NCM test reported 11 received and 4 transmitted Ethernet frames and successful IPv6 neighbor discovery. The trust dialog and matching public key do not establish completed pairing or accessory authentication.

In another session the mode request completed, but the subsequent snapshot reported USB configuration zero. The receiver stopped at `usb_configuration` with exit 45, before checking local identity. No decoded phone frames were reported. A transient enumeration state is a hypothesis, not an established cause.

## pair-rx1 host comparison

The reported completion `actual=0 status=0x06000000 rc=260 result=1` is an idle timeout in the receiver. The pump continues processing USBMUX deadlines. This line alone cannot establish the cause of exit 56.

A synthetic phone sent the same successful Lockdown response after 12 seconds, with a USB idle timeout every two seconds while waiting. The fixture ran the production RX loop and protocol code. Only the simulated timing of the cumulative ACK varied within each revision. Each case sent one Pair request.

| Source | Immediate ACK, delayed reply | ACK carried by delayed reply |
| --- | --- | --- |
| clean1 `39fd61e` | -3 at 5 s | -2 at 5 s |
| `ab97506` | 0 at 12 s | -3 at 5 s |
| `pair-rx1` | 0 at 12 s | 0 at 12 s |

The combined case reproduces the clean1 result. Actual phone ACK timing remains unknown. The [candidate](../r11/README.md) changes the final Pair segment deadline and gates delivery on a full ACK. It keeps the USB driver timers, device key check, consent requirement and refusal handling. The PR1 receiver has been cross-compiled twice with matching output. The later RX1 vehicle tests still stopped at pairing; see RX1–RX6 evidence below.

On the next authorized test, look for `build=pair-rx1`, `pair_reply_window_ms`, `pair_ack_remaining_ms`, `pair_request_result` and `pair_check_attempt`. The difference between the two window values estimates ACK latency. A `mux_ack_timeout=1` line identifies outstanding bytes at expiry. An ACK followed by -3 points to the response deadline. A negative `mux_rx` result indicates a failed USB completion. Check `usb_configuration_settle` separately. Do not include device identifiers, credentials or message bodies in diagnostic reports.

Use the [PR1 guide](../public-review/README.md) for a new application installation in an authorized test environment. Existing clean1 installations need a separate update. This was the RX1 test objective; RX2–RX6 subsequently confirmed pairing and iAP2 acceptance. The current objective is the network control session. Hardware decoding, software fallback and audible wired phone audio need separate confirmation.

## RX1–RX6 vehicle progress (December 14, 2026)

The owner's exported development-card logs contain 20 update receipts and eight export sets. Deduplicating phone-session files by SHA-256 yields ten distinct runs (two clean1, two RX1, two RX2 and one each RX3–RX6). The latest card is RX6; RX5 reached furthest on the network path. The public source and PR1 archive remain RX1, so the following is field evidence, not a claim that RX6 source or binaries have been published.

| Build | Pairing result | IPv6 neighbor / frames RX:TX | Furthest stage / exit |
| --- | --- | --- | --- |
| pair-rx1 (2 runs) | -3, 5133/5247 ms | Yes | phone_pair_check / 56 |
| pair-rx2 (2 runs) | 0, 123/128 ms | Yes, 9:4 and 10:4 | control_listener / 51 |
| pair-rx3 | 0, 108 ms | Yes, 10:4 | listener opened, CarKit connection / 49 |
| pair-rx4 | 0, 104 ms | Yes, 11:4 | control endpoint queued, video_session / 52 |
| pair-rx5 | 0, 117 ms | Yes, 9:4 | no control connection, video_session / 52 |
| pair-rx6 | 0, 108 ms | No, 0:0 | ipv6_neighbor / 34 |

All six distinct RX2–RX6 runs show successful Pair response, Lockdown session/TLS, CarKit connection, iAP2 certificate and challenge exchange, peer acceptance and identification acceptance (`iap2_verified=AA05+1D02`). This establishes successful user-approved pairing and iAP2 accessory authentication on the test phone; it does not certify a commercial MFi product or prove a live CarPlay session.

RX2 initially failed the storage check (72); the subsequent delta updater succeeded. RX2–RX6 delta installation receipts report two updated files, seven shared files and two backup files. RX5/RX6 backed up the preceding receiver on SD. These are updates to an existing project installation, not stock-unit first installation.

RX5 used configuration 6, NCM control/data interfaces 5/6. The receiver opened port 49153, included the device ID in the control announcement and queued the endpoint. USBMUX reported all outstanding bytes acknowledged. After 30005 ms the receiver reported zero accepted/rejected TCP connections, zero control RX/TX chunks, zero initial setup, zero SYN in/SYN-ACK out, and 17 received / 7 transmitted Ethernet frames during the control path (no TX timeouts). The transport ACK does not prove the phone accepted the endpoint message. No phone frames were decoded.

RX6 instead used control/data interfaces 3/4, with no received or transmitted Ethernet frames and four out-not-ready timeouts during neighbor discovery. CarKit also reported an ACK timeout (exit 49); the primary exit was 34. This is a regression in the observed network path, not a regression in Pair or iAP2 authentication. The single RX6 run cannot establish a unique cause.

**Next research priority: establishing the network control session.** Use RX5 as the best observed baseline; preserve RX6 as a diagnostic experiment. The immediate goal is a real inbound TCP connection on the advertised endpoint, then a valid control exchange and media setup. See [control-session investigation](control-session.md). Neither RTSP setup nor live video/audio is verified. Raw owner logs, identities and device identifiers are not published.

## Reproduce the public tests

Run the [current R11 host suite](build.md) without a vehicle. The public tests use generated data. Earlier portable suites remain available in the historical source snapshot; the full R11 simulations above cover additional vehicle-specific components.

- [NCM tests](../tests/test_ncm.c) split a padded transfer at every byte boundary and generate a synthetic orphan of the size seen in R7e. The receiver discards a completion with a missing header and resumes at the next completion. It allows at most four consecutive discards and 16 total. Directory and consumer errors still stop the stream. R8 did not exercise this recovery path on the vehicle.
- [Audio tests](../tests/test_audio_ring.c) check WAV header reads, producer backpressure, metadata seeks, buffer wraparound and end of stream. The standalone buffer has no speaker output in the public suite.

## What changed between r4 and r6

r4 stopped with a segmentation fault while opening USBMUX. Its fault address mapped to the vehicle USB library's request-release function. The receiver disconnected before freeing its USB request and buffer.

r5 reversed that cleanup order. The next vehicle run opened the USBMUX pipes, recorded a failure on the first 20-byte write, continued into the network test, restored configuration 1, and exited with code 46. The log preserved a single write result of `-1`. It contained no raw driver status or actual byte count.

r6 uses explicit bulk completion callbacks for USBMUX reads and writes and for network writes. The receiver now distinguishes a rejected submission, a missing completion callback, a driver-reported timeout and a short transfer. Network receive failures carry their own direction and status. On the host, 18 bulk I/O cases, 11 cleanup cases, 12 receiver-entry scenarios and 18 log-summary checks passed. The public test command includes the bulk and cleanup suites plus portable core and interaction tests.

## Reading vehicle results

For USB bulk I/O, check the direction, completion status, requested length and actual byte count. An Ethernet frame in each direction confirms frame exchange, but not IPv6 neighbor discovery or CarPlay authentication. Confirm the first CarPlay picture with both a decoded-frame log and a matching observation on the vehicle screen.

QNX documents submission and completion separately. [usbd_io](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_io.html) · [usbd_urb_status](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_urb_status.html)

## Earlier emulator work

An earlier experiment used a separate K0942 European firmware image. QEMU started original QNX processes on an emulated SH7785 and reached part of the factory graphics initialization chain. The NVIDIA media service and display-surface attachment remained unresolved, so the emulator produced no verified factory framebuffer. The local video observations above came from the physical K0742 unit. The earlier source layout and dated experiment notes remain available in the [previous repository snapshot](https://github.com/johnsonliu51/audi-mmi3g-research/tree/9b9e85e15796d68b31bc37576a8c81c4706d3a75).
