#!/bin/sh
# check_t30_ctrl_1214.sh [--mutate]   (openimp #539, T30 tuning controls)
#
# The OEM tuning ioctl (tx-isp-t30.ko 0x9ddc) sends VIDIOC_S_CTRL / VIDIOC_G_CTRL and the 12-byte
# {direction, control} form through apical_isp_core_ops_s_ctrl (0x6128) / g_ctrl (0x8a14).  Ours runs every
# path through tx_isp_t30_core_s_ctrl / tx_isp_t30_core_g_ctrl (private arms, tx_isp_t30_ctrl_blocks.h,
# tx_isp_t30_tuning_ctl.h, lifted switch).  The oracle (tools/ko_emu/t33_binoracle.py, tests/t30_ctrl_s.spec)
# runs the OEM function against that unit per control id; t30_ctrl_blocks.spec the attribute-block arms of
# tx_isp_t30_ctrl_blocks.h (0x8000060/61/80/82, 0x80000a1/c0/c1/c2, 0x8000120/140: -1 in the lifted switch).
# openimp #1446: t30_ctrl_s.spec also covers the tx_isp_t30_ctrl_set_arms ids, t30_ctrl_g.spec the g_ctrl temper / DRC arms.
# Source guard: the unit functions exist and the ioctl uses them for all three paths.  --mutate: a path that
# bypasses the unit, a wrong block offset / register mask must fail.  Oracle part with T30_OEM_KO + T30_CORE_O, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
FB=$H/../driver/t30/tx_isp_t30_ctrl_blocks.h
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() {  # $1 = file, $2 = fixed string, [$3 = count]
	k=$(grep -cF -- "$2" "$1")
	[ "$k" -ge "${3:-1}" ] || { echo "check_t30_ctrl_1214: missing in $(basename "$1"): $2"; return 1; }
}
run() {  # $1 = recovered.c, $2 = ctrl_blocks.h
	need "$1" 'static long tx_isp_t30_core_s_ctrl(void *arg, struct v4l2_control *c)' &&
	need "$1" 'static long tx_isp_t30_core_g_ctrl(void *arg, struct v4l2_control *c)' &&
	need "$1" '		ret = tx_isp_t30_core_s_ctrl(tuning, &control);' &&
	need "$1" '		ret = tx_isp_t30_core_g_ctrl(tuning, &control);' &&
	need "$1" '			ret = tx_isp_t30_core_s_ctrl(tuning,' &&
	need "$1" '			ret = tx_isp_t30_core_g_ctrl(tuning,' &&
	need "$1" '	struct tx_isp_t30_subdev *owner = *(struct tx_isp_t30_subdev **)tuning;' &&
	need "$1" '		ret = tx_isp_t30_ctrl_set_blocks(tuning, c);' &&
	need "$2" '		cb_copy_in(t, 0x3f38, c->value, 0x14);' &&
	need "$2" '		cb_copy_in(t, 0xf0c, c->value, 0x3028);' &&
	need "$2" '		APICAL_WRITE_32(reg, CB_U32(t, reg - 0x30cc));' &&
	need "$2" '		cb_field(0x414 + 4 * i, 0xfffff000,' &&
	need "$2" '	cb_field(0x1c0, 0xfffffffb, (CB_U32(t, 0x3f38) & 1) << 2);' &&
	need "$1" '		ret = tx_isp_t30_ctrl_set_arms(tuning, c);' &&
	need "$2" '		apical_command(3, 0x60, v < 10 ? cb_wb_preset[v] : -22, 0, &r);' &&
	need "$2" '	0x33, 0x32, 0x36, 0x37, 0x3a, 0x38, 0x34, -22, 0x35, 0x39,' &&
	need "$2" '		ret = apical_command(3, 0x6c, CB_U32(t, 0xeb8) ? 59 : 64, 0, &r);' &&
	need "$2" '		cb_field(0x40, 0xffffbfff, (v == 0) << 14);' &&
	need "$2" '			ret = apical_command(1, 0x19, 3, 0, &r);' &&
	need "$2" '		cb_field(0x104, 0xf7ffffff, (v != 0) << 27);' &&
	need "$2" '	cb_field(0x40, 0xfffffbff, (mode == 0) << 10);'
}
run "$F30" "$FB" || exit 1
# a register read trap returning only 0 hides every read-modify-write mask (2026-12-14: a 0xffff0000 mask mutant survived)
for s in t30_ctrl_s t30_ctrl_g t30_ctrl_blocks; do need "$H/$s.spec" 'CALLS APICAL_READ_32:1=0xffffffff,' || exit 1; done
# openimp #1446: the arms that only the harness could not reach stay in the specs
for i in 0x8000001 0x8000025 0x800002a; do need "$H/t30_ctrl_g.spec" "8:0=$i" || exit 1; done
need "$H/t30_ctrl_s.spec" "8:0=0x800002b" || exit 1
echo "check_t30_ctrl_1214: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = file (c|h), $3 = sed script
		n=$((n + 1)); cp "$F30" "$W/r.c"; cp "$FB" "$W/b.h"
		if [ "$2" = c ]; then sed "$3" "$F30" > "$W/r.c"; else sed "$3" "$FB" > "$W/b.h"; fi
		run "$W/r.c" "$W/b.h" > /dev/null && { echo "check_t30_ctrl_1214: mutant '$1' survived"; m=1; }
	}
	mutant sbypass c 's/ret = tx_isp_t30_core_s_ctrl(tuning, &control);/ret = tx_isp_t30_tuning_ctl_set(tuning, core, \&control);/'
	mutant gbypass c 's/ret = tx_isp_t30_core_g_ctrl(tuning, &control);/ret = tx_isp_t30_tuning_ctl_get(tuning, core, \&control);/'
	mutant owner c 's/\*(struct tx_isp_t30_subdev \*\*)tuning;/(struct tx_isp_t30_subdev *)tuning;/'
	mutant blocks c 's/ret = tx_isp_t30_ctrl_set_blocks(tuning, c);/ret = TCTL_UNHANDLED;/'
	mutant off60 h 's/cb_copy_in(t, 0x3f38, c->value, 0x14);/cb_copy_in(t, 0x3f3c, c->value, 0x14);/'
	mutant lut h 's/reg - 0x30cc/reg - 0x30c8/'
	mutant mask h 's/cb_field(0x414 + 4 \* i, 0xfffff000,/cb_field(0x414 + 4 * i, 0xffff0000,/'
	mutant en60 h 's/(CB_U32(t, 0x3f38) \& 1) << 2);/(CB_U32(t, 0x3f38) \& 1) << 3);/'
	# openimp #1446 arms (OEM s_ctrl 0x3620 / 0x693c / 0x715c / 0x69f0 / 0x6e48)
	mutant arms c 's/ret = tx_isp_t30_ctrl_set_arms(tuning, c);/ret = TCTL_UNHANDLED;/'
	mutant wbtab h 's/0x34, -22, 0x35, 0x39,/0x34, 0x35, 0x35, 0x39,/'
	mutant dns h 's/CB_U32(t, 0xeb8) ? 59 : 64/CB_U32(t, 0xeb8) ? 64 : 59/'
	mutant wdr h 's/(v == 0) << 14);/(v != 0) << 14);/'
	mutant tmp0 h 's/apical_command(1, 0x19, 3, 0, \&r);/apical_command(1, 0x19, 0, 0, \&r);/'
	mutant wdr2 h 's/(v != 0) << 27);/(v != 0) << 26);/'
	mutant ttail h 's/(mode == 0) << 10);/(mode != 0) << 10);/'
	[ $m = 0 ] || exit 1
	echo "check_t30_ctrl_1214: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_t30_ctrl_1214: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
if [ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_CORE_O:-}" ]; then
	for s in t30_ctrl_s t30_ctrl_g t30_ctrl_blocks; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/$s.spec" --n "${N:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t30_ctrl_1214: oracle $s FAIL: $out"; exit 1; }
	done
	echo "check_t30_ctrl_1214: T30 oracle ok (vendor == ours)"
else echo "check_t30_ctrl_1214: T30 oracle SKIP (T30_OEM_KO / T30_CORE_O missing)"; fi
