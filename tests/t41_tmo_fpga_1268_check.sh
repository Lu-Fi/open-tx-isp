#!/bin/sh
# openimp #1268: T41 tisp_tmo_fpga = stock tx-isp-t41.ko 4bf4e6fb 0x68990: kernel selection (mode 1 constant
# tables, mode 2 adaptive per-tile tables, t41_tmo_select_kernels in tx_isp_t41_tmo_map.h), then the local
# histogram filter (t41_tmo_map) into statYOut, statYOut copied to statYNumLast.  Guards:
# 1) source: tisp_tmo_fpga runs select + map + the 15000-byte copy, no lifted stack stub left; t41_tmo_frame runs
#    the selection before the map; the map variants accept mode 2 (table mode) and still reject mode 3;
# 2) host: the selection on fixed inputs (mode 2 checksum, border copy, mode 1 fill, mode 0 untouched);
# 3) stock oracle (T41_OEM_KO = tx-isp-t41.ko 4bf4e6fb + python3 unicorn/pyelftools): tools/ko_emu/
#    oracle_t41_tmo_select_1268.py, Unicorn run of the stock entry up to its first MXU3 word, else SKIP.
# --mutate: source mutations must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	b=$(fn "$1/tx_isp_t41_recovered.c" 'int32_t tisp_tmo_fpga(uint32_t channel)')
	[ -n "$b" ] || { echo "t41_tmo_fpga_1268: tisp_tmo_fpga not found"; return 1; }
	echo "$b" | grep -q 'scratch\[\|row_counts\|t41_ro_tmo_fpga_11932' && { echo "t41_tmo_fpga_1268: lifted entry stub left"; return 1; }
	for l in 't41_tmo_select_kernels(params, geometry[22], sums, counts);' 'previous, fstFrameFlag[0] != 0, out);' \
		'memcpy(previous, out, T41_TMO_SAMPLES * sizeof(*out));'; do
		echo "$b" | grep -qF "$l" || { echo "t41_tmo_fpga_1268: tisp_tmo_fpga lacks: $l"; return 1; }
	done
	fb=$(fn "$1/tx_isp_t41_recovered.c" 'static int t41_tmo_frame(uint32_t ev, uint32_t gain, uint32_t sequence)')
	echo "$fb" | grep -qF 't41_tmo_select_kernels(params, shift, sums, counts);' || { echo "t41_tmo_fpga_1268: t41_tmo_frame does not select the kernels"; return 1; }
	for h in tx_isp_t41_tmo_map.h tx_isp_t41_tmo_mxu3.h; do
		grep -q 'p\[\(0x1739\|T41_TMO_P_MODE\)\] > 1' "$1/$h" && { echo "t41_tmo_fpga_1268: $h still rejects mode 2"; return 1; }
		grep -q 'mode = p\[\(0x1739\|T41_TMO_P_MODE\)\];' "$1/$h" && { echo "t41_tmo_fpga_1268: $h uses mode 2 as the constant mode"; return 1; }
	done
	return 0
}
src "$D" || exit 1
CC=${CC:-cc}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
$CC -std=gnu99 -O2 -Wall -Wextra -Werror -I"$D" -o "$T/h" "$H/t41_tmo_select_1268_host.c" || { echo "t41_tmo_fpga_1268: host build"; exit 1; }
"$T/h" || { echo "t41_tmo_fpga_1268: host FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	mkdir -p "$T/d"; cp "$D"/*.h "$D/tx_isp_t41_recovered.c" "$T/d/"
	for m in 'tx_isp_t41_recovered.c@t41_tmo_select_kernels(params, shift, sums, counts);@(void)shift;' \
		 'tx_isp_t41_tmo_map.h@p[T41_TMO_P_RADIUS] > 4 || p[T41_TMO_P_MODE] > 2@p[T41_TMO_P_RADIUS] > 4 || p[T41_TMO_P_MODE] > 1' \
		 'tx_isp_t41_recovered.c@memcpy(previous, out, T41_TMO_SAMPLES * sizeof(*out));@(void)previous;'; do
		f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
		python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); open(p, "w").write(s.replace(a, b, 1))' "$T/d/$f" "$from" "$to"
		cmp -s "$D/$f" "$T/d/$f" && { echo "t41_tmo_fpga_1268: mutation did not apply: $from"; exit 1; }
		src "$T/d" >/dev/null && { echo "t41_tmo_fpga_1268: mutation survived: $from"; exit 1; }
		cp "$D/$f" "$T/d/$f"
	done
	echo "t41_tmo_fpga_1268: 3/3 source mutations caught"
fi
if [ -r "${T41_OEM_KO:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	$CC -O2 -shared -fPIC -I"$D" -o "$T/sel.so" "$H/t41_tmo_select_1268_shim.c"
	python3 "$H/../tools/ko_emu/oracle_t41_tmo_select_1268.py" "$T41_OEM_KO" "$T/sel.so" --n 100 | tail -1 \
		|| { echo "t41_tmo_fpga_1268: FAIL (stock oracle)"; exit 1; }
else
	echo "t41_tmo_fpga_1268: stock oracle SKIP (T41_OEM_KO / unicorn)"
fi
echo "t41_tmo_fpga_1268: PASS"
