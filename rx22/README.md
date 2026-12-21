# RX22 developer review

[Project overview](../README.md) · [Source archive](R11-pair-rx22-source.zip) · [SHA-256](SHA256SUMS) · [Previous public review](../rx15b-d2/README.md)

**Vehicle installation pending.** RX22 was built for HN+_CN_AU3G_K0742 on QNX 6.3.2 and little-endian SH7785. The development SD card passed readback. The ZIP contains source code for review. It cannot install CarPlay on a stock head unit.

## What worked in the car

RX18b produced a live picture on part of the factory screen. RX19 expanded the picture to fill the screen. The tester reported lag and poor image detail. The CarPlay Home screen and Apple Maps were visible. Selecting other apps produced no visible response.

The last successful installation receipt identifies RX19. The card previously carried an RX20 updater, which by itself does not confirm installation. The developer updater recognizes verified RX19 and RX20 installations and retains both rollback copies. It replaces two files and reuses seven shared files.

## What changed

- **RX20** requests 800 × 480 video. A 720 × 432 stream still needs scaling to fill the screen. Scaling cannot restore detail missing from the source.
- **RX21a** revised rotary focus, selection and local MEDIA exit handling. It also added a wired stereo PCM path for 44.1 and 48 kHz. RX22 retains these changes.
- **RX22** lets eligible progressive H.264 High Profile streams at level 3.0 or 3.1 enter the factory playback path at either resolution. The earlier routing check restricted playback to Baseline. The media worker uses `spawn()` and shared memory.

## How video recovery works

The receiver decodes the first keyframe with libavc and checks the dimensions. It starts the OEM player once per eligible video session. Before switching display layers, it requires at least three consumed slots and a playback position of at least 250 ms.

A startup failure leaves software decoding active. Worker exit, queue pressure, a display-layer error or a stall of more than 2.5 seconds can trigger software recovery. The receiver replays compressed frames from the latest keyframe. The replay cache is bounded at 768 KiB or 90 frames. If another application takes the foreground, the video path stops.

The factory player can report progress even when the screen is black. Neither an advancing clock nor a successful layer switch proves that a hardware decoder is active. CPU load, memory use and latency on the target remain unmeasured for RX22.

## Offline evidence

| Check | Result |
| --- | --- |
| QNX builds and SH4 decoder self-test | Two byte-identical builds and a passing two-picture emulated check |
| Software display pipeline | 480 frames across both sizes, checked at sampled pixels |
| Media container | First six decoded frames at each size matched the reference |
| Routing and recovery | 22 simulated cases covering startup, stalls, worker exit, backpressure, foreground loss and display switching |
| Panel and audio | 256 button masks, two layouts and synthetic stereo PCM at both rates passed |
| Incremental update | 61 simulated cases per baseline, including interruption and restoration, plus 12 startup cases |

The media and display tests used simulated services. The results do not establish physical button behavior, speaker output or actual hardware acceleration.

## Next parked test

1. Confirm the installed build from the new receipt. Record whether the picture fills the screen and whether it freezes or goes black after startup.
2. On Home, check whether rotation moves focus. Compare pressing the knob with the upper-right Select key on Music, Phone and Settings. Note whether focus changes, an app opens or the screen stays unchanged.
3. Check whether MEDIA returns to the factory interface without unplugging the phone. Test music through the vehicle speakers and note whether the phone asks for trust again.
4. Report the input resolution and the sequence of `oem_ipc_probe`, `oem_video` and `video_fallback` events if available. Include the visible result alongside the events. Keep raw logs, device identifiers, pairing records and credentials private.

[Installation limits](../docs/install.md) · [Earlier field observations](../docs/field-results.md)
