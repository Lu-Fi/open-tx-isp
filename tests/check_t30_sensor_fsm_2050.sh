#!/bin/sh
# check_t30_sensor_fsm_2050.sh [--mutate]   (openimp #2050, T30 sensor_fsm_process_state 0x2d610)
#
# The vendor jump table (.rodata 0x19b0) sends state 4 to state 5 (0x2d690 li s0,5: sensor_sw_init) and tests the
# flag byte +0xd8 in state 6 (0x2d67c, else state 1).  The lift had the two arms swapped, so sensor_sw_init never ran
# after sensor_hw_init.  Source guard: case 3 switches to 5, case 5 holds the flag test.  Vendor part (T30_OEM_KO +
# mipsel objdump): the two table targets; with T30_CORE_O the Unicorn oracle tests/t30_sensor_fsm_2050.spec must give
# 0 mismatches.  --mutate: the old swapped arms (and each half of the swap) fail the source guard, and compiled into
# the object (t30_mutobj.sh) they must mismatch in the same oracle run (K/K killed).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fn() { awk 'index($0, "uint32_t sensor_fsm_process_state(int32_t *fsm)") == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
chk() {  # $1 = source file
	fn "$1" > "$W/f.c"
	[ -s "$W/f.c" ] || { echo "check_t30_sensor_fsm_2050: function not found"; return 1; }
	awk '/^\t\tcase 3:$/ {p=1; next} p && /^\t\tcase /{exit} p' "$W/f.c" | grep -q 'new_state = 5;' ||
		{ echo "check_t30_sensor_fsm_2050: state 4 (case 3) does not switch to 5 (vendor 0x2d690)"; return 1; }
	awk '/^\t\tcase 5:$/ {p=1; next} p && /^\t\t}$/{exit} p' "$W/f.c" | grep -q 'T30_SFSM_FLAG' ||
		{ echo "check_t30_sensor_fsm_2050: state 6 (case 5) lacks the flag test (vendor 0x2d67c)"; return 1; }
	return 0
}
chk "$F30" || exit 1
if [ $mut = 1 ]; then
	sed '/state 4 -> 5 (sensor_sw_init)/,/break;/ s/new_state = 5;/new_state = 1;/' "$F30" > "$W/s.c"
	cmp -s "$F30" "$W/s.c" && { echo "check_t30_sensor_fsm_2050: source mutant not applied"; exit 1; }
	chk "$W/s.c" >/dev/null && { echo "check_t30_sensor_fsm_2050: old state 4 arm survived the source guard"; exit 1; }
fi
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "check_t30_sensor_fsm_2050: SKIP (T30_OEM_KO / objdump missing; source ok, mutate=$mut)"
	exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x2d67c --stop-address=0x2d698 > "$W/d" 2>/dev/null
for p in '   2d67c:	lbu	v0,216(s1)' '   2d690:	b	2d6a4 <sensor_fsm_process_state+0x94>' '   2d694:	li	s0,5'; do
	grep -qF "$p" "$W/d" || { echo "check_t30_sensor_fsm_2050: vendor site missing: $p"; exit 1; }
done
"$OD" -s -j .rodata --start-address=0x19b0 --stop-address=0x19c8 "$T30_OEM_KO" | grep -q ' 19b0 60d60200 a0d60200 74d60200 90d60200' ||
	{ echo "check_t30_sensor_fsm_2050: vendor jump table at .rodata 0x19b0 differs"; exit 1; }
N=check_t30_sensor_fsm_2050
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_CORE_O / unicorn missing; source + vendor sites ok)"; exit 0; }
out=$(t30_orc "$T30_CORE_O" t30_sensor_fsm_2050)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle: $out"; exit 1; }
echo "$N: oracle ok ($out)"
[ $mut = 1 ] || exit 0
t30_kill state4_to_1 '/state 4 -> 5 (sensor_sw_init)/,/break;/ s/new_state = 5;/new_state = 1;/' t30_sensor_fsm_2050
t30_kill state6_to_5 '/state 6: flag set -> stay/,/break;/ s/new_state = 1;/new_state = 5;/' t30_sensor_fsm_2050
t30_kill state6_ret0 '/state 6: flag set -> stay/,/break;/ s/return result;/return 0;/' t30_sensor_fsm_2050
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
