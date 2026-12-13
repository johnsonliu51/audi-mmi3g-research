# K0742 has rm but no rmdir command. These directories are created by this
# launcher under /fs/tmpfs. Only remove a verified empty directory.
remove_empty_owned_dir() (
 D_PATH=$1
 [ -d "$D_PATH" ] && [ ! -L "$D_PATH" ] || exit 1
 if command -v rmdir >/dev/null 2>&1; then rmdir "$D_PATH"; exit $?; fi
 set +f
 for D_ITEM in "$D_PATH"/* "$D_PATH"/.[!.]* "$D_PATH"/..?*; do
  if [ -e "$D_ITEM" ] || [ -L "$D_ITEM" ]; then exit 1; fi
 done
 rm -r "$D_PATH"
)
release_run_lock() {
 L_OWNER=
 [ -f "$LOCK/owner" ] && IFS= read -r L_OWNER < "$LOCK/owner" && [ "$L_OWNER" = "$$" ] || return 1
 rm "$LOCK/owner" && remove_empty_owned_dir "$LOCK"
}
# Exact argv matching; paths passed to the launcher cannot contain whitespace.
owned_pid() {
 P_FILE=$1; shift; P_WANT="$*"; P_COUNT=0; P_FOUND=
 while IFS= read -r P_LINE; do
  set -- $P_LINE
  [ "$#" -ge 3 ] || continue
  case "$1" in ''|*[!0-9]*) continue ;; esac
  P_ID=$1; shift 2
  if [ "$*" = "$P_WANT" ]; then P_COUNT=$((P_COUNT+1)); P_FOUND=$P_ID; fi
 done < "$P_FILE"
 [ "$P_COUNT" = 1 ]
}
payload_check() {
 C_COUNT=0; C_SEEN=' '
 [ -s "$BASE/checksums.txt" ] && [ ! -L "$BASE/checksums.txt" ] || return 1
 while read -r C_CRC C_BYTES C_NAME; do
  case "$C_NAME" in mmi-carplay-live|libmmi-tlscrypto.so|random|crypto-selftest|config-sync|lifecycle.sh|bounded.sh) ;; *) return 1 ;; esac
  [ -f "$BASE/$C_NAME" ] && [ ! -L "$BASE/$C_NAME" ] || return 1
  case "$C_SEEN" in *" $C_NAME "*) return 1 ;; esac
  C_SEEN="$C_SEEN$C_NAME "; C_COUNT=$((C_COUNT+1))
  C_RESULT=$(cksum "$BASE/$C_NAME") || return 1
  set -- $C_RESULT
  [ "$#" -ge 2 ] || return 1
  [ "$1:$2" = "$C_CRC:$C_BYTES" ] || return 1
 done < "$BASE/checksums.txt"
 [ "$C_COUNT" = 7 ]
}
pick_manager() {
 owned_pid "$1" /usr/bin/layermanagerV2 -c /etc/layermanagerV2_nvidia.cfg || return 1
 MANAGER=$P_FOUND
}
