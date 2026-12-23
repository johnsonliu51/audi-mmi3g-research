# RX36 USB survey

Read-only PCI and driver-name inventory for K0742. No iPhone connection is required. The survey does not switch USB roles, install firmware or establish CarPlay.

Build role.c with a QNX SH4 SDK. The launcher checks the expected binary checksum and runs on K0742 only. Results go to R36USB.TXT. Adjust the checksum only after verifying a new build. Back up the existing joint-diag/run.sh before installing the launcher.

## Findings

Stock startup uses EHCI/OHCI host drivers. The offline firmware inventory did not identify a device controller driver. PCI vendor/model IDs require a live survey. Hardware role switching remains unverified. Apple describes USB role swapping in [WWDC16](https://developer.apple.com/videos/play/wwdc2016/722/?time=339).

## Validation

Eight simulated PCI cases and six launcher cases passed locally. Real vehicle execution remains unverified. No MFi credentials, pairing records or OEM firmware images are included.

# RX35 notes

The adjacent RX35 patch addresses USBMux polling during video processing and local pairing cache permissions. Offline tests passed. Hardware decoding, exclusive key handling and instrument navigation still require vehicle validation. The patch targets the RX34 source baseline.
