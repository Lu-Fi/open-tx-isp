#!/bin/sh
# check_t31_ae0_luma.sh [--mutate]   (openimp #1928)
# T31 ae0_tune2 luma phase (driver/t31/tx_isp_tuning.c ae0_tune2_luma) against the instructions of the stock
# tx-isp-t31.ko ae0_tune2 (0x50de8, 0x50e34..0x50eec) in Unicorn: tools/ko_emu/oracle_t31_ae0_luma.py.  Proves the
# two deltas the T31 self oracles (ae0tune, aesp1126, flk1161) apply to their old trees with ae0tune2.basepatch:
# no FIFO fill on the first frame (#1473) and the FIFO mean on a first frame that is already stable (#1928).
# --mutate: every source mutation of ae0_tune2_luma must be detected ("depth > 16" is not listed: equivalent, the extra
# word 15 - 16 = -1 has weight 0).
# Needs T31_OEM_KO, T31_CC (else T33_CC / T40_CC), python3 unicorn + pyelftools; SKIP without (error with
# T40_ORACLE_STRICT=1).
n=check_t31_ae0_luma; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$H/..; CC=${T31_CC:-${T33_CC:-${T40_CC:-}}}
if [ ! -s "${T31_OEM_KO:-}" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: SKIP (T31_OEM_KO / T31_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
# obj DIR OUT: ae0luma.c with ae0_tune2_luma of DIR/tx_isp_tuning.c
obj() {
	mkdir -p "$W/inc" && python3 "$H/t31_binoracle/extract.py" "$1/tx_isp_tuning.c" "$W/inc/t31_extract.h" ae0_tune2_luma &&
		"$H/t33_binoracle/build_emu.sh" "$CC" "$H/t31_binoracle/ae0luma.c" "$2" "$W/inc"
}
obj "$R/driver/t31" "$W/o.o" || { echo "$n: FAIL build"; exit 1; }
python3 "$R/tools/ko_emu/oracle_t31_ae0_luma.py" "$T31_OEM_KO" "$W/o.o" --n "${N:-4000}" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0; mkdir -p "$W/m"
	while IFS= read -r m; do
		python3 - "$m" "$R/driver/t31/tx_isp_tuning.c" "$W/m/tx_isp_tuning.c" <<'PY' || { echo "$n: mutation does not apply exactly once: $m"; exit 1; }
import sys
a, b = sys.argv[1].split('|', 1); t = open(sys.argv[2]).read()
i = t.index('static uint32_t ae0_tune2_luma('); j = t.index('\n}\n', i); f = t[i:j]
if f.count(a) != 1: sys.exit(1)
open(sys.argv[3], 'w').write(t[:i] + f.replace(a, b) + t[j:])
PY
		obj "$W/m" "$W/m.o" 2>/dev/null || { echo "$n: mutation does not build: $m"; exit 1; }
		if python3 "$R/tools/ko_emu/oracle_t31_ae0_luma.py" "$T31_OEM_KO" "$W/m.o" --n "${MUT_N:-1500}" --quiet > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
    if (IspAeFlag == 1)|    if (IspAeFlag != 0)
        ftune_wmeans_state = t->stable != 1;|        ftune_wmeans_state = 1;
        ftune_wmeans_state = t->stable != 1;|        ftune_wmeans_state = t->stable != 0;
    else if (t->stable == 1)|    else if (t->stable != 0)
        ftune_wmeans_state = 0;|        ftune_wmeans_state = 2;
    if (ftune_wmeans_state == 1) {|    if (ftune_wmeans_state != 0) {
    if (ftune_wmeans_state == 1) {|    if (IspAeFlag == 1 || ftune_wmeans_state == 1) {
    ae0_ev_fifo[14] = t->sample;|    ae0_ev_fifo[14] = t->sample; if (IspAeFlag == 1) for (i = 0; i < 15; i++) ae0_ev_fifo[i] = t->sample;
    for (i = 1; i < 15; i++)|    for (i = 2; i < 15; i++)
        if (depth == 0)|        if (depth == 99)
            depth = 15;|            depth = 14;
            depth = 1;|            depth = 2;
            sum_wv += (i + 1) * ae0_ev_fifo[i];|            sum_wv += i * ae0_ev_fifo[i];
            sum_w += i + 1;|            sum_w += i;
    return luma ? luma : 1;|    return luma;
MUT
	echo "$n: $k/$k source mutations killed"
fi
echo "$n: PASS"
