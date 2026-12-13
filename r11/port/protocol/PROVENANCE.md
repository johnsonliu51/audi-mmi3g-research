# Protocol source notes

The C port is licensed under GPL-3.0-only. It draws on [DiPlay](https://github.com/shihabal3amri/DiPlay), which credits xcertplay. See the [upstream license](licenses/DiPlay-LICENSE) and [dependency notices](../../../docs/licenses.md).

- [iAP2 framing](https://github.com/shihabal3amri/DiPlay/blob/858a7ee89c188f5c7d825fadbceb514f0bc73f7a/shared/src/main/java/com/shilapi/xcertplay/iap2/wire/Iap2Wire.kt) informed the control message parser. The [link layer](IAP2_LINK_PORT.md) is separate.
- The NTB16 codec follows the Ntb16Codec.kt design. R11 compiles the version in the parent directory. The older copy here is retained for source history.
- USBMUX separates framing, connection state and host I/O. The decoder checks message boundaries and retains partial input. Lockdown framing and the TLS backend have separate responsibilities.
- The AVC converter follows MediaCodecSupport.kt. It checks lengths, handles 1-, 2- and 4-byte NAL prefixes, and extracts SPS/PPS data from AVC configuration records. Parsing configuration data alone establishes no video playback.
