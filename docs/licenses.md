# License and dependencies

Project-authored receiver and protocol code is distributed under GPL-3.0-only. [Project license](../LICENSE)

- **DiPlay.** The iAP2, USBMUX and session code acknowledges the upstream revisions in its source headers, including `24ae1fa52edbe27392a668d4c9e71a32d5691986`, `858a7ee89c188f5c7d825fadbceb514f0bc73f7a` and `615b32ce0b40cd0b99ce94ba23a512001553684f`. [Upstream](https://github.com/shihabal3amri/DiPlay) · [License](../r11/port/protocol/licenses/DiPlay-LICENSE)
- **Monocypher 4.0.3.** The receiver uses the BSD-2-Clause option of its dual license. [Upstream](https://monocypher.org/) · [License](../r11/port/native/vendor/monocypher/LICENCE.md)
- **H264BSD.** The decoder comes from Android frameworks/av at `2b6f22dc64d456471a1dc6df09d515771d1427c8`. The SH build includes a GCC 3.3 compatibility change for picture-order-count locals. [Upstream](https://android.googlesource.com/platform/frameworks/av/+/2b6f22dc64d456471a1dc6df09d515771d1427c8/media/libstagefright/codecs/on2/h264dec/) · [Apache-2.0 license](../r11/port/native/vendor/h264bsd/LICENSE)
- **lwIP 2.1.3.** The build uses the upstream network stack with the project's port settings. [Upstream](https://github.com/lwip-tcpip/lwip/tree/6ca936f6b588cee702c638eee75c2436e6cf75de) · [License](../licenses/lwIP-COPYING)
- **Research references.** PlayPort informed wire timing research. qnx-audi informed the investigation of native interfaces. [PlayPort](https://github.com/youcci/playport/tree/9a0882dd0ffe48e467b59d58b12d81391df55ade) · [qnx-audi](https://github.com/h4570/qnx-audi)
