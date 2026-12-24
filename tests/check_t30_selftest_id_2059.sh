#!/bin/sh
# check_t30_selftest_id_2059.sh [--mutate]   (openimp #2059, T30 selftest_sensor_id 0x1f70c)
#
# Vendor: 0x1f724 lw v0,208(a0) loads the get_id callback, 0x1f728 a0 += 52 (sbus), 0x1f734 jalr v0, 0x1f73c stores
# v0 to *result.  The lift called the ADDRESS of the slot (a jump into data).  An unset callback returns 2 here
# instead of calling NULL (beyond vendor, docs/BEYOND_VENDOR.md, like the T20 twin).  Source guard + vendor sites;
# Unicorn oracle tests/t30_selftest_id_2059.spec (callback set) must give 0 mismatches.  --mutate: the old slot-
# address call and a wrong argument, compiled into the object (t30_mutobj.sh), must mismatch.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_selftest_id_2059
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
awk '/original=selftest_sensor_id \*\// {p=1} p{print} p&&/^}/{exit}' "$F30" > "$W/f.c"
grep -qF '	get_id = ctx->sensor.ctrl.get_id;' "$W/f.c" && grep -qF '	if (!get_id)' "$W/f.c" &&
	grep -qF '	*result = get_id(&ctx->sensor.ctrl.sbus);' "$W/f.c" || { echo "$N: callback not loaded from the slot (vendor 0x1f724)"; exit 1; }
grep -qF '&ctx->sensor.ctrl.get_id' "$W/f.c" && { echo "$N: slot address is still called"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "$N: SKIP (T30_OEM_KO / objdump missing; source ok)"; exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x1f724 --stop-address=0x1f740 > "$W/d" 2>/dev/null
for p in '   1f724:	lw	v0,208(a0)' '   1f728:	addiu	a0,a0,52' '   1f734:	jalr	v0' '   1f73c:	sw	v0,0(s0)'; do
	grep -qF "$p" "$W/d" || { echo "$N: vendor site missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_CORE_O / unicorn missing; source + vendor sites ok)"; exit 0; }
out=$(t30_orc "$T30_CORE_O" t30_selftest_id_2059)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle: $out"; exit 1; }
echo "$N: oracle ok ($out)"
[ $mut = 1 ] || exit 0
t30_kill slotaddr 's/^\tget_id = ctx->sensor.ctrl.get_id;$/\tget_id = (uint16_t (*)(struct t20_sbus *))\&ctx->sensor.ctrl.get_id;/' t30_selftest_id_2059
t30_kill wrongarg 's/^\t\*result = get_id(&ctx->sensor.ctrl.sbus);$/\t*result = get_id((struct t20_sbus *)ctx);/' t30_selftest_id_2059
t30_kill nostore 's/^\t\*result = get_id(&ctx->sensor.ctrl.sbus);$/\tget_id(\&ctx->sensor.ctrl.sbus);/' t30_selftest_id_2059
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
