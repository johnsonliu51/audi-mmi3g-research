# Wired CarPlay research for Audi MMI 3G Plus

This project is building a receiver that runs on the original Audi MMI 3G Plus and connects to an iPhone through the AMI USB port. The test vehicle runs **HN+_CN_AU3G_K0742**, with **QNX 6.3.2** on a little-endian **Renesas SH7785**.

**December 13, 2026** - The K0742 detected a Lightning iPhone as an IPv6 neighbor over USB in two vehicle runs. The driver also saw the CarPlay entry in the factory MEDIA menu with the SD card removed. **No iPhone CarPlay session or phone video frame has been verified.**

| Milestone | Evidence |
| --- | --- |
| USB networking | In R10, the MMI received 17 Ethernet frames, sent four and learned an IPv6 neighbor on CDC-NCM. |
| Pairing and authentication | R8 timed out before sending a pairing request. R10 stopped earlier because the receiver had no local accessory identity. |
| Display and sound | Local H.264 playback and the return to the factory UI were observed. Live phone video, hardware decoding and audible wired phone audio remain open. |
| R11 candidate | The diagnostic card passed readback and the updater passed offline tests. Installation on K0742 still needs a vehicle run. |

## What you can run here

This repository contains research source and synthetic tests. The public receiver now includes [NCM stream recovery](src/rx_trace.h). A [PCM audio buffer](src/audio_ring.c) is available for standalone testing. The vehicle-specific updater, SD image, credentials and phone data are excluded.

## Explore the project

- [Field results](docs/field-results.md) records the evidence for USB, networking, authentication, the resident menu installer and video.
- [Build and test](docs/build.md) covers the portable tests and the QNX SH build.
- [Receiver entry point](src/receiver.c) coordinates USB setup, the phone session and display recovery. [USB bulk I/O](src/qnx_bulk_wait.h) contains the r6 transport change.
- [Factory controls](docs/controls.md) describes the intended behavior of MEDIA, NAV, TEL and the instrument cluster.

To run the host checks with Python 3.10+ and GCC with POSIX threads:

```sh
python tests/run.py --cc gcc
```

The target build requires a separately supplied QNX SDK. Running a phone session also requires the appropriate accessory identity and matching phone pairing record. See the [license and dependency notices](docs/licenses.md).
