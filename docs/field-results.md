# Field results

Evidence through December 1, 2026. Vehicle observations apply to the tested K0742 unit and Lightning iPhone. No complete iPhone-to-MMI CarPlay session or phone video frame has been verified.

| Area | Observed | Next evidence needed |
| --- | --- | --- |
| USB discovery | The iPhone accepted the USB mode request and exposed six configurations. The MMI selected configuration 6, with CDC-NCM control interface 5 and data interface 6. | Verify iAP2 accessory authentication and a complete phone session. |
| USB networking | On r7d, the MMI received one Ethernet frame and transmitted two through configuration 6, interfaces 5/6. The first frame in each direction was IPv6. A later 24-byte USB receive completion was rejected by the NCM stream parser. The receiver exited 32 before discovering an IPv6 neighbor. The received bytes were not retained. | Capture the failing receive buffer and identify the rejected NTB or datagram field. Then verify IPv6 neighbor discovery. |
| Accessory identity and pairing | The vehicle receiver reported that both the accessory identity and matching phone pair record were missing. The real-phone iAP2 path was unavailable. USB configuration 1 was restored after the run. | Validate identity and pairing on the MMI, then record the phone's authentication response. |
| Resident MEDIA menu | The SD installer completed on the vehicle using its existing network-enabled startup script. It reported `installed_for_next_hmi_start` and exit 0. The receiver in this session was started directly from SD. | Restart the HMI with the SD removed. Confirm that CarPlay is visible beside Jukebox in the factory MEDIA source list and launches the resident receiver. |
| Main display | A driver watched RGB test patterns and a local H.264 motion clip display in normal color, followed by the factory interface. Short software decode samples measured about 44.6 fps at 640×360 and 31.0 fps at 800×480. | Decode and present a frame supplied by the connected iPhone. Sustained frame rate and hardware decoding remain open. |

## December 1, 2026 vehicle run

The r7d receiver identified the phone and selected USB configuration 6. On the CDC-NCM function it opened control interface 5 and data interface 6. The MMI received one Ethernet frame and sent two. Both first observed frames used the IPv6 EtherType.

During a later receive, the USB driver completed a 24-byte read. Feeding that completion to the NCM stream parser failed, so the receiver stopped with exit 32 before IPv6 neighbor discovery. The raw 24 bytes were not included in the run log, so the exact parser rejection cannot be reconstructed from this capture.

The receiver reported no accessory identity or matching phone pair record, and its iAP2 path was unavailable. No phone video frames were decoded. The receiver restored USB configuration 1. The SD installer successfully patched the existing network-enabled HMI startup script and returned exit 0, but the CarPlay menu has not yet been visually checked after an HMI restart with the SD removed.

The next receiver revision should keep configuration 6, interfaces 5/6, as the known bidirectional transport. It should preserve and report the complete receive buffer when NCM parsing fails. The next vehicle session should first check the resident menu after a no-SD restart, then verify the parser fix and valid accessory provisioning.

## What changed between r4 and r6

r4 stopped with a segmentation fault while opening USBMUX. Its fault address mapped to the vehicle USB library's request-release function. The receiver disconnected before freeing its USB request and buffer.

r5 reversed that cleanup order. The next vehicle run opened the USBMUX pipes, recorded a failure on the first 20-byte write, continued into the network test, restored configuration 1, and exited with code 46. The log preserved a single write result of `-1`. It contained no raw driver status or actual byte count.

r6 uses explicit bulk completion callbacks for USBMUX reads and writes and for network writes. The receiver now distinguishes a rejected submission, a missing completion callback, a driver-reported timeout and a short transfer. Network receive failures carry their own direction and status. On the host, 18 bulk I/O cases, 11 cleanup cases, 12 receiver-entry scenarios and 18 log-summary checks passed. The public test command includes the bulk and cleanup suites plus portable core and interaction tests.

## Reading vehicle results

For USB bulk I/O, check the direction, completion status, requested length and actual byte count. An Ethernet frame in each direction confirms frame exchange, but not IPv6 neighbor discovery or CarPlay authentication. Confirm the first CarPlay picture with both a decoded-frame log and a matching observation on the vehicle screen.

QNX documents submission and completion separately. [usbd_io](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_io.html) · [usbd_urb_status](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_urb_status.html)

## Earlier emulator work

An earlier experiment used a separate K0942 European firmware image. QEMU started original QNX processes on an emulated SH7785 and reached part of the factory graphics initialization chain. The NVIDIA media service and display-surface attachment remained unresolved, so the emulator produced no verified factory framebuffer. The local video observations above came from the physical K0742 unit. The earlier source layout and dated experiment notes remain available in the [previous repository snapshot](https://github.com/johnsonliu51/audi-mmi3g-research/tree/9b9e85e15796d68b31bc37576a8c81c4706d3a75).
