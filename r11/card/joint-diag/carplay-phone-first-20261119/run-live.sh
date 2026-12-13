#!/bin/ksh
# Bounded local trial. No boot-hook writes and no stock process termination.
set -f
umask 077
MODE=$1; BASE=$2; ATTACHED=0
case "$MODE" in
 --phone-first)
  [ "$#" = 3 ] || exit 64
  LOG_PARENT=$3; ATTACHED=1
  set -- "$BASE" "$LOG_PARENT" ;;
 --receiver|--run|--pair-and-run)
  if [ "$#" = 6 ] && [ "$6" = --attached ]; then ATTACHED=1; elif [ "$#" != 5 ]; then exit 64; fi
  IDENTITY=$3; PAIR=$4; LOG_PARENT=$5
  set -- "$BASE" "$IDENTITY" "$PAIR" "$LOG_PARENT" ;;
 *) exit 64 ;;
esac
for P in "$@"; do
 case "$P" in /*) ;; *) exit 64 ;; esac
 case "$P" in *[!a-zA-Z0-9_./-]*|*/../*|*/./*) exit 64 ;; esac
done
case "$LOG_PARENT" in /fs/tmpfs|/mnt/sdcard10t12/joint-diag/logs|/mnt/sdcard20t12/joint-diag/logs|/mnt/sdcard10t11/joint-diag/logs|/mnt/sdcard20t11/joint-diag/logs) ;; *) exit 64 ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || exit 65
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || exit 65
[ -d "$LOG_PARENT" ] || exit 66
if [ "$MODE" = --run ] || [ "$MODE" = --pair-and-run ]; then
 [ -d "$IDENTITY" ] && [ -f "$PAIR" ] && [ ! -L "$PAIR" ] || exit 66
fi
for TOOL in cksum cp chmod pidin grep sleep; do command -v "$TOOL" >/dev/null 2>&1 || exit 69; done
LOCK=/fs/tmpfs/mmi-carplay-live.lock
. "$BASE/lifecycle.sh" || exit 69
# Local candidate for the two startup lock lines in R9 hw1.
# Use the same atomic mkdir as the resident menu. Never remove a foreign lock.
r9_start_lock() {
 R9_WAITED=0
 R9_LAST=
 while :; do
  if mkdir "$LOCK" 2>/dev/null; then
   if ! echo "$$" > "$LOCK/owner"; then
    echo "r9_lock=owner_write_failed waited_s=$R9_WAITED"
    return 67
   fi
   echo "r9_lock=acquired waited_s=$R9_WAITED"
   return 0
  fi
  if [ -L "$LOCK" ] || [ ! -d "$LOCK" ]; then
   echo "r9_lock=mkdir_failed waited_s=$R9_WAITED"
   return 67
  fi
  R9_PID=
  if [ ! -L "$LOCK/owner" ] && [ -f "$LOCK/owner" ]; then
   IFS= read -r R9_PID < "$LOCK/owner" || R9_PID=
  fi
  case "$R9_PID" in
   '') R9_STATE=no_owner ;;
   0|*[!0-9]*) R9_STATE=invalid_owner ;;
   *)
    if [ -d "/proc/$R9_PID" ]; then
     R9_STATE=owner_present
     if [ -d "/fs/tmpfs/carplay-live-$R9_PID" ]; then
      R9_STATE=ram_launcher_likely
     fi
    else
     R9_STATE=owner_not_visible
    fi ;;
  esac
  if [ "$R9_LAST" != "$R9_STATE" ]; then
   echo "r9_lock=busy state=$R9_STATE waited_s=$R9_WAITED"
   R9_LAST=$R9_STATE
  fi
  if [ "$R9_WAITED" -ge 120 ]; then
   echo "r9_lock=timeout state=$R9_STATE waited_s=$R9_WAITED"
   return 67
  fi
  sleep 2 || return 67
  R9_WAITED=$((R9_WAITED+2))
 done
}
r9_start_lock || exit 67

PAYLOAD='mmi-carplay-live libmmi-tlscrypto.so random crypto-selftest config-sync lifecycle.sh bounded.sh'
[ "$MODE" != --phone-first ] || PAYLOAD='mmi-carplay-live config-sync bounded.sh'
RAM_CREATED=0
cleanup_ram() {
 [ "$RAM_CREATED" = 1 ] || return 0
 rm -f "$RAM/identity.pk8" "$RAM/certificate.p7b" || return 1
 for F in $PAYLOAD; do rm -f "$RAM/$F" || return 1; done
 remove_empty_owned_dir "$RAM"
}
early_failure() { R_CODE=$1; cleanup_ram; release_run_lock; exit "$R_CODE"; }
RAM="/fs/tmpfs/mmi-carplay-live-$$"
OUT="$LOG_PARENT/carplay-live-$$"
INDEX=0
while [ -e "$OUT" ]; do INDEX=$((INDEX+1)); OUT="$LOG_PARENT/carplay-live-$$-$INDEX"; done
mkdir "$RAM" || early_failure 68
RAM_CREATED=1
mkdir "$OUT" || early_failure 68
echo "carplay_run=$OUT"
STATUS="$OUT/status.txt"; OWN_RANDOM=; RANDOM_LAUNCHED=0; CHILD_STARTED=0
echo 'phase=preflight real_carplay=unverified' > "$STATUS"
payload_check || { echo 'phase=payload_mismatch' >> "$STATUS"; early_failure 69; }
for F in $PAYLOAD; do
 cp "$BASE/$F" "$RAM/$F" || early_failure 70
 C_RESULT=$(cksum "$BASE/$F") || early_failure 70
 set -- $C_RESULT; [ "$#" -ge 2 ] || early_failure 70; A="$1:$2"
 C_RESULT=$(cksum "$RAM/$F") || early_failure 70
 set -- $C_RESULT; [ "$#" -ge 2 ] && [ "$A" = "$1:$2" ] || early_failure 70
 chmod 700 "$RAM/$F" || early_failure 70
done
. "$RAM/bounded.sh"
owned_session() {
 if [ "$MODE" = --phone-first ]; then owned_pid "$1" "$RAM/mmi-carplay-live" "$MODE"
 else owned_pid "$1" "$RAM/mmi-carplay-live" "$MODE" "$IDENTITY" "$PAIR" "$RAM/libmmi-tlscrypto.so" "$MANAGER"; fi
}
finish() {
 RESULT=$1; trap '' HUP INT TERM
 rm -f "$RAM/identity.pk8" "$RAM/certificate.p7b" || RESULT=93
 if [ "$RANDOM_LAUNCHED" = 1 ] && [ -z "$OWN_RANDOM" ]; then
  echo 'cleanup=unverified_random_owner lock_retained=1' >> "$STATUS"; RESULT=91
 fi
 # Never stop a process based solely on an old launcher PID.
 if [ "$CHILD_STARTED" = 1 ]; then
  if ! bounded cleanup-processes 6 pidin -faNA; then RESULT=90
  elif owned_session "$OUT/cleanup-processes.txt"; then
   kill -TERM "$P_FOUND"; sleep 2
   bounded cleanup-recheck 6 pidin -faNA || RESULT=90
   owned_session "$OUT/cleanup-recheck.txt"
   [ "$P_COUNT" = 0 ] || RESULT=90
  elif [ "$P_COUNT" != 0 ]; then RESULT=90
  fi
 fi
 if [ -n "$OWN_RANDOM" ] && [ "$RESULT" != 90 ]; then
  if bounded entropy-processes 6 pidin -faNA && owned_pid "$OUT/entropy-processes.txt" "$RAM/random" -p -t && [ "$P_FOUND" = "$OWN_RANDOM" ]; then
   kill -TERM "$OWN_RANDOM" || RESULT=91
   sleep 2
   bounded entropy-after 6 pidin -faNA || RESULT=91
   owned_pid "$OUT/entropy-after.txt" "$RAM/random" -p -t
   [ "$P_COUNT" = 0 ] || RESULT=91
  else RESULT=91
  fi
 fi
 if [ "$MODE" = --phone-first ]; then TAG=purpose=phone_transport; else TAG=visual_confirmation=required; fi
 echo "phase=finished exit=$RESULT $TAG" >> "$STATUS"
 "$RAM/config-sync" --sync >> "$OUT/sync.txt" 2>&1 || RESULT=92
 if [ "$RESULT" = 92 ]; then
  echo 'log_sync_failed=1' >> "$STATUS"
  echo "phase=finished exit=92 $TAG" >> "$STATUS"
 fi
 case "$RESULT" in 90|91|92) ;; *)
  cleanup_ram && release_run_lock || {
   RESULT=93
   echo "phase=finished exit=93 $TAG" >> "$STATUS"
   "$BASE/config-sync" --sync >> "$OUT/sync.txt" 2>&1
  } ;;
 esac
 exit "$RESULT"
}
trap 'finish 89' HUP INT TERM
prepare_entropy() {
 if [ ! -e /dev/random ] && [ ! -L /dev/random ] && [ ! -e /dev/urandom ] && [ ! -L /dev/urandom ]; then
  "$RAM/random" -p -t > "$OUT/random.txt" 2>&1 &
  RANDOM_LAUNCHED=1
  sleep 3
  bounded random-processes 6 pidin -faNA || return 1
  owned_pid "$OUT/random-processes.txt" "$RAM/random" -p -t || return 1
  OWN_RANDOM=$P_FOUND
 elif [ ! -e /dev/random ] || [ ! -e /dev/urandom ]; then return 1
 fi
 return 0
}
if [ "$MODE" = --receiver ]; then
# K0742 playback trial, runs before the phone owns the display.
# Only a live row matching this card can supply an MME media-store ID.
r9_oem_video() (
    AV_ROOT=${BASE%/joint-diag/carplay-phone-first-20261119}
    case "$AV_ROOT" in
        /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;;
        *) echo 'oem_trial=invalid_mount'; return 1 ;;
    esac
    if ! command -v mmecli >/dev/null 2>&1; then
        echo 'oem_trial=mmecli_unavailable'
        return 1
    fi
    set -- $(cksum "$AV_ROOT/R9DSP.MP4")
    if [ "$1:$2" != "2212021868:552097" ]; then
        echo 'oem_trial=sample_invalid'
        return 1
    fi
    AV_QUERY="$OUT/av-store.query"
    # K0742 removes inner quotes. Return numeric delimiters and match the exact mount here.
    AV_SQL="SELECT 97031||mountpath||97032||msid||97033 FROM mediastores WHERE available=1"
    echo ".qdb \"$AV_SQL\"" > "$AV_QUERY" || return 1
    bounded av-store 5 /bin/ksh -c 'exec mmecli -s < "$1"' av "$AV_QUERY" || return 1
    AV_ID=
    while IFS= read -r AV_LINE; do
        case "$AV_LINE" in
            *"97031${AV_ROOT}97032"*97033*) AV_VALUE=${AV_LINE#*"97031${AV_ROOT}97032"} ;;
            *"97031${AV_ROOT}/97032"*97033*) AV_VALUE=${AV_LINE#*"97031${AV_ROOT}/97032"} ;;
            *) continue ;;
        esac
        AV_VALUE=${AV_VALUE%97033*}
        case "$AV_VALUE" in ''|*[!0-9]*) echo 'oem_trial=invalid_store'; return 1 ;; esac
        if [ -n "$AV_ID" ] && [ "$AV_ID" != "$AV_VALUE" ]; then
            echo 'oem_trial=ambiguous_store'
            return 1
        fi
        AV_ID=$AV_VALUE
    done < "$OUT/av-store.txt"
    if [ -z "$AV_ID" ]; then echo 'oem_trial=no_matching_store'; return 1; fi
    echo "oem_trial=local_mp4 msid=$AV_ID size=720x432"
    AV_FILE="$OUT/av-video.query"
    {
        echo "play_file $AV_ID R9DSP.MP4"
        echo '.delay 1100'
        echo 'isplayingvideo'
        echo 'video_get_info'
        echo 'video_get_status'
    } > "$AV_FILE" || return 1
    bounded av-before 3 /bin/ksh -c 'sloginfo | grep -iE "h264|dm642|H.264|DspDec|NvmVideo|io-media-nvidia" | tail -60'
    bounded av-video 7 /bin/ksh -c 'exec mmecli -s < "$1"' av "$AV_FILE"
    AV_RESULT=$?
    echo "oem_mmecli_exit=$AV_RESULT backend=requires_log_review"
    sleep 5
    bounded av-after 3 /bin/ksh -c 'sloginfo | grep -iE "h264|dm642|H.264|DspDec|NvmVideo|io-media-nvidia" | tail -60'
    return "$AV_RESULT"
)
case "$BASE" in
 /mnt/sdcard*/joint-diag/carplay-phone-first-20261119)
bounded av-speaker 9 "$RAM/mmi-carplay-live" --speaker-check
echo "speaker_check_exit=$?" >> "$STATUS"
r9_oem_video >> "$OUT/av-trial.txt" 2>&1
echo "oem_trial_exit=$?" >> "$STATUS"

 ;;
 *) echo "r11_diagnostics=skipped_resident" >> "$STATUS" ;;
esac
 # Manual parked panel calibration. The phone-only trial never opens ch8.
 if [ -f "$BASE/panel-sample.enabled" ]; then
  bounded panel-sample 15 "$RAM/mmi-carplay-live" --panel-sample
  echo "panel_sample_exit=$?" >> "$STATUS"
 fi
 MANAGER=0
 if bounded current-processes 6 pidin -faNA && pick_manager "$OUT/current-processes.txt"; then :
 else MANAGER=0; echo 'display_manager=unavailable' >> "$STATUS"; fi
 MMI_R8_PAIR=0
 if [ -f "$IDENTITY/identity.pk8" ] && [ -f "$IDENTITY/certificate.p7b" ] && [ ! -L "$IDENTITY" ]; then
  echo 'identity_source=provisioned' >> "$STATUS"
  if prepare_entropy; then MMI_R8_PAIR=1; else echo 'entropy_service=unavailable' >> "$STATUS"; fi
 else
  echo 'identity_source=not_provisioned' >> "$STATUS"
 fi
 export MMI_R8_PAIR
 LD_LIBRARY_PATH="$RAM"; export LD_LIBRARY_PATH
 echo 'phase=receiver_started phone_already_attached=1' >> "$STATUS"
 CHILD_STARTED=1
 "$RAM/mmi-carplay-live" "$MODE" "$IDENTITY" "$PAIR" "$RAM/libmmi-tlscrypto.so" "$MANAGER" > "$OUT/phone-session.txt" 2>&1 &
 RECEIVER_PID=$!
 wait "$RECEIVER_PID"; RESULT=$?
 if [ "$RESULT" = 0 ]; then
  grep -q '^receiver_first_frame=1$' "$OUT/phone-session.txt" &&
   grep -q '^display_frame_visible=1 source=decoder$' "$OUT/phone-session.txt" &&
   grep -E '^session_exit=0 decoded_phone_frames=[1-9][0-9]* display_cleanup=0 ' "$OUT/phone-session.txt" >/dev/null || RESULT=76
 fi
 echo "receiver_process_exit=$RESULT" >> "$STATUS"
 "$RAM/config-sync" --sync >> "$OUT/sync.txt" 2>&1 || echo "early_sync=failed" >> "$STATUS"
 finish "$RESULT"
fi
if [ "$MODE" = --phone-first ]; then
 echo 'phase=phone_attached purpose=phone_transport' >> "$STATUS"
 CHILD_STARTED=1
 bounded phone-session 150 "$RAM/mmi-carplay-live" "$MODE"
 RESULT=$?
 if [ "$RESULT" = 0 ]; then
  grep '^PHONE_FIRST_RESULT mode_exit=0 ipv6_exit=0 lockdown_exit=0 restore_exit=0 real_phone_frames=0$' "$OUT/phone-session.txt" >/dev/null &&
   grep '^LOCKDOWN_PUBLIC_REPLY key=ProductType value=iPhone' "$OUT/phone-session.txt" >/dev/null || RESULT=76
 fi
 finish "$RESULT"
fi
bounded initial-processes 6 pidin -faNA || finish 71
pick_manager "$OUT/initial-processes.txt" || finish 72
prepare_entropy || finish 73
LD_LIBRARY_PATH="$RAM"; export LD_LIBRARY_PATH
bounded native-crypto 35 "$RAM/crypto-selftest" || finish 74
if [ "$ATTACHED" = 1 ]; then
 echo 'phase=armed swap_window_seconds=0 phone_already_attached=1' >> "$STATUS"
else echo 'phase=armed swap_window_seconds=60 keep_phone_unlocked=1' >> "$STATUS"; fi
"$RAM/config-sync" --sync || finish 75
[ "$ATTACHED" = 1 ] || sleep 60
bounded current-processes 6 pidin -faNA || finish 71
pick_manager "$OUT/current-processes.txt" || finish 72
CHILD_STARTED=1
bounded phone-session 160 "$RAM/mmi-carplay-live" "$MODE" "$IDENTITY" "$PAIR" "$RAM/libmmi-tlscrypto.so" "$MANAGER"
RESULT=$?
# Exit zero alone is insufficient; require decoded frames and confirmed cleanup.
if [ "$RESULT" = 0 ]; then
 grep -E '^session_exit=0 decoded_phone_frames=[1-9][0-9]* display_cleanup=0 ' "$OUT/phone-session.txt" >/dev/null || RESULT=76
fi
finish "$RESULT"
