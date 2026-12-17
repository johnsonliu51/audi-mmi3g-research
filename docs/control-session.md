# Network control session investigation

> **December 17, 2026** · [RX15b-d2 source and test results](../rx15b-d2/README.md). This page covers earlier builds. No first-install package is available for stock units.

Updated December 14, 2026. Based on the [RX1–RX6 field evidence](field-results.md#rx1rx6-vehicle-progress-december-14-2026). In this December 14 comparison RX5 reached the furthest network milestone. RX6 was the latest tested build and RX1 was the public source at that time. Do not apply RX1 patches blindly to RX6 or claim a new executable is validated without its matching sources and a hardware test.

## Observed boundary

RX5 has local identity, successful Pair, TLS/CarKit and iAP2 acceptance, and an IPv6 neighbor on configuration 6 interfaces 5/6. Its listener was opened at 49153. Endpoint data was queued and acknowledged by USBMUX; this only establishes transport receipt. During the 30-second wait, the NCM trace saw no inbound TCP SYN and the listener accepted no connection. Debug network discovery and the endpoint handoff before RTSP or decoder changes.

RX6 chose interfaces 3/4 and received no Ethernet frames. Restore the proven 5/6 baseline in a controlled follow-up rather than treating the alternate interface as a fix.

## Initial source audit (historical public RX1)

- [stack_test.c](../r11/port/stack_test.c) creates the service on the NCM netif before obtaining the local IPv6 address and queuing the wired endpoint. Verify the corresponding RX5/RX6 code and actual listener/address consistency.
- [lwipopts.h](../r11/port/lwipopts.h) enables IPv6, UDP and TCP but disables IPv6 MLD and DNS in public RX1. This is not proof that discovery is absent in RX5 or that mDNS is required for this wired flow. Inspect the actual source and observe incoming discovery traffic before altering multicast settings.
- If discovery uses mDNS/DNS-SD, compare behavior against [RFC 6762](https://www.rfc-editor.org/rfc/rfc6762) and [RFC 6763](https://www.rfc-editor.org/rfc/rfc6763), including IPv6 link-local multicast on UDP 5353 and consistent PTR/SRV/TXT/AAAA records. These are general network standards, not evidence of a CarPlay-specific requirement.

## RX5/RX6 source comparison and RX7 diagnostic candidate (December 14)

The owner provided the RX5 and RX6 source archives. Only project code and network-test material were examined; no personal MFi files or credential material were opened, copied or published.

The actual RX6 source confirms the interface-selection regression: RX5 applied a narrowly scoped override for the exact unlabelled dual-function configuration-6 layout and selected control/data 5/6. RX6 removed that override and returned to normal ranking (explicit CarPlay label, Apple Ethernet configuration, then notification endpoint), which selected 3/4 on the observed layout. RX6 also added local IPv6/NS/NA counters. Both builds use the selected control interface for the wired transport announcement.

RX5 and RX6 both use a raw IPv6 TCP listener bound to the local NCM interface and a selected peer. The control endpoint is announced using the local IPv6 address and actual listener port. The RX6 host control-listener test passed on the loopback stack; this does not establish physical NCM delivery or peer acceptance.

A local RX7 diagnostic patch has been prepared against the exact RX6 archive (not the public RX1 checkout). It restores the exact-layout RX5 selection policy, retains normal ranking for labelled and other layouts, and adds bounded aggregate IPv6 classification before and after listener creation. It counts ICMPv6, UDP/5353, TCP, SYN/SYN-ACK, other TCP ports, local/peer matches, multicast, malformed and unsupported frames. It follows bounded IPv6 extension-header chains and does not reassemble fragments. These new counters do not print packet bodies or addresses, and do not change authentication, endpoint encoding, or discovery responses. UDP/5353 observation is not evidence that mDNS is required.

Local checks passed: the patch applies cleanly to RX6, the modified source hashes match, the production descriptor-selection regression test passes in both descriptor orders and with labels/other layouts, the new 12-case synthetic frame classifier passes with GCC warnings treated as errors, and the existing control-listener/idle-boundary loopback test passes. No full QNX build or vehicle run has been performed. The old RX6 delta installer checksums must not be used for the changed receiver. The latest patch is a local diagnostic candidate, not a new install package or a verified TCP connection.

The next test is to reproduce RX5 IPv6 connectivity, then compare the four aggregate `net_diag` phase lines with `control_ncm` and `control_summary`. If UDP/5353 traffic is observed, evaluate discovery separately; if no incoming SYN is observed, inspect endpoint/discovery readiness before changing the control protocol. If SYN arrives, distinguish ingress observation from actual TCP acceptance.

The public RX1 source and archives have not been replaced with the supplied RX6 archive. No personal credentials or raw logs are included in this update.

## Diagnostic milestones

1. Reproduce RX5 with the existing owner-authorized phone and original network selection while parked. Retain the known good binary and checksums; preserve pairing and identity settings. Record the selected interface, IPv6 readiness, neighbor reachability, listener readiness and endpoint queue/transport status.
2. Instrument only aggregate, non-identifying network diagnostics in the matching source: count ICMPv6, UDP discovery traffic, TCP SYNs and other TCP packets by direction; distinguish frames observed at ingress, frames accepted by the IP stack and connections accepted by the listener. Report whether the advertised address and port match the live interface/listener without exposing the address itself. No raw credentials, certificates, identifiers or payloads in published logs.
3. Test the network path independently using a synthetic authorized peer in an isolated host test. Verify that normal inbound TCP reaches the listener; a TCP connection from a synthetic peer alone is not phone acceptance.
4. Interpret the actual phone trace: no SYN at ingress suggests peer discovery/endpoint selection or peer state; SYN at ingress but not at the TCP stack suggests filtering, addressing or parsing; SYN received but no successful handshake suggests response/routing or listener state. Only after a real accepted socket investigate the application control exchange and media negotiation.
5. Preserve the successful authentication path and avoid changing multiple variables at once. Require a new verified build, checksum manifest, bounded timeouts, rollback and observed USB/display cleanup. Do not replace the user's working card with an untested candidate.

## Definition of progress

A new run must report an actual inbound TCP handshake and accepted control socket from the test phone before declaring control connectivity solved. A valid control request/reply and successful setup are separate milestones. A decoded live phone frame plus visual confirmation on the MMI is required for video. Audible phone audio and controls need independent tests. Matching RX5/RX6 sources have now been obtained locally and the RX7 diagnostic patch prepared. The remaining gates are the licensed QNX build, a verified delta installer and an authorized parked-vehicle test.
