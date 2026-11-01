# Provenance and third-party notices

Project-authored receiver and protocol code is distributed under GPL-3.0-only.
This does not relicense proprietary QNX components or grant rights to accessory identities.

- DiPlay/xcertplay: protocol behavior was ported to bounded C modules. DiPlay commit
  `615b32ce0b40cd0b99ce94ba23a512001553684f`; the original earlier transport port
  uses commit `858a7ee89c188f5c7d825fadbceb514f0bc73f7a` where indicated by source
  provenance. See https://github.com/shihabal3amri/DiPlay and retained GPL license
  at `protocol/licenses/DiPlay-LICENSE`. No Android USB backend or accessory identity is bundled.
- Monocypher 4.0.3: https://monocypher.org/download/ . Used under BSD-2-Clause;
  `native-carplay/vendor/monocypher/LICENCE.md` preserves the upstream license.
- H264BSD: Android frameworks/av commit `2b6f22dc64d456471a1dc6df09d515771d1427c8`,
  `media/libstagefright/codecs/on2/h264dec`, Apache-2.0. Source copyright headers
  and `native-carplay/vendor/h264bsd/LICENSE` are retained. The isolated
  compatibility patch initializes two POC locals for GCC 3.3; originals are
  preserved in that vendor directory. A legacy non-UTF-8 arrow character in a
  NAL comment is rendered as ASCII in this publication. Unused SEI code is not linked.
- lwIP 2.1.3, commit `6ca936f6b588cee702c638eee75c2436e6cf75de`: only the authored
  port/test adapter and upstream COPYING are published here. Obtain upstream
  source separately: https://github.com/lwip-tcpip/lwip . The upstream tree is
  not bundled in this snapshot.
- qnx-audi supplied interface research leads, not copied game/input code:
  https://github.com/h4570/qnx-audi . PlayPort was reviewed as a protocol reference,
  not imported: https://github.com/youcci/playport commit
  `9a0882dd0ffe48e467b59d58b12d81391df55ade`.

QNX SDK headers, SDK executables (including random), system libraries, firmware,
disassemblies and memory dumps are excluded. Licensed local tools must be
provided separately. No certificate, private key, pairing record or real-phone
identity is included. Test-generated identities are not trusted accessories.
