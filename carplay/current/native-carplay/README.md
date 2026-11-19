# Native receiver source

Research C sources, headers, synthetic-peer tests and licensed decoder/crypto
dependencies. The original core is version 0.4. Isolated 0.6 integration work
is under ../experiments/media-bridge.

The interaction policy in interaction/ models the requested MMI source-menu
and key behavior. It is not linked into the released receiver. No original MMI
key/source adapter, iPhone App-launch control or complete phone-to-display
runtime backend is included. A successful build must not be described as a
usable CarPlay application.

Run portable checks with python tests/run_portable.py from carplay/current.
The archived tests/run_*_tests.py scripts record the original Windows
laboratory layout and may require local compilers or generated fixtures.
