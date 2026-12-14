#!/bin/sh
# check_t30_ctrl_1214.sh [--mutate]   (openimp #539, T30 tuning controls)
#
# The OEM tuning ioctl (tx-isp-t30.ko 0x9ddc) sends VIDIOC_S_CTRL / VIDIOC_G_CTRL and the 12-byte
# {direction, control} form through apical_isp_core_ops_s_ctrl (0x6128) / g_ctrl (0x8a14).  Ours runs every
# path through tx_isp_t30_core_s_ctrl / tx_isp_t30_core_g_ctrl (private arms, tx_isp_t30_ctrl_blocks.h,
# tx_isp_t30_tuning_ctl.h, lifted switch).  The oracle (tools/ko_emu/t33_binoracle.py, tests/t30_ctrl_s.spec)
# runs the OEM function against that unit per control id.
# Source guard: the unit functions exist and the ioctl uses them for all three paths.  --mutate: a path that
# bypasses the unit, a wrong block offset / register mask must fail.  Oracle part with T30_OEM_KO + T30_CORE_O, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
FB=$H/../driver/t30/tx_isp_t30_tuning_ctl.h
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
	need "$1" '	struct tx_isp_t30_subdev *owner = *(struct tx_isp_t30_subdev **)tuning;'
}
run "$F30" "$FB" || exit 1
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
	[ $m = 0 ] || exit 1
	echo "check_t30_ctrl_1214: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_t30_ctrl_1214: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
if [ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_CORE_O:-}" ]; then
	for s in t30_ctrl_s; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/$s.spec" --n "${N:-300}" 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t30_ctrl_1214: oracle $s FAIL: $out"; exit 1; }
	done
	echo "check_t30_ctrl_1214: T30 oracle ok (vendor == ours)"
else echo "check_t30_ctrl_1214: T30 oracle SKIP (T30_OEM_KO / T30_CORE_O missing)"; fi
