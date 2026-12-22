#!/bin/sh
# check_t41_small_ops_1757.sh [--mutate]   (openimp #1757, #539: T41 de-lift batch fableAE 2026-12-22)
# tx_isp_vic_activate_subdev returns -EINVAL for a missing VIC device (stock 0x2cb4) and the vic / csi
# sync_sensor_attr error exits print the stock message at level 2 (0x2e90 line 1361, 0x7548 line 396).
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_small_539ae.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fn() { awk -v s="$2" 'index($0, s) == 1 {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	fn "$1" 'int32_t tx_isp_vic_activate_subdev(void *subdev)' > "$T/a.c"
	fn "$1" 'int vic_sensor_ops_sync_sensor_attr(void *sd_arg, int video_arg)' > "$T/v.c"
	fn "$1" 'int64_t csi_sensor_ops_sync_sensor_attr(uint32_t csi_arg, uint32_t video_arg)' > "$T/c.c"
	for x in a v c; do [ -s "$T/$x.c" ] || { echo "check_t41_small_ops_1757: function $x not found"; return 1; }; done
	grep -A1 'if (!vic || IS_ERR(vic))' "$T/a.c" | grep -q 'return -EINVAL;' ||
		{ echo "check_t41_small_ops_1757: tx_isp_vic_activate_subdev does not return -EINVAL for a missing VIC device (stock 0x2cb4)"; return 1; }
	grep -q 'isp_printf(2, "\[%s %d\] The parameter is invalid!\\n", t41_1139_8, 1361);' "$T/v.c" ||
		{ echo "check_t41_small_ops_1757: vic_sensor_ops_sync_sensor_attr lacks the stock error print (0x2e90)"; return 1; }
	grep -q 'isp_printf(2, "\[%s %d\] The parameter is invalid!\\n", t41_1139_23, 396);' "$T/c.c" ||
		{ echo "check_t41_small_ops_1757: csi_sensor_ops_sync_sensor_attr lacks the stock error print (0x7548)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	sed 's|^\t\treturn -EINVAL;\t/\* stock 0x2cb4.*|\t\treturn 0;|' "$f" > "$T/m1.c"
	sed 's|t41_1139_8, 1361);|t41_1139_8, 1360);|' "$f" > "$T/m2.c"
	sed '/t41_1139_23, 396);/d' "$f" > "$T/m3.c"
	for m in 1 2 3; do
		cmp -s "$f" "$T/m$m.c" && { echo "check_t41_small_ops_1757: source mutant $m did not apply"; exit 1; }
		src "$T/m$m.c" >/dev/null && { echo "check_t41_small_ops_1757: source mutant $m survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_small_ops_1757: $n/3 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_small_ops_1757: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_small_539ae.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
echo "$out" | grep -q ', 0 mismatches .*never run: -$' || { echo "check_t41_small_ops_1757: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6; do
		python3 "$K/oracle_t41_small_539ae.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_small_ops_1757: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_small_ops_1757: oracle ok ($out)"
