#!/bin/sh
# check_t30_read_data_2171.sh [--mutate]   (openimp #2171, T30 read_data 0x1ec70, Apical command port)
#
# Vendor read_data: three reads of 0x2048 (r1..r3) and one of 0x204c (r4); value = (r1 >> 8) << 24 | r2 & 0xff0000 |
# r4 & 0xff (0x1ecd0) | (r3 >> 24) << 8 (0x1ecd4 / 0x1ece0), logical shifts.  The lift swapped the r3 / r4 byte
# sources and used arithmetic shifts (the T20 twin was fixed the same way).  Source guard + vendor sites; Unicorn
# oracle tests/t30_read_data_2171.spec (read values with bit 31 set, mixed bytes) must give 0
# mismatches.  --mutate: the old expression compiled into the object (t30_mutobj.sh) must mismatch.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_read_data_2171
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
NEW='	return (((uint32_t)r1 >> 8) << 0x18) | (r2 & 0xff0000) | (r4 & 0xff) | (((uint32_t)r3 >> 0x18) << 8);'
grep -qF -- "$NEW" "$F30" || { echo "$N: read_data does not combine like the vendor (0x1ecd0 / 0x1ecd4)"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "$N: SKIP (T30_OEM_KO / objdump missing; source ok)"; exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x1ecd0 --stop-address=0x1ece4 > "$W/d" 2>/dev/null
for p in '   1ecd0:	andi	v0,v0,0xff' '   1ecd4:	srl	s1,s1,0x18' '   1ece0:	sll	v0,s1,0x8'; do
	grep -qF "$p" "$W/d" || { echo "$N: vendor site missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_CORE_O / unicorn missing; source + vendor sites ok)"; exit 0; }
out=$(t30_orc "$T30_CORE_O" t30_read_data_2171)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle: $out"; exit 1; }
echo "$N: oracle ok ($out)"
[ $mut = 1 ] || exit 0
t30_kill swapped 's/^\treturn (((uint32_t)r1 >> 8) << 0x18) | (r2 \& 0xff0000) | (r4 \& 0xff) | (((uint32_t)r3 >> 0x18) << 8);$/\treturn (r1 >> 8 << 0x18) | (r2 \& 0xff0000) | (r3 \& 0xff) | (r4 >> 0x18 << 8);/' t30_read_data_2171
t30_kill signed 's/^\treturn (((uint32_t)r1 >> 8) << 0x18) | (r2 \& 0xff0000) | (r4 \& 0xff) | (((uint32_t)r3 >> 0x18) << 8);$/\treturn (r1 >> 8 << 0x18) | (r2 \& 0xff0000) | (r4 \& 0xff) | (r3 >> 0x18 << 8);/' t30_read_data_2171
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
