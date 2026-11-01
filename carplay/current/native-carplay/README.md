# Native receiver source

Research C sources, headers, synthetic-peer tests and licensed decoder/crypto dependencies.
The original core is version 0.4; isolated 0.6 integration sources are under
`../experiments/media-bridge`. They have not replaced the installed Lab 0.1.
There is no complete phone-to-display runtime backend. In particular, `--run`
must not be described as a usable CarPlay application.

Run the portable checks with `python tests/run_portable.py` from `carplay/current`.
The archived `tests/run_*_tests.py` scripts record the original Windows laboratory
layout and require local compiler tools and, for some suites, generated fixtures.
They are retained as test source, not a turnkey public test harness.
