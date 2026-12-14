# Network control session investigation

Updated December 14, 2026. Based on the [RX1–RX6 field evidence](field-results.md#rx1rx6-vehicle-progress-december-14-2026). RX5 is the furthest observed baseline; RX6 is the newest tested build. Public source is still RX1. Do not apply RX1 patches blindly to RX6 or claim a new executable is validated without its matching sources and a hardware test.

## Observed boundary

RX5 has local identity, successful Pair, TLS/CarKit and iAP2 acceptance, and an IPv6 neighbor on configuration 6 interfaces 5/6. Its listener was opened at 49153. Endpoint data was queued and acknowledged by USBMUX; this only establishes transport receipt. During the 30-second wait, the NCM trace saw no inbound TCP SYN and the listener accepted no connection. Debug network discovery and the endpoint handoff before RTSP or decoder changes.

RX6 chose interfaces 3/4 and received no Ethernet frames. Restore the proven 5/6 baseline in a controlled follow-up rather than treating the alternate interface as a fix.

## Initial source audit (public RX1 only)

- [stack_test.c](../r11/port/stack_test.c) creates the service on the NCM netif before obtaining the local IPv6 address and queuing the wired endpoint. Verify the corresponding RX5/RX6 code and actual listener/address consistency.
- [lwipopts.h](../r11/port/lwipopts.h) enables IPv6, UDP and TCP but disables IPv6 MLD and DNS in public RX1. This is not proof that discovery is absent in RX5 or that mDNS is required for this wired flow. Inspect the actual source and observe incoming discovery traffic before altering multicast settings.
- If discovery uses mDNS/DNS-SD, compare behavior against [RFC 6762](https://www.rfc-editor.org/rfc/rfc6762) and [RFC 6763](https://www.rfc-editor.org/rfc/rfc6763), including IPv6 link-local multicast on UDP 5353 and consistent PTR/SRV/TXT/AAAA records. These are general network standards, not evidence of a CarPlay-specific requirement.

## Diagnostic milestones

1. Reproduce RX5 with the existing owner-authorized phone and original network selection while parked. Retain the known good binary and checksums; preserve pairing and identity settings. Record the selected interface, IPv6 readiness, neighbor reachability, listener readiness and endpoint queue/transport status.
2. Instrument only aggregate, non-identifying network diagnostics in the matching source: count ICMPv6, UDP discovery traffic, TCP SYNs and other TCP packets by direction; distinguish frames observed at ingress, frames accepted by the IP stack and connections accepted by the listener. Report whether the advertised address and port match the live interface/listener without exposing the address itself. No raw credentials, certificates, identifiers or payloads in published logs.
3. Test the network path independently using a synthetic authorized peer in an isolated host test. Verify that normal inbound TCP reaches the listener; a TCP connection from a synthetic peer alone is not phone acceptance.
4. Interpret the actual phone trace: no SYN at ingress suggests peer discovery/endpoint selection or peer state; SYN at ingress but not at the TCP stack suggests filtering, addressing or parsing; SYN received but no successful handshake suggests response/routing or listener state. Only after a real accepted socket investigate the application control exchange and media negotiation.
5. Preserve the successful authentication path and avoid changing multiple variables at once. Require a new verified build, checksum manifest, bounded timeouts, rollback and observed USB/display cleanup. Do not replace the user's working card with an untested candidate.

## Definition of progress

A new run must report an actual inbound TCP handshake and accepted control socket from the test phone before declaring control connectivity solved. A valid control request/reply and successful setup are separate milestones. A decoded live phone frame plus visual confirmation on the MMI is required for video. Audible phone audio and controls need independent tests. The next code changes are blocked on obtaining the matching RX5/RX6 source tree, not the old PR1 archive.

