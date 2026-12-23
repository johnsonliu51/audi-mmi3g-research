#!/bin/ksh
# RX36 survey only. No installer, phone access, or firmware changes.
set -f
umask 077
SD=$1
case "$SD" in /mnt/sdcard10t12|/mnt/sdcard20t12|/mnt/sdcard10t11|/mnt/sdcard20t11) ;; *) exit 64 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || exit 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || exit 65
[ ! -e /fs/tmpfs/mmi-carplay-live.lock ] || exit 75
# END PLATFORM
P="$SD/R36USB"
LOG="$SD/R36USB.TXT"
[ ! -L "$LOG" ] && [ ! -e "$LOG" ] || exit 73
set -C
exec >"$LOG" || exit 73
echo "rx36_survey=begin"
[ -f "$P" ] && [ ! -L "$P" ] || { echo "survey=missing";exit 69; }
set -- $(cksum "$P")
[ "$1:$2" = 2432265832:4796 ] || { echo "survey=changed";exit 69; }
"$P"
rc=$?
echo "rx36_survey_exit=$rc"
exit "$rc"
