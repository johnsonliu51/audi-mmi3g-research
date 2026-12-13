# Build and test

For the complete R11 clean1 receiver, follow the [R11 build instructions](../r11/README.md). The commands below cover the earlier portable receiver in `src/`. Run them from the repository root.

## Host tests

Use Python 3.10 or later and a GCC-compatible C compiler with POSIX threads and unnamed semaphores. On Windows, put the w64devkit `bin` directory on PATH.

```sh
python tests/run.py --cc gcc
```

The runner tests NCM reassembly and recovery, PCM buffering, the protocol core, session policy and factory keys, then exercises the receiver's bulk I/O and cleanup code against simulated USB completions. Test executables and local reports are written under `build/`. No vehicle connection is needed.

## Build the K0742 receiver

Use a Linux build environment capable of running the QNX 6.3.2 SDK host tools, with the SH little-endian target, GCC 3.3.5 components and target C libraries installed. Set `QNX_HOST` and `QNX_TARGET` to the respective directories of your SDK. Supply lwIP 2.1.3 separately:

```sh
git clone --depth 1 --branch STABLE-2_1_3_RELEASE https://github.com/lwip-tcpip/lwip.git ../lwip
export LWIP_ROOT="$(cd ../lwip && pwd)"
sh tools/build-qnx.sh
```

The output is `build/qnx/mmi-carplay-live`, an ELF32 little-endian SH executable using the QNX dynamic loader. The build script compiles the units listed in `tools/qnx-sources.txt`. The pinned lwIP commit is `6ca936f6b588cee702c638eee75c2436e6cf75de`.

## Historical r6 build comparison

The r6 candidate staged on the SD card has SHA-256 `e7490cf7129384804f94b6007bf8a11a88e15aeec8fe3e4a383f6edd6e68595d`. The public build script produced `061830bbae504c05625c951011114f304443add7cd9d9138fca556e968a27814` with the original SDK. The two ELF loadable segments matched the SD candidate byte for byte, including their load addresses and sizes. The whole-file fingerprints differ. These fingerprints apply only to the original r6 snapshot. The public tree now includes later NCM changes. The standalone audio ring is exercised by the host suite only. R11 uses its own build script under the r11 directory.
