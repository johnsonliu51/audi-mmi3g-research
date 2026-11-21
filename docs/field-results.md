# Field results

Evidence through November 21, 2026. Vehicle observations apply to the tested K0742 unit and Lightning iPhone.

| Area | Observed | Next evidence needed |
| --- | --- | --- |
| USB discovery | The phone accepted the mode request, advertised six configurations, and the MMI selected configuration 6. | A version reply from the phone after the first USBMUX write. |
| USB networking | r5 opened the CDC-NCM data interface and selected alternate setting 1. The IPv6 step returned 32 with zero counted Ethernet frames and no neighbor. | Frames in both directions and a reachable link-local phone neighbor. |
| Accessory identity and pairing | The r5 launcher reported both the accessory identity and the matching phone pair record missing. A separate desktop identification experiment with iOS 17.7 reached identification acceptance. | Authentication and pairing in a real MMI session using valid provisioning. |
| Main display | A driver watched RGB test patterns and a local H.264 motion clip display in normal color, followed by the factory interface. Short software decode samples measured about 44.6 fps at 640×360 and 31.0 fps at 800×480. | Decode and present a frame supplied by the connected iPhone. Sustained frame rate and hardware decoding remain open. |

## What changed between r4 and r6

r4 stopped with a segmentation fault while opening USBMUX. Its fault address mapped to the vehicle USB library's request-release function. The receiver disconnected before freeing its USB request and buffer.

r5 reversed that cleanup order. The next vehicle run opened the USBMUX pipes, recorded a failure on the first 20-byte write, continued into the network test, restored configuration 1, and exited with code 46. The log preserved a single write result of `-1`. It contained no raw driver status or actual byte count.

r6 uses explicit bulk completion callbacks for USBMUX reads and writes and for network writes. The receiver now distinguishes a rejected submission, a missing completion callback, a driver-reported timeout and a short transfer. Network receive failures carry their own direction and status. On the host, 18 bulk I/O cases, 11 cleanup cases, 12 receiver-entry scenarios and 18 log-summary checks passed. The public test command includes the bulk and cleanup suites plus portable core and interaction tests.

## Reading the next vehicle result

For the first USBMUX write, look for `path=mux_out phase=completion` with `requested=20 actual=20 result=0`. That records the driver's completion of the write. A phone version reply establishes the next milestone. Examine `ncm_in`, `ncm_out`, Ethernet counters and the neighbor result separately. Confirm the first CarPlay picture with the decoded-frame log and a matching observation on the vehicle screen.

QNX documents submission and completion separately. [usbd_io](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_io.html) · [usbd_urb_status](https://www.qnx.com/developers/docs/6.3.2/ddk_en/usb/usbd_urb_status.html)

## Earlier emulator work

An earlier experiment used a separate K0942 European firmware image. QEMU started original QNX processes on an emulated SH7785 and reached part of the factory graphics initialization chain. The NVIDIA media service and display-surface attachment remained unresolved, so the emulator produced no verified factory framebuffer. The local video observations above came from the physical K0742 unit. The earlier source layout and dated experiment notes remain available in the [previous repository snapshot](https://github.com/johnsonliu51/audi-mmi3g-research/tree/9b9e85e15796d68b31bc37576a8c81c4706d3a75).
