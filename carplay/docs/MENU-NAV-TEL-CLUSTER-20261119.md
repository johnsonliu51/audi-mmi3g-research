# K0742 CarPlay menu, keys and instrument guidance

The wired AMI connection remains the iPhone interface. The original AMI entry
in the MMI media-source menu should be labelled **CarPlay** and keep its
existing source position. A usable iPhone session should start automatically.
After the user returns to the factory screen, the phone must not reclaim the
display until the user selects CarPlay again.

## User behavior and acceptance

| User action | Expected behavior |
| --- | --- |
| Connect an iPhone | Enter CarPlay automatically after the session and first frame are ready. If this same phone conflicts with the MMI Bluetooth connection, use the agreed handoff and keep its pairing. |
| Press MEDIA on any screen | Show the original media-source menu. If CarPlay is foregrounded, release its display and input resources first. Keep the phone session available when possible. A second MEDIA press still opens the factory source menu. |
| Select CarPlay from the factory source list | Resume CarPlay on the connected iPhone. With no usable iPhone, stay in the factory system and preserve other sources. |
| Press NAV while a CarPlay session is available | Open **Apple Maps** on that iPhone, including when the factory menu is currently visible. The behavior must still open Apple Maps when another navigation app is installed. |
| Press TEL while a CarPlay session is available | Open the **CarPlay Phone** interface, including from the factory menu. A single key press only opens the app. |
| Press NAV or TEL without a usable session or supported app action | Deliver the key to the corresponding factory MMI function. A detached phone or stale callback must not bring CarPlay back. |

CarPlay is the displayed name for the existing AMI source. The receiver must
still associate the confirmed MMI source with the active iPhone. Each physical
MEDIA edge should be delivered to the factory interface once, with the
media-source list as its destination. Acceptance must check the screen, not
just that a key event was sent.

NAV and TEL should be handled by CarPlay only when the current phone session
supports the requested app action. When returning from the factory menu, wait
until the CarPlay display is restored before requesting the app.

## Instrument guidance

Compare Apple Maps with the fields that the vehicle already displays for
factory navigation. Start with the next-turn arrow, distance to maneuver and
road name. Add remaining distance and arrival time if both the phone and
cluster support them. Guidance should remain available while the factory media
menu is foregrounded, as it does with factory navigation.

Test route start, approach to a turn, rerouting and route end. After route end
or iPhone detach, clear stale CarPlay guidance so factory navigation can
resume. A full map is a separate target that depends on a capable cluster, a
verified output path and a suitable phone stream. All three need evidence on
this vehicle.

## Evidence and limits

- The offline interaction model and its 71 scripted checks cover source
  selection, MEDIA release, NAV/TEL target selection, detach and stale-session
  callbacks. The checks use simulated inputs and completions. The model is not
  connected to the original MMI key or source-menu interfaces.
- The r4 receiver declares a single 800×480 main display and an empty HID list.
  Playport's requestUI example handles a UI request received from the phone.
  Neither establishes a working outbound request from this MMI to open Apple
  Maps or Phone.
- The saved K0742 MMI3GNavigation module contains
  CarKombiAdapter.SPHCarKombiAdapter and
  CarKombiExtPresCtrl.SPHCarKombiExt. These names identify native navigation
  code to investigate. The cluster's supported fields, external data
  interface and response to CarPlay guidance are not yet verified.
- DiPlay contains an example subscription to route-guidance updates. It shows
  that such messages exist in that implementation. It does not prove that this
  K0742 iPhone session will provide the same updates or that the factory
  cluster accepts them.

The next vehicle session remains focused on verifying the first real iPhone
picture with r4. Menu, physical-key, App-launch and instrument behavior each
require separate vehicle evidence.
