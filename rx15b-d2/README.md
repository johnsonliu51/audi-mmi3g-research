# RX15b-d2 开发评审 / Developer review

2026-12-17 · HN+_CN_AU3G_K0742 · QNX 6.3.2 · SH7785 little-endian

**实车已收到 iPhone 的 H.264 High Profile 视频配置。尚未确认车机显示出第一帧手机画面。** 最近一次成功安装的是 RX15a。RX15b-d2 已写入测试卡，等待实车安装和连接验证。

**The phone reached video configuration on RX13 and RX14. A visible frame on the factory display remains unconfirmed.** RX15a is the last confirmed installation. RX15b-d2 has passed offline checks and SD readback only.

[下载源码 / Source ZIP](R11-pair-rx15b-d2-source.zip) · [SHA-256](SHA256SUMS) · [空间检查源码](delta/space.c) · [更新脚本](delta/ready/R11.sh) · [历史版本](../archive/README.md)

这是开发者源码快照。增量逻辑只适用于已核验的 RX15a 开发环境。没有提供原厂车机首次安装包、自动启动入口或可直接插卡的镜像。请勿将源码解压到车机 SD 卡上。历史 Public Review 1 仍对应 RX1。

Source review only. The incremental installer expects an existing verified RX15a installation and matching rollback files. Do not copy this archive to a vehicle SD card. It excludes the target binaries, SDK, firmware, personal credentials, pairing records and raw vehicle logs.

## 实车记录 / Vehicle evidence

| 版本 | 已观察到的结果 | 仍需验证 |
| --- | --- | --- |
| RX2–RX6 | 六次记录完成 Lockdown 配对和 iAP2 配件认证 | 后续版本能否稳定复现 |
| RX10–RX12 | 代码改用配置 6、控制接口 3、数据接口 4，处理通知端点 `0x87` 和投屏控制消息 | 仅在指定布局上测试，未证明所有手机都适用 |
| RX13 | 配对检查成功，进入 `video_session`，收到 `profile=100 level=30`，即 High Profile 3.0。旧解码路径在视频配置阶段退出 52 | 尚未证明能解码手机首帧 |
| RX14 | `oem_skip=high_config`，记录到一组 SPS/PPS，视频阶段退出 52 | 未证实原厂播放器能显示该码流 |
| RX15 | 两次安装停止，退出 65 | 不能作为已运行的实车版本 |
| RX15a | 第 39 次更新成功，第 40 次确认已安装。随后 `pair_check_attempt=1 result=-3`，在 `phone_pair_check` 退出 56 | 本次连接没有走到视频阶段 |
| RX15b-d1 | 第 41 次在复制前停止，退出 72。可用 1,985 KiB，要求 2,051 KiB，旧缓存清理数为 0 | 车机仍是 RX15a |
| RX15b-d2 | SD 卡上 8 项文件读回一致，接收器与 d1 相同 | 等待车机回执和新会话 |

Exit 52 occurred at different stages across releases. RX5 waited for network control. RX13 and RX14 reached video configuration. Compare the stage and build together with the exit code. RX15a stopped earlier at pairing (56). Attempt 41 stopped in the installer (72) before the new receiver ran.

## 改动与验证范围 / Changes and limits

- **视频**　RX15 引入 libavc 软解码路径，目标为 720×432、8 位 4:2:0、低延迟 High Profile 3.0/3.1，单个访问单元上限 128 KiB，解码器分配预算 6 MiB。主机测试无法验证车机显示层或实时帧率。
- **计时**　RX15b 调整 SH4 GCC 3.3.5 构建下的计时处理，保留原有信任、协议和超时设置。退出 56 是否消失仍待实测。
- **空间**　d2 将暂存期间预留从 1,600 降至 1,344 KiB，另计 8 个分配单元，并按新旧文件中较大的一组计算暂存需求。按第 41 次的 `unit=1` 计算，安装门槛为 1,799 KiB，余量约 186 KiB。实际可用空间会变化。
- **回滚**　更新两个文件，复用七个文件。提交前失败时清理已识别的暂存文件。同步和校验后复查 1,600 KiB 加 8 个分配单元的剩余空间。若出现 `verified_but_free_space_low`，接收器已经替换且通过校验，安装器返回 72，不会再开始一次复制。
- **离线验证**　开发环境中的 57 项模拟安装测试通过，包含 1,985 KiB 安装与回滚、差 1 字节、提交前空间下降、断电恢复和文件冲突。这套测试依赖本地历史版本夹具，未随源码分发。下方检查可单独复现。

## Reproduce offline checks / 复现离线检查

On Linux use Python 3.10+, GCC, pthreads, AddressSanitizer and FFmpeg with libx264. Start in this directory after downloading the ZIP and checksum file.

```sh
sha256sum -c SHA256SUMS
unzip R11-pair-rx15b-d2-source.zip
cd R11-pair-rx15b
sha256sum -c SHA256SUMS
python3 r11/check.py
(cd offline && sh validate.sh)
gcc -Wall -Werror -DSPACE_TEST delta/space.c -o check-space
./check-space
```

The offline run passed eight Baseline/High combinations, 120 frames across stream changes, a 300-frame sequence and negative cases. The two-picture synthetic test reported a peak of 6,074,442 bytes for decoder allocations. This excludes the rest of the receiver and the operating system.

The ZIP root keeps the RX15b receiver name. Use `delta/` for d2. The embedded `r11/card/` scripts are historical. The four files in [delta/](delta/) mirror the ZIP. See the ZIP's README for SH4 build settings and `r11/port/libavc/PROVENANCE.md` for decoder changes. Project code uses GPL-3.0-only. The archive includes the third-party notices, including libavc's Apache-2.0 license and NOTICE.

## 下次实车验收 / Next vehicle check

1. 先核对 `release=pair-rx15b-d2`、`r11_delta=verified` 和 `result=receiver_updated exit=0`。仅写卡成功无法证明车机已更新。
2. 核对新会话的构建版本、`pair_check_attempt`、`stage` 和退出码。若仍为 56，优先复查配对阶段。
3. 若进入视频阶段，分别记录 `video_backend`、`decoder_first_picture`、`decoder_frames` 和屏幕目视结果。离线自检帧不计入手机实车画面。
4. 反馈只需版本、阶段、计数、错误码和是否看到画面。请勿上传原始日志、设备标识、配对记录或凭据。
