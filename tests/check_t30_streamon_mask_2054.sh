#!/bin/sh
# check_t30_streamon_mask_2054.sh [--mutate]   (openimp #2054, T30 channel stream-on, register 0x104)
#
# Vendor ispcore_pad_event_handle 0xd0b8..0xd0cc (stream-on arm): read 0x104, lui v1,0xf7ff; ori v1,v1,0xffff;
# and = apical_isp_input_port_field_mode_write(0): bit 27 only.  The lift wrote & 0xf800ffff (bits 16..26 cleared,
# bit 27 kept).  Source guard + vendor sites; binary guard on our tx_isp_t30_ispcore_stream_on in T30_CORE_O: the
# 0xf7ffffff mask is built between the 0x104 read and the 0x104 write, no 0xf800 mask there.  --mutate: the old mask
# compiled into the object (t30_mutobj.sh) must fail the binary guard.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_streamon_mask_2054
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
grep -qF '	APICAL_WRITE_32(0x104, APICAL_READ_32(0x104) & 0xf7ffffff);	/* OEM 0xd0c0: bit 27 only (#2054) */' "$F30" ||
	{ echo "$N: stream-on 0x104 mask is not 0xf7ffffff (vendor 0xd0c0)"; exit 1; }
grep -q '0x104, APICAL_READ_32(0x104) & 0xf800ffff' "$F30" && { echo "$N: old 0xf800ffff mask present"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ] || [ ! -r "${T30_CORE_O:-}" ]; then
	echo "$N: SKIP (T30_OEM_KO / T30_CORE_O / objdump missing; source ok)"; exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0xd0b8 --stop-address=0xd0d4 > "$W/d" 2>/dev/null
for p in '    d0bc:	li	a0,260' '    d0c0:	lui	v1,0xf7ff' '    d0c4:	ori	v1,v1,0xffff' '    d0c8:	and	a1,v0,v1' '    d0d0:	li	a0,260'; do
	grep -qF "$p" "$W/d" || { echo "$N: vendor site missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
# binary guard: in our function a lui 0xf7ff (+ ori 0xffff) follows a "li a0,260" read and precedes the next "li a0,260"
binchk() {
	t30_objfn "$1" tx_isp_t30_ispcore_stream_on > "$W/o"
	[ -s "$W/o" ] || { echo "$N: tx_isp_t30_ispcore_stream_on not in $1"; return 1; }
	awk '/li	a0,260$/ {r++} r==1 && /lui	[a-z0-9]*,0xf800$/ {b=1} r==1 && /lui	[a-z0-9]*,0xf7ff$/ {l=1}
	     r==1 && l && /ori	[a-z0-9]*,[a-z0-9]*,0xffff$/ {o=1}
	     END {exit !(r >= 2 && l && o && !b)}' "$W/o" || { echo "$N: no 0xf7ffffff mask (or a 0xf800 mask) between the 0x104 read and write"; return 1; }
	return 0
}
binchk "$T30_CORE_O" || exit 1
echo "$N: binary guard ok (tree object)"
[ $mut = 1 ] || exit 0
t30_kill_obj oldmask 's/APICAL_READ_32(0x104) \& 0xf7ffffff);/APICAL_READ_32(0x104) \& 0xf800ffff);/' binchk
t30_kill_obj nomask 's/APICAL_READ_32(0x104) \& 0xf7ffffff);/APICAL_READ_32(0x104));/' binchk
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
