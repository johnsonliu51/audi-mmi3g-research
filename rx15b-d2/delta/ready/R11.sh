#!/bin/ksh
# K0742 project application update only. Never remount or modify the OS.
set -f
umask 077
r11_fail() { echo "r11_error=$1"; exit "$2"; }
[ "$#" = 1 ] || r11_fail action_required 64
ACTION=$1
case "$ACTION" in check|trial|install|restore) ;; *) r11_fail invalid_action 64 ;; esac
case "$0" in
    /*) SD=${0%/*} ;;
    */*) SD=$(cd "${0%/*}" && pwd -P) || r11_fail path 65 ;;
    *) SD=$(pwd -P) || r11_fail path 65 ;;
esac
case "$SD" in /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;; *) r11_fail invalid_sd 65 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || r11_fail platform 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || r11_fail firmware 65
APP=/HBpersistence/mmi-carplay-lab/menu-r7d
PROVISIONED=/HBpersistence/mmi-carplay-lab/provisioned
LOCK=/fs/tmpfs/mmi-carplay-live.lock
RUNTIME=/bin/ksh
# END PLATFORM
SRC="$SD/joint-diag/carplay-phone-first-20261119"
LOG="$SD/joint-diag/logs"
LIVE="$APP/receiver"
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
shared_ok() {
    exact_tree "$1" || return 1
    matches "$1/bounded.sh" 774447657:1709 || return 1
    matches "$1/config-sync" 2508607911:7805 || return 1
    matches "$1/crypto-selftest" 3705516203:14563 || return 1
    matches "$1/libmmi-tlscrypto.so" 3262183104:2309384 || return 1
    matches "$1/lifecycle.sh" 3292970878:1824 || return 1
    matches "$1/random" 3202544878:23264 || return 1
    matches "$1/run-live.sh" 577963787:12135 || return 1
    return 0
}
new_ok() { shared_ok "$1" && matches "$1/mmi-carplay-live" 4088624190:461524 && matches "$1/checksums.txt" 1258426367:214; }
old_ok() { shared_ok "$1" && matches "$1/mmi-carplay-live" 3719422180:465108 && matches "$1/checksums.txt" 2060130474:214; }
clean_dir "$SD/joint-diag" && clean_dir "$SRC" || r11_fail bad_payload 69
if [ "$ACTION" = restore ]; then
    matches "$SRC/lifecycle.sh" 3292970878:1824 || r11_fail bad_helper 69
else
    new_ok "$SRC" || r11_fail bad_payload 69
    if [ "$ACTION" != install ]; then
        matches "$SD/R9DSP.MP4" 2212021868:552097 || r11_fail bad_clip 69
    fi
fi
if [ "$ACTION" = check ]; then
    "$SRC/mmi-carplay-live" --check-platform || r11_fail platform_check 65
    echo "r11_check=ok"
    exit 0
fi
if [ "$ACTION" = trial ]; then
    if noentry "$LOG"; then mkdir "$LOG" || r11_fail no_log_space 68; fi
    clean_dir "$LOG" || r11_fail bad_log_path 68
    exec "$RUNTIME" "$SRC/run-live.sh" --receiver "$SRC" "$PROVISIONED/identity" "$PROVISIONED/phone.plist" "$LOG" --attached
    exit 69
fi
# Only this project's already-installed menu is supported.
clean_dir "${APP%/*}" && clean_dir "$APP" || r11_fail menu_missing 71
# Only the verified pair-rx15a installation is eligible. No icon or menu writes.
matches "$APP/launch.sh" 3175504159:260 &&
    matches "$APP/menu-overlay.jar" 369140356:41762 &&
    matches "$APP/menu-overlay.before-icon-r11.jar" 3442514437:19133 &&
    matches "$APP/carplay-icon-v1.png" 532695309:1299 || r11_fail menu_mismatch 71
r11_flush() {
    matches "$LIVE/config-sync" 2508607911:7805 && "$LIVE/config-sync" --sync
}
[ ! -L "$APP/enabled" ] && [ -f "$APP/enabled" ] && [ "$(cat "$APP/enabled")" = r7d ] || r11_fail menu_inactive 71
[ -w "$APP" ] || r11_fail application_read_only 72
. "$SRC/lifecycle.sh" || r11_fail invalid_helper 69
if ! mkdir "$LOCK" 2>/dev/null; then
    clean_dir "$LOCK" || r11_fail lock_creation_failed 67
    r11_fail receiver_busy_or_unknown_owner 67
fi
if ! echo "$$" > "$LOCK/owner"; then remove_empty_owned_dir "$LOCK"; r11_fail lock_failed 67; fi
# This updater owns two files. No runtime library is copied or removed.
SNAP="$SD/R11-backup-rx15a"
WORK="$APP/receiver.pair-rx15b-delta"
SPACE="$SD/r11-space"
BIN=mmi-carplay-live
SUM=checksums.txt
OB=3719422180:465108
OS=2060130474:214
NB=4088624190:461524
NS=1258426367:214
STAGING=0
IN_FLIGHT=0
CLEARED=0
SKIPPED=0
space_ok() { "$SPACE" "$1"; }
pair_ok() { matches "$1/$BIN" "$2" && matches "$1/$SUM" "$3"; }
# No hidden files, unknown paths, directories or symbolic links in owned slots.
two_only() (
    clean_dir "$1" || exit 1
    set +f
    for file in "$1"/* "$1"/.[!.]* "$1"/..?*; do
        noentry "$file" && continue
        case "${file##*/}" in mmi-carplay-live|checksums.txt) ;; *) exit 1 ;; esac
        [ ! -L "$file" ] && [ -f "$file" ] || exit 1
    done
    exit 0
)
snapshot_ok() { two_only "$SNAP" && pair_ok "$SNAP" "$OB" "$OS"; }
# Remove only complete, version-matched old staged files. A foreign or mixed
# directory is retained in full. Never traverse backups, logs or user data.
cache_file_ok() {
    case "${1##*/}" in
        mmi-carplay-live) matches "$1" "$2" ;;
        checksums.txt) matches "$1" "$3" ;;
        bounded.sh) matches "$1" 774447657:1709 ;;
        config-sync) matches "$1" 2508607911:7805 ;;
        crypto-selftest) matches "$1" 3705516203:14563 ;;
        libmmi-tlscrypto.so) matches "$1" 3262183104:2309384 ;;
        lifecycle.sh) matches "$1" 3292970878:1824 ;;
        random) matches "$1" 3202544878:23264 ;;
        run-live.sh) matches "$1" 577963787:12135 ;;
        *) return 1 ;;
    esac
}
prune_stage() {
    noentry "$1" && return 0
    exact_tree "$1" || { SKIPPED=$((SKIPPED+1)); return 0; }
    for F in $FILES; do
        noentry "$1/$F" && continue
        cache_file_ok "$1/$F" "$2" "$3" || { SKIPPED=$((SKIPPED+1)); return 0; }
    done
    for F in $FILES; do
        noentry "$1/$F" && continue
        cache_file_ok "$1/$F" "$2" "$3" && rm "$1/$F" || return 1
        CLEARED=$((CLEARED+1))
    done
    remove_empty_owned_dir "$1"
}
prune_cached_installs() {
    if two_only "$APP/receiver.pair-rx15-delta"; then
        prune_stage "$APP/receiver.pair-rx15-delta" 1597401767:464980 417906313:214 || return 1
    fi
    prune_stage "$APP/receiver.clean1-staged" 3342078228:514102 357746808:214 || return 1
    prune_stage "$APP/receiver.pair-rx1-staged" 2567425760:517306 3994587392:214 || return 1
    prune_stage "$APP/receiver.pair-rx2-staged" 3058794917:518173 1143661298:214 || return 1
    for F in receiver.clean1-part receiver.pair-rx1-part receiver.pair-rx2-part menu-overlay.icon-v1.part; do
        noentry "$APP/$F" && continue
        if [ -f "$APP/$F" ] && [ ! -L "$APP/$F" ]; then
            rm "$APP/$F" || return 1
            CLEARED=$((CLEARED+1))
        else
            SKIPPED=$((SKIPPED+1))
        fi
    done
    echo "r11_cache=checked removed_files=$CLEARED preserved_unknown=$SKIPPED"
    return 0
}
clear_work() {
    noentry "$WORK" && return 0
    two_only "$WORK" || return 1
    # These two scratch paths are used exclusively for interrupted copies.
    for W in "$WORK/$BIN" "$WORK/$SUM"; do
        noentry "$W" && continue
        [ -f "$W" ] && [ ! -L "$W" ] && rm "$W" || return 1
    done
    remove_empty_owned_dir "$WORK"
}
copy_verified() {
    noentry "$2" && matches "$1" "$3" && cp "$1" "$2" &&
        chmod "$4" "$2" && matches "$2" "$3"
}
known_live_parts() {
    exact_tree "$LIVE" &&
    { matches "$LIVE/$BIN" "$OB" || matches "$LIVE/$BIN" "$NB"; } &&
    { matches "$LIVE/$SUM" "$OS" || matches "$LIVE/$SUM" "$NS"; }
}
restore_previous() {
    snapshot_ok && known_live_parts && clear_work || return 1
    space_ok restore || return 1
    mkdir "$WORK" || return 1
    STAGING=1
    copy_verified "$SNAP/$BIN" "$WORK/$BIN" "$OB" 755 &&
    copy_verified "$SNAP/$SUM" "$WORK/$SUM" "$OS" 644 &&
    r11_flush && snapshot_ok && known_live_parts && space_ok revert || return 1
    mv -f "$WORK/$BIN" "$LIVE/$BIN" &&
    mv -f "$WORK/$SUM" "$LIVE/$SUM" &&
    old_ok "$LIVE" && snapshot_ok && clear_work && r11_flush
}
release_update() {
    saved=$?
    trap - 0 HUP INT TERM
    if [ "$IN_FLIGHT" = 1 ]; then
        if restore_previous; then STAGING=0; echo r11_recovery=previous_restored; space_ok final || saved=72
        else echo r11_recovery=check_required; saved=74; fi
    fi
    if [ "$STAGING" = 1 ] && [ "$IN_FLIGHT" = 0 ]; then
        if clear_work && r11_flush; then
            echo r11_staging=discarded
            space_ok inspect || saved=72
        else saved=74; fi
    fi
    release_run_lock || saved=75
    exit "$saved"
}
trap 'release_update' 0
trap 'exit 89' HUP INT TERM
echo "r11_mode=delta release=pair-rx15b-d2"
matches "$SPACE" 1874114763:20165 || r11_fail space_helper_changed 69
# Require the original mount, menu, shared runtimes, current version and lock
# before cleaning even a single old staging file.
shared_ok "$LIVE" && known_live_parts || r11_fail unexpected_active 73
snapshot_ok || r11_fail unexpected_backup 73
noentry "$WORK" || two_only "$WORK" || r11_fail unexpected_work 73
space_ok inspect || r11_fail volume_check 72
if ! pair_ok "$LIVE" "$OB" "$OS" && ! pair_ok "$LIVE" "$NB" "$NS"; then
    # The two VFS renames are individually atomic. A reboot between them is
    # recognized only by the exact split versions and a complete prior copy.
    snapshot_ok || r11_fail no_recovery_copy 73
    clear_work && space_ok restore || r11_fail recovery_space 72
    restore_previous || r11_fail recovery_failed 74
    STAGING=0
    echo r11_recovery=interrupted_pair_restored
fi
if [ "$ACTION" = restore ]; then
    if old_ok "$LIVE"; then echo r11_restore=already_previous; exit 0; fi
    new_ok "$LIVE" && snapshot_ok || r11_fail no_verified_backup 73
    clear_work && space_ok restore || r11_fail restore_space 72
    IN_FLIGHT=1
    restore_previous || r11_fail restore_failed 74
    IN_FLIGHT=0
    STAGING=0
    space_ok final || r11_fail restored_space_low 72
    echo r11_restore=previous_restored
    exit 0
fi
if new_ok "$LIVE"; then
    snapshot_ok || r11_fail missing_backup 73
    clear_work && prune_cached_installs && r11_flush || r11_fail current_cleanup 74
    space_ok final || echo r11_warning=low_after_install
    echo "r11_install=already_current"
    exit 0
fi
old_ok "$LIVE" || r11_fail previous_invalid 73
clear_work && prune_cached_installs && r11_flush || r11_fail cache_cleanup 74
# The card contains a separately verified pair-rx15a fallback. Never write to it.
space_ok install || r11_fail storage_check 72
mkdir "$WORK" || r11_fail cannot_stage 72
STAGING=1
snapshot_ok && r11_flush || r11_fail backup_failed 74
space_ok stage || r11_fail stage_space 72
copy_verified "$SRC/$BIN" "$WORK/$BIN" "$NB" 755 &&
copy_verified "$SRC/$SUM" "$WORK/$SUM" "$NS" 644 || r11_fail delta_copy 74
"$WORK/$BIN" --check-platform || r11_fail target_runtime 65
r11_flush && snapshot_ok && old_ok "$LIVE" && pair_ok "$WORK" "$NB" "$NS" || r11_fail precommit 74
space_ok commit || r11_fail reserve_low 72
IN_FLIGHT=1
mv -f "$WORK/$BIN" "$LIVE/$BIN" || r11_fail activate_binary 74
mv -f "$WORK/$SUM" "$LIVE/$SUM" || r11_fail activate_list 74
new_ok "$LIVE" && snapshot_ok && clear_work && r11_flush || r11_fail verify_activation 74
IN_FLIGHT=0
STAGING=0
# At this point the replacement has been validated. Never start another
# copy on a full volume. Report a verified installation separately.
space_ok final || r11_fail verified_but_free_space_low 72
echo "r11_delta=verified updated_files=2 shared_files=7 backup_files=2"
echo "r11_install=receiver_updated build=pair-rx15b backup=SD/R11-backup-rx15a carplay_session=unverified"
exit 0
