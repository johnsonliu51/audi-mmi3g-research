# Source-only update — 2026-11-19

This update adds the current CarPlay menu and key-routing policy, its English
acceptance document, a sanitized verification summary and the latest status
and vehicle roadmap. Three interaction source files replace their earlier
versions in the published source snapshot.

The source policy now specifies that MEDIA always opens the original
media-source menu, that the existing AMI item is labelled CarPlay, and that
NAV/TEL request Apple Maps/Phone only when the current session supports the
action. Instrument guidance is documented as a future vehicle integration
target.

The repository remains public and source-only. This publication excludes
original or extracted firmware, QNX SDK/tool archives, installable binaries,
raw vehicle logs, SD images, device identifiers, pairing records, credentials,
certificates and private keys. Third-party source licensing remains documented
in current/THIRD_PARTY_NOTICES.md.

The 71 interaction checks and the isolated QNX SH build are offline evidence.
The source policy is not linked into the receiver or MMI, and no real iPhone
CarPlay session has been verified on the MMI.
