# Build and test

> **2026-12-17** · [RX15b-d2 开发评审与源码 / Current source and test results](../rx15b-d2/README.md). 以下为历史记录与早期版本说明。尚无原厂车机首次安装包。

The current receiver is R11. Use the [R11 build and host-test instructions](../r11/README.md). Clone with submodules; the pinned lwIP revision is required.

Run the current source inventory and pairing, configuration, NCM and audio checks with Python 3.10+ and GCC:

```sh
python3 r11/check.py --cc gcc
```

For target compilation, use an installed and licensed QNX 6.3.2 Linux SDK with SH little-endian target libraries. The candidate output is `build/r11/mmi-carplay-live`. See the R11 README for environment variables and the existing SD updater's checksum restrictions.

[Public Review 1](../public-review/README.md) includes a cross-compiled receiver and a matching source archive. The receiver build alone does not prepare a card. See [installation status](install.md).

The earlier portable test runner, historical r6 build, and their fingerprints are available in the [previous source snapshot](https://github.com/johnsonliu51/audi-mmi3g-research/tree/39fd61ea99c21d1a847773498a14d44240c9f9f1).
