#!/bin/ksh
# K0742 project application update only. Never remount or modify the OS.
set -f
umask 077
stop() { echo "r11_error=$1"; exit "$2"; }
[ "$#" = 1 ] || stop action_required 64
ACTION=$1
case "$ACTION" in check|trial|install|restore) ;; *) stop invalid_action 64 ;; esac
case "$0" in */*) parent=${0%/*} ;; *) parent=. ;; esac
SD=$(cd "$parent" && pwd -P) || stop path 65
case "$SD" in /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;; *) stop invalid_sd 65 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || stop platform 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || stop firmware 65
APP=/HBpersistence/mmi-carplay-lab/menu-r7d
PROVISIONED=/HBpersistence/mmi-carplay-lab/provisioned
LOCK=/fs/tmpfs/mmi-carplay-live.lock
RUNTIME=/bin/ksh
# END PLATFORM
SRC="$SD/joint-diag/carplay-phone-first-20261119"
LOG="$SD/joint-diag/logs"
LIVE="$APP/receiver"
OLD="$APP/receiver.before-r11"
NEXT="$APP/receiver.clean1-staged"
FILES="bounded.sh checksums.txt config-sync crypto-selftest libmmi-tlscrypto.so lifecycle.sh mmi-carplay-live random run-live.sh"
matches() (
    [ -f "$1" ] && [ ! -L "$1" ] || exit 1
    want=$2
    a=$(cksum "$1") || exit 1
    set -- $a
    [ "$1:$2" = "$want" ]
)
noentry() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
clean_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }
exact_tree() (
    clean_dir "$1" || exit 1
    set +f
    for p in "$1"/* "$1"/.[!.]* "$1"/..?*; do
        noentry "$p" && continue
        case "${p##*/}" in bounded.sh|checksums.txt|config-sync|crypto-selftest|libmmi-tlscrypto.so|lifecycle.sh|mmi-carplay-live|random|run-live.sh) ;; *) exit 1 ;; esac
        [ -f "$p" ] && [ ! -L "$p" ] || exit 1
    done
)
new_ok() {
    exact_tree "$1" || return 1
    matches "$1/bounded.sh" 774447657:1709 || return 1
    matches "$1/checksums.txt" 357746808:214 || return 1
    matches "$1/config-sync" 2508607911:7805 || return 1
    matches "$1/crypto-selftest" 3705516203:14563 || return 1
    matches "$1/libmmi-tlscrypto.so" 3262183104:2309384 || return 1
    matches "$1/lifecycle.sh" 3292970878:1824 || return 1
    matches "$1/mmi-carplay-live" 3342078228:514102 || return 1
    matches "$1/random" 3202544878:23264 || return 1
    matches "$1/run-live.sh" 577963787:12135 || return 1
    return 0
}
old_ok() {
    exact_tree "$1" || return 1
    matches "$1/bounded.sh" 774447657:1709 || return 1
    matches "$1/checksums.txt" 2126473463:214 || return 1
    matches "$1/config-sync" 2508607911:7805 || return 1
    matches "$1/crypto-selftest" 3705516203:14563 || return 1
    matches "$1/libmmi-tlscrypto.so" 3262183104:2309384 || return 1
    matches "$1/lifecycle.sh" 3292970878:1824 || return 1
    matches "$1/mmi-carplay-live" 2952103235:472790 || return 1
    matches "$1/random" 3202544878:23264 || return 1
    matches "$1/run-live.sh" 3952470337:7696 || return 1
    return 0
}
clean_dir "$SD/joint-diag" && clean_dir "$SRC" || stop bad_payload 69
if [ "$ACTION" = restore ]; then
    matches "$SRC/lifecycle.sh" 3292970878:1824 || stop bad_helper 69
else
    new_ok "$SRC" || stop bad_payload 69
    if [ "$ACTION" != install ]; then
        matches "$SD/R9DSP.MP4" 2212021868:552097 || stop bad_clip 69
    fi
fi
if [ "$ACTION" = check ]; then
    "$SRC/mmi-carplay-live" --check-platform || stop platform_check 65
    echo "r11_check=ok"
    exit 0
fi
if [ "$ACTION" = trial ]; then
    if noentry "$LOG"; then mkdir "$LOG" || stop no_log_space 68; fi
    clean_dir "$LOG" || stop bad_log_path 68
    exec "$RUNTIME" "$SRC/run-live.sh" --receiver "$SRC" "$PROVISIONED/identity" "$PROVISIONED/phone.plist" "$LOG" --attached
    exit 69
fi
# Only this project's already-installed menu is supported.
clean_dir "${APP%/*}" && clean_dir "$APP" || stop menu_missing 71
matches "$APP/launch.sh" 3175504159:260 && matches "$APP/menu-overlay.jar" 3442514437:19133 || stop menu_mismatch 71
[ ! -L "$APP/enabled" ] && [ -f "$APP/enabled" ] && [ "$(cat "$APP/enabled")" = r7d ] || stop menu_inactive 71
[ -w "$APP" ] || stop application_read_only 72
. "$SRC/lifecycle.sh" || stop invalid_helper 69
if ! mkdir "$LOCK" 2>/dev/null; then
    clean_dir "$LOCK" || stop lock_creation_failed 67
    stop receiver_busy_or_unknown_owner 67
fi
if ! echo "$$" > "$LOCK/owner"; then remove_empty_owned_dir "$LOCK"; stop lock_failed 67; fi
release_update() {
    saved=$?
    trap - 0
    if noentry "$LIVE" && old_ok "$OLD"; then
        if mv "$OLD" "$LIVE"; then echo r11_recovery=exit_restored; else saved=74; fi
    fi
    release_run_lock || saved=75
    exit "$saved"
}
trap 'release_update' 0
trap 'exit 89' HUP INT TERM
if noentry "$LIVE"; then
    old_ok "$OLD" || stop missing_active_folder 73
    mv "$OLD" "$LIVE" || stop recovery_failed 74
    echo "r11_recovery=previous_restored"
fi
if [ "$ACTION" = restore ]; then
    if old_ok "$LIVE"; then echo "r11_restore=already_previous"; exit 0; fi
    new_ok "$LIVE" && old_ok "$OLD" && noentry "$NEXT" || stop no_verified_backup 73
    mv "$LIVE" "$NEXT" || stop move_active_failed 74
    if ! mv "$OLD" "$LIVE"; then
        noentry "$LIVE" && mv "$NEXT" "$LIVE"
        stop restore_failed 74
    fi
    old_ok "$LIVE" || stop restore_verify 74
    echo "r11_restore=previous_restored"
    exit 0
fi
if new_ok "$LIVE"; then old_ok "$OLD" || stop missing_backup 73; echo "r11_install=already_current"; exit 0; fi
old_ok "$LIVE" && noentry "$OLD" || stop unexpected_active_or_backup 73
matches "$SD/r11-space" 3112215014:5900 || stop space_helper_changed 69
"$SD/r11-space" || stop storage_check 72
if noentry "$NEXT"; then
    mkdir "$NEXT" || stop cannot_stage 72
fi
exact_tree "$NEXT" || stop unexpected_stage 73
# Verified staged copies survive interruptions. Never activate a partial file.
PART="$APP/receiver.clean1-part"
if ! noentry "$PART"; then
    [ -f "$PART" ] && [ ! -L "$PART" ] || stop unexpected_partial 73
    rm "$PART" || stop cannot_clear_partial 72
fi
for f in $FILES; do
    case "$f" in
        bounded.sh) expected=774447657:1709 ;;
        checksums.txt) expected=357746808:214 ;;
        config-sync) expected=2508607911:7805 ;;
        crypto-selftest) expected=3705516203:14563 ;;
        libmmi-tlscrypto.so) expected=3262183104:2309384 ;;
        lifecycle.sh) expected=3292970878:1824 ;;
        mmi-carplay-live) expected=3342078228:514102 ;;
        random) expected=3202544878:23264 ;;
        run-live.sh) expected=577963787:12135 ;;
        *) stop unexpected_name 73 ;;
    esac
    if matches "$NEXT/$f" "$expected"; then continue; fi
    noentry "$NEXT/$f" || stop unexpected_stage_file 73
    cp "$SRC/$f" "$PART" || stop storage_or_copy 72
    matches "$PART" "$expected" || stop copy_verify 74
    chmod 755 "$PART" && mv "$PART" "$NEXT/$f" || stop stage_file 72
done
new_ok "$NEXT" || stop stage_verify 74
"$NEXT/mmi-carplay-live" --check-platform || stop target_runtime 65
old_ok "$LIVE" && noentry "$OLD" || stop active_changed 73
mv "$LIVE" "$OLD" || stop cannot_back_up 74
if ! mv "$NEXT" "$LIVE"; then
    noentry "$LIVE" && mv "$OLD" "$LIVE"
    stop activate_failed 74
fi
if ! new_ok "$LIVE"; then
    noentry "$NEXT" && mv "$LIVE" "$NEXT" && mv "$OLD" "$LIVE"
    stop active_verify 74
fi
old_ok "$OLD" || stop backup_verify 74
echo "r11_install=receiver_updated carplay_session=unverified"
