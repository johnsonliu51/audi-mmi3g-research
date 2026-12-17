#!/bin/ksh
# R11 update job for the owner's existing joint diagnostics application.
# No menu startup changes, no new boot loader and no phone or network operations.
set -f
umask 077
SD=$1
case "$SD" in /mnt/sdcard10t12|/mnt/sdcard20t12|/mnt/sdcard10t11|/mnt/sdcard20t11) ;; *) exit 64 ;; esac
KSH=/bin/ksh
# END JOB PLATFORM
ROOT="$SD/joint-diag"
[ -d "$ROOT" ] && [ ! -L "$ROOT" ] || exit 65
if [ ! -d "$ROOT/logs" ]; then mkdir "$ROOT/logs" || exit 73; fi
[ ! -L "$ROOT/logs" ] || exit 73
n=0
while [ -d "$ROOT/logs/r11-$n" ]; do n=$((n+1)); [ "$n" -le 999 ] || exit 73; done
DIR="$ROOT/logs/r11-$n"
mkdir "$DIR" || exit 73
STATUS="$DIR/update.txt"
echo "phase=begin release=r11-pair-rx15b installer=pair-rx15b-d2 attempt=$n" > "$STATUS" || exit 73
echo "r11_begin=$n" >> "$SD/R11-RESULT.txt" || exit 73
finish_job() {
  echo "phase=finished release=r11-pair-rx15b exit=$1 result=$2" >> "$STATUS" || exit 73
  echo "attempt=$n result=$2 exit=$1 build=pair-rx15b" >> "$SD/R11-RESULT.txt" || exit 73
  HELPER="$ROOT/carplay-phone-first-20261119/config-sync"
  if [ -f "$HELPER" ] && [ ! -L "$HELPER" ]; then
    C=$(cksum "$HELPER") && (
      set -- $C
      [ "$1:$2" = 2508607911:7805 ] && "$HELPER" --sync
    ) >/dev/null 2>&1
  fi
  exit "$1"
}
[ -f "$SD/R11.sh" ] && [ ! -L "$SD/R11.sh" ] || finish_job 69 missing_update
checksum=$(cksum "$SD/R11.sh") || finish_job 69 update_unreadable
set -- $checksum
[ "$1:$2" = "3515831440:11862" ] || finish_job 69 update_changed
"$KSH" "$SD/R11.sh" install >> "$STATUS" 2>&1
rc=$?
if [ "$rc" != 0 ]; then finish_job "$rc" install_stopped; fi
if grep '^r11_install=receiver_updated ' "$STATUS" >/dev/null; then
    finish_job 0 receiver_updated
fi
if grep '^r11_install=already_current$' "$STATUS" >/dev/null; then
    # On subsequent insertions keep the card's existing log-export behavior.
    (
    set +f
case "$SD" in /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;; *) exit 64 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || exit 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || exit 65
ROOT="$SD/joint-diag"
[ -d "$ROOT" ] && [ ! -L "$ROOT" ] || exit 65
N=0
while [ -e "$ROOT/carplay-log-export-$N" ] || [ -L "$ROOT/carplay-log-export-$N" ]; do
    N=$((N+1))
    [ "$N" -le 999 ] || exit 73
done
OUT="$ROOT/carplay-log-export-$N"
mkdir "$OUT" || exit 73
REPORT="$OUT/summary.txt"
echo 'log_export=begin read_only_vehicle=1' > "$REPORT" || exit 73
COUNT=0
COPIED=0
FAILED=0
CHANGED=0
for PARENT in /fs/tmpfs "$ROOT/logs"; do
    [ -d "$PARENT" ] && [ ! -L "$PARENT" ] || continue
    for SRC in "$PARENT"/carplay-live-*; do
        [ -d "$SRC" ] && [ ! -L "$SRC" ] || continue
        COUNT=$((COUNT+1))
        D="$OUT/session-$COUNT"
        mkdir "$D" || exit 73
        echo "session=$COUNT source=$SRC" >> "$REPORT"
        for NAME in status.txt phone-session.txt sync.txt; do
            F="$SRC/$NAME"
            [ -f "$F" ] && [ ! -L "$F" ] || continue
            if cp "$F" "$D/$NAME"; then
                COPIED=$((COPIED+1))
                A=$(cksum < "$F" 2>/dev/null)
                B=$(cksum < "$D/$NAME" 2>/dev/null)
                if [ -n "$A" ] && [ "$A" = "$B" ]; then
                    echo "session=$COUNT file=$NAME copied=verified" >> "$REPORT"
                else
                    CHANGED=$((CHANGED+1))
                    echo "session=$COUNT file=$NAME copied=source_changed_or_unverified" >> "$REPORT"
                fi
            else
                FAILED=$((FAILED+1))
                echo "session=$COUNT file=$NAME copied=failed" >> "$REPORT"
            fi
        done
    done
done
if [ "$COPIED" -eq 0 ]; then RESULT=no_logs_found
elif [ "$FAILED" -ne 0 ]; then RESULT=partial
else RESULT=complete
fi
echo "log_export=$RESULT sessions=$COUNT files=$COPIED failed=$FAILED changed=$CHANGED" >> "$REPORT"
HELPER="$ROOT/carplay-phone-first-20261119/config-sync"
if [ -f "$HELPER" ] && [ ! -L "$HELPER" ]; then
    set -- $(cksum "$HELPER")
    if [ "$1:$2" = 2508607911:7805 ]; then
        "$HELPER" --sync >> "$REPORT" 2>&1
    fi
fi
[ "$FAILED" -eq 0 ] || exit 74
exit 0

    ) >> "$STATUS" 2>&1
    export_rc=$?
    echo "r11_export_exit=$export_rc" >> "$STATUS"
    finish_job 0 already_current
fi
finish_job 75 no_install_receipt
