#!/bin/sh
# check_t32_flip_bayer_2680.sh [driver] [--mutate]   (openimp #2680)
# T32 / T33: a sensor whose Bayer order follows its flip syncs a new media bus code with mbus_change = 1; when the VIC hold
# of the flip ends the driver writes the new order (stock core ioctl 0x1000009). Before, red and blue were swapped.
# The driver bodies run on the host (t32_flip_bayer_2680_host.c) and are compared by tools/ko_emu/oracle_t32_flip_bayer_2680.py
# with a model, and with the vendor modules T32_OEM_KO / T33_OEM_KO when they are there (python3 unicorn / pyelftools).
d=${1:-$(dirname "$0")/../driver}; t=$(cd "$(dirname "$0")" && pwd); n=check_t32_flip_bayer_2680
if [ "$2" = --mutate ]; then
	FLIP_NO_VENDOR=1 sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	mutant() { # file, sed expression
		m=$(mktemp -d); mkdir "$m/t32"; c=$((c + 1)); cp "$d/t32/tx_isp_t32_hw.c" "$d/t32/tx_isp_t32_core.c" "$d/t32/tx_isp_t32_abi.h" "$m/t32/"
		sed -i "$2" "$m/t32/$1"
		if cmp -s "$m/t32/$1" "$d/t32/$1"; then echo "$n: mutant does not apply: $2"; rc=1
		elif FLIP_NO_VENDOR=1 sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $2"; rc=1; fi
		rm -rf "$m"
	}
	mutant tx_isp_t32_hw.c 's/^		t32_bayer_release();//'
	mutant tx_isp_t32_hw.c 's/^		t32_bayer_change = 0;/		;/'
	mutant tx_isp_t32_hw.c 's/order\[4\] = { 1, 3, 2, 0 };	/order[4] = { 0, 1, 2, 3 };	/'
	mutant tx_isp_t32_hw.c 's/^	isp_wr(sel, (isp_rd(sel) \& ~0xffU)/	isp_wr(sel, (isp_rd(sel) \& ~0x1fU)/'
	mutant tx_isp_t32_hw.c 's/^		tisp_rcfg_module_cfg_trig(0, T33_MOD_TOP);$/		;/'
	mutant tx_isp_t32_core.c 's/^		t32_hw_bayer_sync(.*//'
	mutant tx_isp_t32_abi.h 's/^\(#define T32_VIDEO_MBUS_CHANGE	*\)0x30/\10x34/'
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT; hw=$d/t32/tx_isp_t32_hw.c
fn() { awk -v s="$1" 'index($0, s) == 1 && !/;$/{on=1} on{print} on&&/^}/{exit}' "$hw"; }
{ grep '^static u32 t32_bayer_code' "$hw"; fn 'void t32_hw_bayer_sync('; fn 'static void t32_bayer_release('; fn 'static void t33_vic_hold_tick('; } > "$w/bodies"
[ "$(grep -c '^}' "$w/bodies")" = 3 ] || fail "driver functions not found: a flip does not write the Bayer order"
awk -v b="$w/bodies" '$0 == "FLIP_BODIES"{while ((getline l < b) > 0) print l; next} {print}' "$t/t32_flip_bayer_2680_host.c" > "$w/host.c"
# the notify of the sensor driver hands both words over (struct tx_isp_video_in: code +8, change +48)
awk '/^static int t32_subdev_notify\(/{on=1} on{print} on&&/^}/{exit}' "$d/t32/tx_isp_t32_core.c" |
	grep -q '^		t32_hw_bayer_sync(T32_AT(data, T32_VIDEO_MBUS_CODE, u32), T32_AT(data, T32_VIDEO_MBUS_CHANGE, u32));' || fail "the sync of a sensor does not hand over the media bus code"
grep -q '^#define T32_VIDEO_MBUS_CHANGE	*0x30$' "$d/t32/tx_isp_t32_abi.h" || fail "mbus_change is not at +0x30 of the sensor video"
PY=${T32_UC_PY:-python3}
"$PY" -c "import unicorn, elftools" 2>/dev/null || { echo "$n: source ok, oracle SKIP (python3 unicorn / pyelftools)"; exit 0; }
for s in t32 t33; do
	def=; ko=${T32_OEM_KO:-}; [ $s = t33 ] && def=-DTX_ISP_T33 && ko=${T33_OEM_KO:-}
	[ -z "${FLIP_NO_VENDOR:-}" ] && [ -r "$ko" ] || ko=-
	${HOSTCC:-cc} -O1 -Wall -Werror -Wno-unused $def -o "$w/$s" "$w/host.c" || fail "$s: host build"
	out=$("$PY" "$t/../tools/ko_emu/oracle_t32_flip_bayer_2680.py" $s "$ko" "$w/$s" 2>&1) || fail "$(echo "$out" | tail -4)"
	echo "$n: $out"
done
