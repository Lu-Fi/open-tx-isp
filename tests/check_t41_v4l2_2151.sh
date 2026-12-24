#!/bin/sh
# check_t41_v4l2_2151.sh [--mutate]   (openimp #2151 A3-13, A2-14; optional CONFIG_TX_ISP_T41_V4L2 build)
# A3-13: t41_v4l2_sensor_set_expo applies gain code 0 (unity gain) instead of treating it as "no change".
# A2-14: a failed tx_isp_t41_v4l2_start_streaming returns the buffers VB2_BUF_STATE_QUEUED (vb2 rule).
# Source guard only (the option is not built in the images; A3-14 build split open).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; s=$D/tx_isp_t41_v4l2_sensor.c; v=$D/tx_isp_t41_v4l2.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static int t41_v4l2_sensor_set_expo\(/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/e.c"
	[ -s "$T/e.c" ] || { echo "check_t41_v4l2_2151: t41_v4l2_sensor_set_expo not found"; return 1; }
	grep -q 'if (again)' "$T/e.c" && { echo "check_t41_v4l2_2151: gain code 0 skipped (A3-13)"; return 1; }
	grep -q 'v4l2_ctrl_s_ctrl(s->gain, again);' "$T/e.c" || { echo "check_t41_v4l2_2151: gain not set"; return 1; }
	awk '/^static int tx_isp_t41_v4l2_start_streaming\(/{p=1} p{print} p&&/^}/{exit}' "$2" > "$T/s.c"
	awk '/^fail:$/{f=1; next} f&&/tx_isp_t41_v4l2_return_buffers\(video, VB2_BUF_STATE_QUEUED\);/{print "ok"; exit}' "$T/s.c" | grep -q ok ||
		{ echo "check_t41_v4l2_2151: start_streaming failure must return the buffers QUEUED (A2-14)"; return 1; }
	return 0
}
src "$s" "$v" || exit 1
if [ $mut = 1 ]; then
	k=0
	for m in "s|^	{\$|	if (again) {|;S" "s|return_buffers(video, VB2_BUF_STATE_QUEUED);|return_buffers(video, VB2_BUF_STATE_ERROR);|;V"; do
		e=${m%;*}; w=${m##*;}; cp "$s" "$T/ms.c"; cp "$v" "$T/mv.c"
		if [ "$w" = S ]; then sed "/Gain code 0 is unity/{n;$e}" "$s" > "$T/ms.c"; else sed "$e" "$v" > "$T/mv.c"; fi
		cmp -s "$s" "$T/ms.c" && cmp -s "$v" "$T/mv.c" && { echo "check_t41_v4l2_2151: source mutant did not apply: $e"; exit 1; }
		src "$T/ms.c" "$T/mv.c" >/dev/null && { echo "check_t41_v4l2_2151: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_v4l2_2151: $k/$k source mutants killed"
fi
echo "check_t41_v4l2_2151: ok (source)"
