#!/bin/sh
# check_t41_set_input_2148.sh [--mutate]   (openimp #2148)
# T41 VIN: one sensor input.  In the stock layout active[1] / active[2] (vin + 0x120 / + 0x124) are the VIN mutex: input
# 1 read the mutex count as a sensor pointer (oops from user space), a second sensor would overwrite the lock.
# Source guard (+ --mutate); model (T41_NOINL_O, unicorn/pyelftools; else SKIP): tools/ko_emu/model_t41_set_input_2148.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "check_t41_set_input_2148: $1"; return 1; }
src() {
	grep -q '^#define T41_SENSOR_MAX_VIN  *1$' "$1" || { no "one sensor input only"; return 1; }
	awk '/^int32_t subdev_sensor_ops_set_input\(void\* vin_arg/&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1" |
		awk '/if \(vinum >= T41_SENSOR_MAX_VIN\)$/{b=1} /slots.active\[vinum\]/{print (b ? "ok" : "late"); exit}' | grep -qx ok ||
		{ no "set_input must test the input number before it reads active[]"; return 1; }
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^\(#define T41_SENSOR_MAX_VIN  *\)1$/\13/' 's/^    if (vinum >= T41_SENSOR_MAX_VIN)$/    if (vinum >= 3)/'; do
		sed "$e" "$f" > "$T/m.c"; cmp -s "$f" "$T/m.c" && { no "source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { no "source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_set_input_2148: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_set_input_2148: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_set_input_2148.py" "$T41_NOINL_O" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_set_input_2148: model FAIL: $out"; exit 1; }
echo "check_t41_set_input_2148: ok ($out)"
