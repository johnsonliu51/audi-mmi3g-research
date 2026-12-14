# R11 Public Review 1

> **Historical public RX1 package / 历史公开 RX1 包（2026-12-14 更新）：** 后续 RX2–RX6 实车测试已通过 Lockdown 配对及 iAP2 配件认证；RX5 推进到 TCP 控制监听，尚未建立手机连接。此下载仍为 RX1，不包含 RX2–RX6 成果。参见 [最新实车进展](../docs/field-results.md#rx1rx6-vehicle-progress-december-14-2026) 与 [网络控制研究](../docs/control-session.md)。The following guide describes this particular RX1 package, not the latest vehicle build.

**Audi MMI 3G Plus · 有线 CarPlay 协作测试**　｜　[English](#english)　｜　[提交测试结果](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=public-review.md)

本轮希望回答两个问题。iPhone 延迟确认信任时，接收器能否完成配对？USB 模式切换后，配置值能否从 0 恢复？**还没有实车证据证明可以正常使用 CarPlay。**

> [!IMPORTANT]
> 这是开发环境的**项目应用首装包**。没有 R7d 或 clean1 也能安装应用。必须已有获授权的本机诊断执行入口和兼容的 AMI USB 配置。原厂未改装车机仅插入空白卡不会启动本包。包内没有固件、诊断引导或原厂菜单注册程序。请勿进入固件更新界面。
>
> 已有 R7d、clean1 或其他版本的车机请勿用本包升级。PR1 遇到非本版安装会停止。

## 下载与校验

| 文件 | 用途 |
| --- | --- |
| **[下载应用首装包 · 1.41 MiB](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1.zip)** | 包含 SH4 接收器、运行库、辅助程序、菜单资源、校验工具与安装脚本 |
| [下载对应源码 · 1.65 MiB](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1-source.zip) | 含固定版本 lwIP、构建脚本、主机测试及首装模拟，不需要把它放到 SD 卡 |
| [SHA-256 校验清单](SHA256SUMS) · [构建说明](SOURCE.md) · [第三方声明](NOTICE.txt) | 可复现构建与分发说明 |

**唯一目标**　`HN+_CN_AU3G_K0742` · QNX 6.3.2 · SH7785 小端。其他固件、地区和硬件尚未验证。项目使用原车 AMI USB 和显示屏，目标是不依赖外置 CarPlay 盒子。

`pair-rx1` 接收器为 517,306 字节。它与开发测试卡上的候选程序逐字节一致。车机配置、已有身份和测试结果不会随软件包复制。

## 现在能做到什么

| 项目 | 已有证据 | 还缺什么 |
| --- | --- | --- |
| 安装与菜单 | 早期版本在一台 K0742 更新过接收器和菜单图标，车主看到过 CarPlay 项 | PR1 首装尚未实车验证。菜单资源能否加载取决于既有注册环境 |
| MFi 身份 | clean1 实车记录了本地导入成功，后续接收器能打开身份 | PR1 导入回归、完全断电后保留、手机端 MFi 认证 |
| USB 与网络 | USBMUX 建连，能读取手机公钥，观察到 IPv6 邻居发现 | 一次会话配置为零，退出 45。持续传输仍待测 |
| iPhone 配对 | 公钥匹配，车主报告点了“信任”。原版随后在 `phone_pair_check` 退出 56 | 新版能否收到完整 ACK 和成功的 Pair 应答并进入 `carkit_tls` |
| 画面与声音 | 早期测试在车机上看到本地色块、H.264 动画和原厂界面恢复 | 实时手机画面、可听手机音频、输入控制、长时间稳定性 |

### 本轮修复与验证

模拟手机在第 12 秒把 USBMUX ACK 和 Pair 应答一起发回，每组仅发送一次 Pair。

| 接收器 | 离线结果 |
| --- | --- |
| clean1 · `39fd61e` | 第 5 秒返回 `-2` |
| 上一候选 · `ab97506` | 第 5 秒返回 `-3` |
| **pair-rx1 · PR1** | **第 12 秒返回 0** |

新版允许最后一段 Pair 的 ACK 使用首次请求剩余的 45 秒总预算。它仍要求完整确认和有效答复。普通请求的 ACK 期限及 USB 驱动计时保持不变。选择 USB 配置后也会短暂复查零值，确认手机与接口仍一致。

**已离线通过**　15 个配对场景、USB 配置、NCM、音频，以及 20 个安装脚本场景。发布源码重编的接收器和空间检查程序都与下载包一致。模拟用替身代替硬件调用和凭据导入，不能确定实车退出 56 的唯一原因。[对照记录](../docs/field-results.md#pair-rx1-host-comparison)

## 如何测试

1. **确认环境。** 只在车辆停稳、供电稳定并获授权时操作。检查完整固件字符串。需要能调用 `joint-diag/run.sh` 的本机入口，其唯一参数为 SD 卡实际挂载根目录。没有这项条件请使用源码包参与离线测试。
2. **准备专用卡。** 校验应用 ZIP 的 SHA-256，解压到独立 FAT32 测试卡根目录。应直接看到 `ACTION.txt`、`START-HERE.txt` 和 `joint-diag`。不要覆盖在用的诊断卡。可在修改动作文件前运行 `python3 verify.py`。
3. **断开手机，先执行 CHECK。** 每次调用只执行 `ACTION.txt` 中的一项操作。默认检查不向车机安装程序。每次更改文件后安全弹出，车机读写期间不得拔卡。
4. **执行 INSTALL，再执行 VERIFY。** 将动作文件改为对应的单行大写英文，分别调用入口。两次最新回执均为 `exit=0` 才能确认应用已安装。安装目录为 `/mnt/efs-persist/mmi-carplay-lab/menu-r7d`。已有的非 PR1 目录不会被覆盖。
5. **身份由每位测试者单独准备。** 仅当你拥有合法、匹配的本地身份且需要导入时，才由你在本地选择 `PROVISION`。参见[原有导入说明](../docs/install.md)。没有身份仍可验证安装。不要共享证书、私钥、配对记录或原始日志。
6. **测试 RUN。** 停车状态下连接 iPhone，选择 `RUN`，按手机实际提示操作。该入口直接运行已安装的接收器，不依赖菜单显示。结束后将动作文件改回 `CHECK`。

| 操作 | 效果 |
| --- | --- |
| `DISABLE` / `RESTORE` | 停用已验证的 PR1 或恢复同一份安装。不会覆盖其他版本 |
| `REMOVE` | 先停用，再移除经校验的 PR1 应用文件。保留用户身份、配对资料和日志 |
| 安装中断 | 先 `VERIFY`。若未激活、暂存文件匹配且锁已正常释放，可重试 `INSTALL`。遇到冲突请保留现场，不要强删目录或锁 |

## 如何回报结果

首先看卡根目录 `REVIEW-RESULT.txt` 最新一行，再看相同编号的 `joint-diag/logs/pr1-N/review.txt`。没有新增回执表示执行未确认。平台不匹配可能在写回执前退出。RUN 的原始会话只在本地查看。

| 现象 | 请记录 |
| --- | --- |
| 12 / 45 | 发生在 CHECK 还是 RUN，USB 配置值是否从 0 恢复 |
| 40 / 76 | 本地身份是否可用、导入动作是否成功。不要提供任何身份文件 |
| 56 / 57 | 对应阶段、信任提示、等待时长、`pair_request_result`、`pair_ack_remaining_ms`、是否有 `mux_ack_timeout` |
| 67 / 69 / 71 / 72 / 74 | 依次排查占用、文件校验、旧版或目录冲突、存储条件、写入或同步结果 |
| 进入 `carkit_tls` 或更远 | 记录最远阶段、解码帧数、实际看到的画面、听到的声音和是否恢复原界面 |

[用测试模板提交 Issue](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=public-review.md)。只填必要结果，删除 VIN、序列号、手机号、设备标识和路径中的个人信息。**不要上传整卡、日志包或未脱敏截图。**

## English

**Public Review 1 is a first installation of the application for an authorized K0742 development setup.** It needs a local diagnostic execution entry and a compatible USB policy. It does not bootstrap a stock unit, alter firmware or register an OEM menu. Existing non-PR1 installations are refused.

Download the [application ZIP](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1.zip) or [matching source](https://github.com/johnsonliu51/audi-mmi3g-research/raw/refs/heads/main/public-review/R11-pair-rx1-PR1-source.zip). Verify [SHA-256](SHA256SUMS). Follow [START-HERE](START-HERE.txt). With the car parked, run CHECK, INSTALL and VERIFY separately. PROVISION is an optional owner action. RUN starts the receiver without the menu. DISABLE and RESTORE are reversible. REMOVE after DISABLE preserves personal data.

Earlier hardware runs showed local identity loading, USBMUX, IPv6 and local video. Pairing stopped at exit 56 and a separate run stopped at exit 45. The delayed ACK scenario now passes offline. PR1 installation, actual pairing, peer authentication, live video and audio remain unverified on the vehicle. Please report only redacted results via the [issue form](https://github.com/johnsonliu51/audi-mmi3g-research/issues/new?template=public-review.md).
