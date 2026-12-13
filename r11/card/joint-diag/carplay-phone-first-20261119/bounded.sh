# Each command gets an owned watchdog. Waiting on a background timer lets the
# watchdog handle cancellation without waiting for a foreground sleep to end.
bounded() {
 B_NAME=$1; B_LIMIT=$2; shift 2
 case "$B_NAME" in ''|*[!a-zA-Z0-9_-]*) return 125 ;; esac
 # Every invocation needs fresh markers, including repeated names in one pass.
 rm -f "$OUT/$B_NAME.done" "$OUT/$B_NAME.timeout" || return 125
 B_STARTED=${SECONDS:-unknown}
 echo "command_begin=$B_NAME elapsed_s=$B_STARTED limit_s=$B_LIMIT" >> "$STATUS"
 if ! command -v "$1" >/dev/null 2>&1; then
  echo "command=$1 unavailable" > "$OUT/$B_NAME.txt"
  echo "$B_NAME exit=127" >> "$OUT/commands.txt"
  echo "command_end=$B_NAME exit=127 elapsed_s=${SECONDS:-unknown}" >> "$STATUS"
  return 127
 fi
 # Avoid an extra function/subshell between the tracked PID and private query.
 if [ "$1" = private_command ]; then
  shift
  ( SOCK=/mmi-diag42; export SOCK; exec "$@" ) > "$OUT/$B_NAME.txt" 2>&1 &
 else
  "$@" > "$OUT/$B_NAME.txt" 2>&1 &
 fi
 B_PID=$!
 (
  G_SLEEP=
  trap '[ -z "$G_SLEEP" ] || kill -TERM "$G_SLEEP" 2>/dev/null; exit 0' TERM HUP INT
  sleep "$B_LIMIT" & G_SLEEP=$!
  wait "$G_SLEEP"; G_SLEEP=
  [ ! -f "$OUT/$B_NAME.done" ] || exit 0
  echo 'timed_out=1' > "$OUT/$B_NAME.timeout"
  kill -TERM "$B_PID" 2>/dev/null
  sleep 2 & G_SLEEP=$!
  wait "$G_SLEEP"; G_SLEEP=
  [ ! -f "$OUT/$B_NAME.done" ] || exit 0
  kill -KILL "$B_PID" 2>/dev/null
 ) &
 B_GUARD=$!
 wait "$B_PID"; B_RC=$?
 echo "$B_RC" > "$OUT/$B_NAME.done"
 kill -TERM "$B_GUARD" 2>/dev/null
 wait "$B_GUARD" 2>/dev/null
 echo "$B_NAME exit=$B_RC" >> "$OUT/commands.txt"
 echo "command_end=$B_NAME exit=$B_RC elapsed_s=${SECONDS:-unknown}" >> "$STATUS"
 return "$B_RC"
}
