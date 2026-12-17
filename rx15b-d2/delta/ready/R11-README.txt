R11 pair-rx15b 增量更新 d2 · K0742 开发卡
仅适用于已安装 pair-rx15a 的 K0742 项目开发车机。临时测试 NCM 配置 6、控制 3、数据 4、通知 0x87、IN 0x88、OUT 0x06。若布局不符，停止连接。
车辆停稳、保持供电，断开手机和网卡。等车机界面完全出现后再等 60 秒，插入 SD1。
读写中不要拔卡、按 MEDIA、重启或断电。没有进度弹窗。至少等待两分钟，确认读写停止后再取卡。
本次只替换 mmi-carplay-live 和 checksums.txt，共 461738 字节。其余 7 个文件原地复用。
保留原版和历次备份。pair-rx15a 的两个回滚文件位于本卡 R11-backup-rx15a 目录，请保留该目录及旧的 R11-backup-rx4、R11-backup-rx5, R11-backup-rx6, R11-backup-rx7, R11-backup-rx8, R11-backup-rx9, R11-backup-rx10, R11-backup-rx11, R11-backup-rx12, R11-backup-rx13, R11-backup-rx14 目录。
仅清理本应用旧安装器的暂存目录、复制中间文件和增量工作目录。不清理系统、日志、用户资料或备份。
以 R11-RESULT.txt 的新回执及 joint-diag/logs/r11-N/update.txt 为准。
r11_mode=delta release=pair-rx15b-d2 代表新安装器已经启动。
r11_delta=verified 和 result=receiver_updated exit=0 代表两项已更换、读回核对及同步。
空间不足、运行中、文件冲突时停止。不要强制删除锁或备份。意外中断后，重启并再次调用可复核已知状态。
本卡 R11.sh restore 只用于恢复配套 pair-rx15a。恢复后勿继续自动更新，避免再次安装。
完成更新后取卡，再连接手机并在 MEDIA 中测试。测试结束后断开手机并保持车机通电，等接收器退出后再插卡导出日志。
请核对 pair_check_attempt, rx15_decoder_check, video_config, video_backend, decoder_first_picture, decoder_frames, decode_fail, oem_video, oem_skip, oem_error, receiver_oem_layer, rtsp_step, ui_notice, setup_enter, stream_meta, setup_error, rtsp_reject, control_failure, event_summary, timing_summary, media_stage, session_end, session_stop、ncm_binding、iap2_begin, iap2_availability_to_start_ms, control_path, iap2_start_ack, iap2_summary, iap2_retry, mdns6、control_ipv6、control_ncm、control_summary 和 decoded_frames。读写结束后取回电脑。请勿公开原始日志。
测试版会保留至回滚或下次更新，不自动切换接口。无画面时请保持手机连接 4 分钟再拔线。

RX15b d2: 1344 KiB temporary, 1600 KiB after activation, plus filesystem overhead. See r11_space_phase in update.txt.
