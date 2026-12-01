# Wired CarPlay research for Audi MMI 3G Plus

This project is building a receiver that runs on the original Audi MMI 3G Plus and connects to an iPhone through the AMI USB port. The test vehicle runs **HN+_CN_AU3G_K0742**, with **QNX 6.3.2** on a little-endian **Renesas SH7785**.

**Current milestone:** The vehicle now exchanges IPv6 Ethernet frames with a Lightning iPhone over USB configuration 6. An SD-based installer also reported success installing a resident MEDIA menu entry. IPv6 neighbor discovery, accessory authentication, no-SD menu visibility and the first phone video frame are still unverified.

| Revision | Where it ran | What happened |
| --- | --- | --- |
| r5 | MMI and Lightning iPhone | Configuration 6 opened. The first 20-byte USBMUX version write failed. The network interface opened and recorded zero Ethernet frames in either direction. USB configuration 1 was restored. |
| r6 | Host tests and QNX SH cross-build | Bulk I/O now waits for a completion notification and records the driver result and byte count. |
| r7d | K0742 MMI and Lightning iPhone | Configuration 6, CDC-NCM interfaces 5/6, received one and transmitted two IPv6 Ethernet frames. A later 24-byte receive completion failed NCM stream parsing. No IPv6 neighbor or phone video frame was obtained. The SD installer reported success, and USB configuration 1 was restored. |

## Explore the project

- [Field results](docs/field-results.md) records the evidence for USB, networking, authentication, the resident menu installer and video.
- [Build and test](docs/build.md) covers the portable tests and the QNX SH build.
- [Receiver entry point](src/receiver.c) coordinates USB setup, the phone session and display recovery. [USB bulk I/O](src/qnx_bulk_wait.h) contains the r6 transport change.
- [Factory controls](docs/controls.md) describes the intended behavior of MEDIA, NAV, TEL and the instrument cluster.

To run the host checks with Python 3.10+ and GCC with POSIX threads:

```sh
python tests/run.py --cc gcc
```

The public deliverable is research source. The target build requires a separately supplied QNX SDK. Running a phone session also requires the appropriate accessory identity and matching phone pairing record. See the [license and dependency notices](docs/licenses.md).
