# MHI2 AltScreen reference and K0742 portability

Reviewed on 2026-11-20. This review pins
harman-f/mhi2_altscreen_carplay to commit
3598d427ae2f8c207d5c78510665f378b74631cc.

## What the reference project demonstrated

The project targets selected VW Group MHI2 systems and instrument clusters.
Its physical-vehicle proof is a Škoda MU1440 P4526 with an AID10-class Virtual
Cockpit. On that vehicle, Apple Maps, Google Maps and Waze each produced live
moving navigation video in the original cluster.

The published path is CarPlay Auxiliary/ScreenAlt stream type 111, H.264,
direct MPEG-TS remux, /dev/mlb/isoTX2 and MOST150 to the Virtual Cockpit. The
cluster retains its factory chrome while the phone provides the map
presentation. This is a demonstrated full-map video path, not only route text
or a manually drawn turn arrow. SafeArea/ViewArea layout, lifecycle and motion
cadence still have open engineering work.

Evidence at the pinned revision:

- [MU1440 navigation vehicle proof](https://github.com/harman-f/mhi2_altscreen_carplay/blob/3598d427ae2f8c207d5c78510665f378b74631cc/docs/findings/MU1440_CARPLAY_NAVIGATION_POC_2026-09-29.md)
- [Stream-111 vehicle proof](https://github.com/harman-f/mhi2_altscreen_carplay/blob/3598d427ae2f8c207d5c78510665f378b74631cc/docs/findings/MU1440_CARPLAY_STREAM111_POC_2026-09-29.md)
- [Direct Virtual Cockpit video path](https://github.com/harman-f/mhi2_altscreen_carplay/blob/3598d427ae2f8c207d5c78510665f378b74631cc/docs/architecture/DIRECT_VC_VIDEO_PATH.md)

## What can inform K0742 work

- Keep the main type-110 screen and any type-111 instrument screen as separate
  display surfaces in one real phone session.
- If the target cluster accepts a compatible compressed stream, forwarding
  H.264 without decoding and re-encoding in the MMI may reduce work and delay.
- A phone-provided secondary screen can preserve the navigation app's own
  cluster layout rather than requiring a new map renderer in the MMI.
- If the target cluster has no video input, investigate the factory navigation
  data interface for turn arrow, road name and distance.

These are design ideas. The MU1440 authentication session, stream negotiation,
MPEG-TS contract, MOST device and Virtual Cockpit path are platform-specific.
The reference binary and /dev/mlb/isoTX2 write behavior do not establish a
K0742 interface.

## K0742 evidence and open questions

Static strings in the saved MMI3GApplication, MMI3GNavigation and MMI3GMedia
images include CarKombiAdapter, CarKombiExtPresCtrl, CarKombiPresCtrl and
BapCommDevCtrl.SPHBapComm. The saved mmi3g-srv-starter.cfg lists a MOST_NETWORK
package with RequestState STOP.

These names locate original cluster-control and BAP/MOST components for further
research. They do not prove that the K0742 cluster accepts type-111 video,
uses MOST150 for maps, or exposes a callable route-guidance API. They also do
not define the mapping for maneuver arrow, road name or distance.

## Next evidence

1. Verify a real iPhone type-110 CarPlay picture with the r4 receiver and
   confirm stock-display recovery.
2. During that real phone session, record whether iOS negotiates a secondary
   display, type 111 or navigation UI context.
3. Identify the actual K0742 instrument hardware, visible navigation fields
   and original data path. If it has no video sink, investigate turn guidance
   through the original cluster/BAP interface.
4. Consider an auxiliary video path only after confirming that the K0742 phone
   session and physical instrument path support it.

The MHI2 reference establishes that a full CarPlay map can reach a factory
cluster on another platform. Whether the K0742 supports video or guidance
metadata remains unverified.
