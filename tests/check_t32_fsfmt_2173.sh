#!/bin/sh
# T32/T33 frame channel GET_FORMAT / SET_FORMAT core part (openimp #2173): tx_isp_t32_fsfmt.h against the vendor
# ispcore_pad_event_handle events 0x3000001 / 0x3000002 in Unicorn (t32_fsfmt_2173_oracle.py, T32_OEM_KO and / or
# T33_OEM_KO), every mutant of the header must fail; fs.c must route both events through it.
# SKIP without a vendor ko or python3 unicorn + pyelftools (exit 1 with T40_ORACLE_STRICT).  Usage: check_t32_fsfmt_2173.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
O=$(dirname "$0")/t32_fsfmt_2173_oracle.py
H=$D/t32/tx_isp_t32_fsfmt.h fs=$D/t32/tx_isp_t32_fs.c
[ -f "$H" ] && [ -f "$fs" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
b=$(body "$fs" 'static int t32_fs_remote_event(')
echo "$b" | grep -q 't32_fsfmt_set(t32_fs_core_fmt\[ch\], data);' && echo "$b" | grep -q 't32_fsfmt_get(t32_fs_core_fmt\[ch\], t32_core_bypass(0), data);' ||
	{ echo "t32_fsfmt_2173: t32_fs_remote_event does not route get / set format through tx_isp_t32_fsfmt.h"; exit 1; }
kos=
for k in "${T32_OEM_KO:-}" "${T33_OEM_KO:-}"; do [ -r "$k" ] && kos="$kos $k"; done
if [ -z "$kos" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t32_fsfmt_2173: SKIP (T32_OEM_KO / T33_OEM_KO / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}${T41_ORACLE_STRICT:-}${ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
T=$(mktemp -d /tmp/t32fsfmt.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
for k in $kos; do
	python3 "$O" "$k" "$D/t32" --n 3000 || { echo "t32_fsfmt_2173: FAIL on $k"; exit 1; }
done
k1=$(echo $kos | cut -d' ' -f1)
n=0
mut() { # <name> <sed>
	n=$((n + 1))
	mkdir -p "$T/m$n"
	sed "$2" "$H" >"$T/m$n/tx_isp_t32_fsfmt.h"
	cmp -s "$H" "$T/m$n/tx_isp_t32_fsfmt.h" && { echo "t32_fsfmt_2173: mutant $1 did not apply"; exit 1; }
	python3 "$O" "$k1" "$T/m$n" --n 1500 >"$T/m$n/log" 2>&1
	r=$?
	[ $r = 1 ] || { echo "t32_fsfmt_2173: mutant $1 survived (rc $r)"; tail -2 "$T/m$n/log"; exit 1; }
	echo "t32_fsfmt_2173: mutant $1 killed"
}
mut bypass-any 's/	if (bypass == 1) {/	if (bypass != 0) {/'
mut get-size-kept '/	memcpy(data, store, T32_FSFMT_BYTES);/{n;d}'
mut bpp-table 's/= { 12, 12, 16, 16, 16, 16, 8, 16 };/= { 12, 12, 16, 16, 16, 16, 16, 16 };/'
mut bpl-shift 's/t32_fsfmt_bpp\[pix\]) >> 3;/t32_fsfmt_bpp[pix]) >> 2;/'
mut size-width 's/t32_fsfmt_rd(data, T32_FSFMT_H) \* bpl/t32_fsfmt_rd(data, T32_FSFMT_W) * bpl/'
mut npix-7 's/	if (pix < T32_FSFMT_NPIX) {/	if (pix < 7) {/'
mut store-short 's/	memcpy(store, data, T32_FSFMT_BYTES);/	memcpy(store, data, T32_FSFMT_BYTES - 4);/'
mut crop-kept '/		data\[T32_FSFMT_CROP_EN\] = 0;/d'
mut scaler-kept '/		data\[T32_FSFMT_SCALER_EN\] = 0;/d'
mut bypass-size0 's/t32_fsfmt_wr(data, T32_FSFMT_SIZE, t32_fsfmt_rd(store, T32_FSFMT_SIZE));/t32_fsfmt_wr(data, T32_FSFMT_SIZE, 0);/'
mut bypass-w-h 's/t32_fsfmt_wr(data, T32_FSFMT_W, t32_fsfmt_rd(store, T32_FSFMT_W));/t32_fsfmt_wr(data, T32_FSFMT_W, t32_fsfmt_rd(store, T32_FSFMT_H));/'
mut get-full-copy-bypass '/	if (bypass == 1) {/,/	} else {/{/t32_fsfmt_wr(data, T32_FSFMT_H,/d}'
echo "t32_fsfmt_2173: PASS ($n mutants killed)"
