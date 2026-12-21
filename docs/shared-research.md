# Shared research by vehicle and firmware

[Submit a test report](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=vehicle-report.md) · [Browse reports](https://github.com/johnsonliu51/audi-mmi3g-research/issues?q=is%3Aissue%20%22%5BVehicle%5D%22%20in%3Atitle) · [Project overview](../README.md)

**One physical vehicle has a documented live CarPlay picture.** Look up both the vehicle and the full MMI firmware string before comparing results. An unlisted combination has no report here yet. The [installation guide](install.md) explains why a source ZIP cannot install CarPlay on a stock unit.

## Vehicle index

| Model and year | Platform | Head unit and firmware | Verified in the vehicle | Open questions |
| --- | --- | --- | --- | --- |
| [2014 Audi S5](#2014-audi-s5) | B8.5 | MMI 3G Plus · `HN+_CN_AU3G_K0742` | Wired AMI video, full-screen picture, Home and Apple Maps | Other apps, controls, audio, trust reuse, image quality and acceleration |

Use one row per model, platform and firmware combination. Keep separate results for different receiver builds in the vehicle notes below. A single successful run does not establish compatibility across an entire model line.

## 2014 Audi S5

**B8.5 · MMI 3G Plus · `HN+_CN_AU3G_K0742`**  
Factory AMI USB port, Lightning iPhone and factory display. QNX 6.3.2 on SH7785. The owner supplied the model and year. RX19 is the latest confirmed installation. [Vehicle history](field-results.md) · [RX22 review and source](../rx22/README.md)

| Feature | Evidence | Next useful observation |
| --- | --- | --- |
| Wired connection | **Vehicle verified.** A live iPhone picture reached the factory screen over AMI USB. | Record the cable and whether a second connection succeeds. |
| Full-screen video | **Vehicle verified.** RX18b showed a partial picture. RX19 filled the screen. Lag and poor detail remained. | Record the incoming dimensions separately from the display size. |
| App selection | **Partial.** Home and Apple Maps were visible. Selecting other apps produced no visible response. | On Home, move focus one step, then select Music or Settings. Report focus movement and the app that actually opens separately. |
| Rotary input and MEDIA exit | **Offline only for the revised controls.** RX23 adds handling for separate rotary packets. | Compare the center press with the upper-right key. Check whether MEDIA returns to the factory interface with the phone connected. |
| Trust on reconnect | **Open.** The iPhone repeated its trust prompt. RX23 passed synthetic pairing reuse tests. | After initial approval, reconnect the same phone twice and report the number of prompts. |
| Wired audio | **Offline only.** Synthetic stereo PCM passed at 44.1 and 48 kHz. | State whether music is audible from the vehicle speakers and which source is active. |
| OEM video playback | **Offline only.** RX22 added an OEM player attempt and software fallback. | Report visible motion, stalls and fallback separately. Playback progress alone cannot prove hardware decoding. |

RX22 is the public source snapshot. RX23 is a local test build awaiting its first vehicle run. Writing a card does not confirm installation. When reporting a regression, include the last working build and the first failing build.

## Other firmware and panel research

These observations help developers compare implementations. They do not establish in-car CarPlay support.

| Firmware or setup | Evidence | Remaining question |
| --- | --- | --- |
| European K0942 image | [Project QEMU experiment](field-results.md#earlier-emulator-work) reached part of graphics initialization. | Factory framebuffer output and the media service remain unverified. |
| HN+ K0942_3 | [Toolkit emulator notes](https://github.com/dspl1236/MMI3G-Toolkit/issues/19#issuecomment-7107070426) describe keys and rotary counts in one 27-byte frame. | Which physical panels use that layout? |
| Firmware unreported | [Separate rotary packet notes](https://github.com/dspl1236/MMI3G-Toolkit/issues/19#issuecomment-7105589337) describe type `0x02` packets. | Are offsets 6 and 7 relative to the payload or the whole frame? Which changes clockwise? |

[Join the cross-project discussion](https://github.com/dspl1236/MMI3G-Toolkit/issues/19#issuecomment-7914298491)

## Add a result

1. [Open a vehicle report](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=vehicle-report.md) for one vehicle and firmware combination. Bench and emulator observations are welcome when clearly marked. Test only while parked.
2. Include the actual installed build, one repeatable action and what you saw or heard. Mark anything you did not try as **Untested**. A reproducible failure is useful.
3. To update this page directly, [propose an edit](https://github.com/johnsonliu51/audi-mmi3g-research/edit/main/docs/shared-research.md). Add a row and a short section with a link to the report. Preserve older results when builds disagree.

**Vehicle verified** means a physical observation on the listed setup. **Partial** means only some steps worked. **Offline only** covers simulated or host tests. **Open** identifies an unresolved observation or question.

Keep VINs, serial numbers, phone identifiers, credentials, pairing records, raw logs and card images private. Share only a short, redacted description.
