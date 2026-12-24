#!/bin/sh
# check_t30_cmd_process_2057.sh [--mutate]   (openimp #2057, T30 apical_cmd_process 0x1edd8)
#
# Tail of the vendor function: 0x1f1a0 jalr apical_api_read_buffer, 0x1f1a8 beqz v0 skips 0x1f1b0 sw zero to
# apical_api_buffer_data_size: the size is cleared only when the read returned non-zero.  The lift tested == 0, so
# the size was never cleared after a hand-over.  Source guard + vendor sites; Unicorn oracle
# tests/t30_cmd_process_2057.spec (all command bytes, staged state, payload buffer, size global) on the tree object
# must give 0 mismatches.  --mutate: the old "== 0" form compiled into the object (t30_mutobj.sh) must mismatch.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_cmd_process_2057
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
grep -qF '	if (apical_api_read_buffer((uintptr_t)api_cmd_buffer) != 0)	/* OEM 0x1f1a8 beqz skips the clear (#2057) */' "$F30" ||
	{ echo "$N: the clear of apical_api_buffer_data_size does not follow a non-zero read (vendor 0x1f1a8)"; exit 1; }
grep -qF '	if (apical_api_read_buffer((uintptr_t)api_cmd_buffer) == 0)' "$F30" && { echo "$N: old inverted test present"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "$N: SKIP (T30_OEM_KO / objdump missing; source ok)"; exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x1f1a0 --stop-address=0x1f1b4 > "$W/d" 2>/dev/null
for p in '   1f1a8:	beqz	v0,1f1b4 <apical_cmd_process+0x3dc>' '   1f1b0:	sw	zero,0(v0)'; do
	grep -qF "$p" "$W/d" || { echo "$N: vendor site missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_CORE_O / unicorn missing; source + vendor sites ok)"; exit 0; }
out=$(t30_orc "$T30_CORE_O" t30_cmd_process_2057)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle: $out"; exit 1; }
echo "$N: oracle ok ($out)"
[ $mut = 1 ] || exit 0
t30_kill inverted 's/^\tif (apical_api_read_buffer((uintptr_t)api_cmd_buffer) != 0)\t.*$/\tif (apical_api_read_buffer((uintptr_t)api_cmd_buffer) == 0)/' t30_cmd_process_2057
t30_kill noclear 's/^\tif (apical_api_read_buffer((uintptr_t)api_cmd_buffer) != 0)\t.*$/\tif (apical_api_read_buffer((uintptr_t)api_cmd_buffer) \&\& 0)/' t30_cmd_process_2057
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
