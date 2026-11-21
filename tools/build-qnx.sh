#!/bin/sh
# Build with GNU cc1/as/ld components; no qcc license alteration.
# QNX_HOST and QNX_TARGET must reference an installed/supplied SH SDK.
set -eu
: "${QNX_HOST:?Set QNX_HOST}"
: "${QNX_TARGET:?Set QNX_TARGET}"
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
: "${LWIP_ROOT:?Set LWIP_ROOT to the lwIP 2.1.3 source tree}"
output=${1:-"$root/build/qnx"}
mkdir -p "$output"
cc="$QNX_HOST/usr/lib/gcc-lib/sh-unknown-nto-qnx6.3.0/3.3.5/cc1"
assembler="$QNX_HOST/usr/bin/sh-unknown-nto-qnx6.3.0-as"
linker="$QNX_HOST/usr/bin/sh-unknown-nto-qnx6.3.0-ld"
gccdir="$QNX_HOST/usr/lib/gcc-lib/sh-unknown-nto-qnx6.3.0/3.3.5"
libdir="$QNX_TARGET/shle/lib"
compile() {
    "$cc" -quiet -m4 -ml -fno-delayed-branch -std=c99 -Wall -W -Werror -O2 \
      -nostdinc -D__LANGUAGE_C -D_LANGUAGE_C -D__QNX__ -D__QNXNTO__ \
      -D__GNUC__=3 -D__GNUC_MINOR__=3 -D__GNUC_PATCHLEVEL__=5 \
      -D__unix__ -D__unix -D__ELF__ -D__SH__ -D__SH4__ -D__sh__ -D__LITTLEENDIAN__ \
      -I"$gccdir/include" -I"$QNX_TARGET/usr/include" -I"$root/src" -I"$LWIP_ROOT/src/include" -I"$root/src/native/include" -I"$root/src/native/vendor/monocypher" -DMMI_LIVE_NCM \
      "$1" -o "$output/$2.s"
    "$assembler" -little "$output/$2.s" -o "$output/$2.o"
}
set --
index=0
while IFS= read -r unit; do
    case "$unit" in
        lwip/*) source="$LWIP_ROOT/${unit#lwip/}" ;;
        src/*)  source="$root/$unit" ;;
        *) echo "Unexpected source path: $unit" >&2; exit 1 ;;
    esac
    compile "$source" "unit_$index"
    set -- "$@" "$output/unit_$index.o"
    index=$((index + 1))
done < "$root/tools/qnx-sources.txt"
"$linker" -b elf32-shl -u_start --small-stubs -z now -EL -m shlelf_nto \
  --dynamic-linker /usr/lib/ldqnx.so.2 -nostdlib \
  -rpath-link "$libdir:$QNX_TARGET/shle/usr/lib" \
  "$libdir/crt1.o" "$libdir/crti.o" "$libdir/crtbegin.o" \
  "$@" \
  "$gccdir/libgcc.a" "$libdir/libc.so.2" -dn -Bstatic "$libdir/libc.a" \
  "$gccdir/libgcc.a" "$libdir/crtend.o" "$libdir/crtn.o" \
  -o "$output/mmi-carplay-live"
echo "Built $output/mmi-carplay-live"
