# Factory controls

These are integration targets. The portable state model has passed 71 scripted checks. The driver saw the CarPlay source with the SD card removed. Menu launch, physical key routing and cluster output still need vehicle confirmation.

| Driver action | Intended behavior |
| --- | --- |
| Connect an iPhone to AMI | Start CarPlay when the wired session and first frame are ready. If the same phone has a Bluetooth conflict, release its active Bluetooth connection and retain its pairing. |
| Press MEDIA | Open the original media-source menu every time. The current AMI entry should appear as **CarPlay**. Selecting it returns to the phone session. |
| Press NAV during an available session | Open Apple Maps on the connected iPhone. With no usable session, retain factory navigation. |
| Press TEL during an available session | Open CarPlay Phone. With no usable session, retain the factory phone function. |
| Follow navigation | First match the turn arrow, distance and street information supported by the original cluster. A full map requires separate evidence of a compatible video path. |

An MHI2/MU1440 project demonstrated maps on a different platform using stream 111 and MOST150. The K0742 cluster interface remains unverified. [MHI2 AltScreen reference](https://github.com/harman-f/mhi2_altscreen_carplay/tree/3598d427ae2f8c207d5c78510665f378b74631cc)
