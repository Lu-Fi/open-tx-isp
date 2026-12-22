#!/bin/sh
# check_t41_ae_init_1709.sh [--mutate]   (openimp #1709, #539)
# T41 tisp_ae_init must set up exposure limits and the exposure list with the readable functions of
# tx_isp_t41_ae_c.inc (t41ae_sensor_par_ctrls_update, t41ae_short_sensor_par_ctrls_update, t41ae_par_calc,
# t41ae_fps_calc_max_exp; proven against the stock functions of the same names with tisp_ae_ in front), the
# short-exposure one only with the short exposure on (stock 0x28f04), and tx_isp_t41_recovered.c must not carry
# the older copies again.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o + tx_isp_t41_math.o built with -fno-inline
# and linked with ld -r, python3 unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_ae_limits_539r.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	if grep -qE '^(static )?(int64_t|int32_t|void|int) (tisp_ae_sensor_par_ctrls_update|tisp_ae_short_sensor_par_ctrls_update|tisp_ae_par_calc|tisp_ae_fps_calc_max_exp)\(' "$1"; then
		echo "check_t41_ae_init_1709: tx_isp_t41_recovered.c defines a copy of the limit / exposure-list functions again"; return 1; fi
	awk '/^int64_t tisp_ae_init\(uint32_t channel, uintptr_t par\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/init.c"
	[ -s "$T/init.c" ] || { echo "check_t41_ae_init_1709: tisp_ae_init not found"; return 1; }
	if grep -qE '\<tisp_ae_(short_)?sensor_par_ctrls_update\(|\<tisp_ae_par_calc\(' "$T/init.c"; then
		echo "check_t41_ae_init_1709: tisp_ae_init calls an old copy"; return 1; fi
	python3 -I - "$T/init.c" <<'PY' || return 1
import re, sys
s = open(sys.argv[1]).read()
def die(m): print("check_t41_ae_init_1709: " + m); sys.exit(1)
a = s.find("t41ae_sensor_par_ctrls_update(channel, sensor_ctrl_main_storage);")
m = re.search(r"if \(info\[3\] == 1\) \{[^{}]*\}", s)
c = s.find("tisp_ae_init_par_calc(channel);"); d = s.find("t41ae_par_calc(channel);")
if a < 0 or c < 0 or d < 0: die("tisp_ae_init does not call the three functions of tx_isp_t41_ae_c.inc")
if not m or "t41ae_short_sensor_par_ctrls_update(channel, sensor_ctrl_main_storage);" not in m.group(0) or "memcpy(" not in m.group(0):
    die("the short-exposure limits do not run inside the info[3] == 1 block (stock 0x28f04)")
if s.count("t41ae_short_sensor_par_ctrls_update(") != 1: die("more than one short-exposure limits call")
if not a < m.start() < c < d: die("call order differs from stock (limits, short limits, init_par_calc, par_calc)")
PY
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for k in 1 2 3 4; do
		case $k in
		1) python3 -I -c 'import sys,re; s=open(sys.argv[1]).read(); print(re.sub(r"(memcpy\(\(void \*\)\(cache \+ 928\), \(void \*\)\(info\[0\] \+ 900\), 256\);\n)(\s*t41ae_short_sensor_par_ctrls_update\(channel, sensor_ctrl_main_storage\);\n)(\s*\}\n)", r"\1\3\2", s), end="")' "$f" > "$T/m.c";;
		2) sed 's/^    t41ae_par_calc(channel);$/    tisp_ae_par_calc(channel, 0);/' "$f" > "$T/m.c";;
		3) { cat "$f"; echo 'int64_t tisp_ae_par_calc(uint32_t channel, uint32_t unused)'; echo '{'; echo '}'; } > "$T/m.c";;
		4) sed 's/^    t41ae_sensor_par_ctrls_update(channel, sensor_ctrl_main_storage);$/    tisp_ae_sensor_par_ctrls_update(channel);/' "$f" > "$T/m.c";;
		esac
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ae_init_1709: mutant $k did not apply"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ae_init_1709: mutant $k survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_ae_init_1709: $n/4 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ae_init_1709: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_ae_limits_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-400}" 2>&1 | tail -1)
echo "$out" | grep -q 'mismatches 0/0/0/0/0 .*never run: -$' || { echo "check_t41_ae_init_1709: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 4 7 10 11; do
		python3 "$K/oracle_t41_ae_limits_539r.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 30 --mutate $k >/dev/null 2>&1 || { echo "check_t41_ae_init_1709: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_ae_init_1709: oracle ok ($out)"
