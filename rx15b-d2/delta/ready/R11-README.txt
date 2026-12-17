R11 pair-rx15b incremental update d2 | K0742 development card

Only for a verified pair-rx15a installation. The test layout uses NCM
configuration 6, control 3, data 4, notification 0x87, IN 0x88 and OUT 0x06.
The receiver stops if the layout differs. It does not switch automatically.

Park and keep power stable. Disconnect the phone and network adapter.
Wait 60 seconds after the interface is ready, then insert the card in SD1.
There is no progress dialog. Wait at least two minutes and let all I/O finish.
Do not remove the card, press MEDIA, restart or interrupt power during I/O.

This update replaces mmi-carplay-live and checksums.txt (461,738 bytes)
and reuses seven files. Preserve the original installation and all backups,
including R11-backup-rx15a and R11-backup-rx4 through R11-backup-rx14.
Cleanup applies only to recognized staging and temporary application files.
Keep all system files, logs, user data and backups.

Read the new R11-RESULT.txt entry and joint-diag/logs/r11-N/update.txt.
r11_mode=delta release=pair-rx15b-d2 identifies this installer.
r11_delta=verified and result=receiver_updated exit=0 confirm replacement,
readback and synchronization. Check r11_space_phase for storage details.
Staging reserves 1,344 KiB and the final check requires 1,600 KiB, each
plus filesystem overhead. verified_but_free_space_low means the verified
replacement is already active despite exit 72.

Stop on low space, conflicts or a busy receiver. Never force removal of
locks or backups. After an interruption, restart and rerun to check state.
R11.sh restore applies only to the matching pair-rx15a backup. Avoid
running the automatic update again after a deliberate rollback.

After the update remove the card, connect the phone and test in MEDIA.
If no picture appears, leave the phone connected for four minutes.
Disconnect the phone, keep power on and wait for the receiver to exit.
Reinsert the card to export logs. Wait for I/O to finish before removal.
Check pairing, NCM, iAP2, control and session stages, video_config,
video_backend, decoder_first_picture, decoder_frames and decode_fail.
Record visible output separately. Keep raw logs private.
The test build stays installed until rollback or replacement.
