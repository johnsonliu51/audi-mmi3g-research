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
echo "phase=begin release=r11-clean1 attempt=$n" > "$STATUS" || exit 73
echo "r11_begin=$n" >> "$SD/R11-RESULT.txt" || exit 73
finish_job() {
  echo "phase=finished release=r11-clean1 exit=$1 result=$2" >> "$STATUS" || exit 73
  echo "attempt=$n result=$2 exit=$1" >> "$SD/R11-RESULT.txt" || exit 73
  sync
  exit "$1"
}
[ -f "$SD/R11.sh" ] && [ ! -L "$SD/R11.sh" ] || finish_job 69 missing_update
checksum=$(cksum "$SD/R11.sh") || finish_job 69 update_unreadable
set -- $checksum
[ "$1:$2" = "3090048023:7292" ] || finish_job 69 update_changed
"$KSH" "$SD/R11.sh" install >> "$STATUS" 2>&1
rc=$?
if [ "$rc" != 0 ]; then finish_job "$rc" install_stopped; fi
if grep '^r11_install=receiver_updated ' "$STATUS" >/dev/null; then
    finish_job 0 receiver_updated
fi
if grep '^r11_install=already_current$' "$STATUS" >/dev/null; then
    finish_job 0 already_current
fi
finish_job 75 no_install_receipt
