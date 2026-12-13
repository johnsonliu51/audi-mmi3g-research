# Build and test

The current receiver is R11. Use the [R11 build and host-test instructions](../r11/README.md). Clone with submodules; the pinned lwIP revision is required.

Run the current source inventory and portable NCM/audio checks with Python 3.10+ and GCC:

```sh
python3 r11/check.py --cc gcc
```

For target compilation, use an installed and licensed QNX 6.3.2 Linux SDK with SH little-endian target libraries. The candidate output is `build/r11/mmi-carplay-live`. See the R11 README for environment variables and the existing SD updater's checksum restrictions.

The latest candidate has not been cross-compiled. A source build does not produce a fresh-install SD package; see [installation status](install.md).

The earlier portable test runner, historical r6 build, and their fingerprints are available in the [previous source snapshot](https://github.com/johnsonliu51/audi-mmi3g-research/tree/39fd61ea99c21d1a847773498a14d44240c9f9f1).
