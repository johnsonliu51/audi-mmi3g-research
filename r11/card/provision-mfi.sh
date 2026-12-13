#!/bin/ksh
# Import separately authorized local accessory credentials; never replace an identity.
set -f
umask 077
fail() { echo "mfi_import=$1"; exit 76; }
[ "$#" = 1 ] || fail invalid_arguments
SD=$1
case "$SD" in /mnt/sdcard10t11|/mnt/sdcard10t12|/mnt/sdcard20t11|/mnt/sdcard20t12) ;; *) fail invalid_sd ;; esac
[ "$(uname -s)" = QNX ] && [ "$(uname -m)" = HB_SH7785 ] || fail platform
[ "$(cat /dev/shmem/sw_trainname.txt)" = HN+_CN_AU3G_K0742 ] || fail firmware
SRC="$SD/mfi"
PERSIST=/mnt/efs-persist
ROOT="$PERSIST/mmi-carplay-lab"
BASE="$ROOT/provisioned"
DEST="$BASE/identity"
clean_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }
clean_file() { [ -f "$1" ] && [ ! -L "$1" ] && [ -s "$1" ]; }
noentry() { [ ! -e "$1" ] && [ ! -L "$1" ]; }
same_file() (
    clean_file "$1" && clean_file "$2" || exit 1
    second=$2
    a=$(cksum "$1") || exit 1
    set -- $a
    want="$1:$2"
    a=$(cksum "$second") || exit 1
    set -- $a
    [ "$1:$2" = "$want" ]
)
clean_dir "$SRC" || fail source_missing
for f in identity.pk8 certificate.p7b; do
    clean_file "$SRC/$f" || fail source_invalid
done
[ -d /HBpersistence ] || fail persistence_missing
[ "$(cd /HBpersistence && pwd -P)" = "$PERSIST" ] || fail persistence_path_changed
clean_dir "$PERSIST" && clean_dir "$ROOT" || fail project_missing
[ -w "$ROOT" ] || fail project_read_only
echo "mfi_persistence=$PERSIST"
if noentry "$BASE"; then mkdir "$BASE" || fail create_base; fi
clean_dir "$BASE" || fail invalid_base
if ! noentry "$DEST"; then
    clean_dir "$DEST" || fail invalid_destination
    same_file "$SRC/identity.pk8" "$DEST/identity.pk8" && same_file "$SRC/certificate.p7b" "$DEST/certificate.p7b" || fail existing_identity_not_replaced
    echo 'mfi_import=already_present'
    exit 0
fi
STAGE="$BASE/.identity-import.$$"
mkdir "$STAGE" || fail create_stage
cleanup() { rm -f "$STAGE/identity.pk8" "$STAGE/certificate.p7b"; rmdir "$STAGE" 2>/dev/null; }
trap 'cleanup' 0
trap 'exit 76' HUP INT TERM
for f in identity.pk8 certificate.p7b; do
    cp "$SRC/$f" "$STAGE/$f" || fail copy_failed
    chmod 600 "$STAGE/$f" || fail permission_failed
    same_file "$SRC/$f" "$STAGE/$f" || fail copy_verify
done
chmod 700 "$STAGE" || fail permission_failed
noentry "$DEST" || fail destination_changed
mv "$STAGE" "$DEST" || fail activate_failed
trap - 0
same_file "$SRC/identity.pk8" "$DEST/identity.pk8" && same_file "$SRC/certificate.p7b" "$DEST/certificate.p7b" || fail final_verify
if command -v sync >/dev/null 2>&1; then
    sync || echo "mfi_sync=failed"
else
    echo "mfi_sync=unavailable"
fi
echo 'mfi_import=success'
