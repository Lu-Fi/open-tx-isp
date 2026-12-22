#!/bin/sh
# openimp #1435 (beyond vendor, user OK 2026-12-15): states where the vendor read knot[-1] are listed with our knot-0 result in t21_subsec_1435.txt (crc_cmp_1435.py).
# openimp #539 (de-lift worker Z): the rewritten T21 subsection (L_subsection in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x12d44 on the states of t21_subsec_cases.py
# (the four split points via subsection_map and the inverse curve incl. the no-knot fallback, clamp below 4095).  t21_subsec_vendor.crc = frozen vendor results (tools/ko_emu/oracle_t21_subsec.py --freeze, which
# also proves the compiled MIPS object against the vendor in Unicorn).  The bin index is clamped to the 512 bins
# (openimp #1434, beyond vendor; the 4091..4094 tail states all read bins[512] and are in the skip list): the states of t21_subsec_skip.txt (vendor reads outside the bins) are not frozen; ours must complete on them.  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_subsec_cases.py 1000 539 > $T/all.txt
awk 'NR == FNR { k[$1 + 1] = 1; next } !(FNR in k)' t21_subsec_skip.txt $T/all.txt > $T/cases.txt
check() {
	python3 - "$1" $T/t21_subsec.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
def cut(start, fn=None):
    a = s.index(start); return s[a:s.index('\n}\n', s.index(fn, a) if fn else a) + 3]
open(sys.argv[2], 'w').write('\n'.join([
    cut('static __always_inline uint32_t t21_lift_call5('),
    cut('static __attribute__((optimize("O2"))) noinline uint64_t L_fix_point_div_32(uint32_t, uint32_t'),
    cut('static __attribute__((optimize("O2"))) uint64_t L_fix_point_mult2_32('),
    cut('/* Q-format helpers of the stock math library (lifted), q = fraction bits. */', 'static noinline uint64_t L_subsection_map('),
    cut('/*\n * Inverse of the ADR curve', 'static noinline uint64_t L_subsection(')]))
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_subsec_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	python3 crc_cmp_1435.py $T/got.txt t21_subsec_vendor.crc t21_subsec_1435.txt "T21 subsection" || return 1
	# openimp #1434 (beyond vendor): states where the stock reads outside the bins, twice (bins at the end / the start
	# of a page between PROT_NONE pages): the clamped index must not fault
	awk 'NR == FNR { k[$1 + 1] = 1; next } FNR in k' t21_subsec_skip.txt $T/all.txt > $T/skip.txt
	cat $T/skip.txt $T/skip.txt > $T/skip2.txt
	$T/h guard < $T/skip2.txt > $T/g.txt 2>/dev/null && [ "$(wc -l < $T/g.txt)" = "$(wc -l < $T/skip2.txt)" ] ||
		{ echo "FAIL: T21 subsection differs from the vendor guard: bin index not clamped (#1434)"; return 1; }
	# the clamp itself, also below 0 (no frozen state indexes below the first bin): extracted and run on edge values
	python3 - "$1" $T/clamp.c <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('#define T21_ADR_NBINS'); b = s.index('\n}\n', a) + 3
main = ('\nint main(void) { int32_t v[] = { -2147483647 - 1, -1000000, -1, 0, 1, 511, 512, 513, 1000000, 2147483647 };\n'
	'\tint32_t w[] = { 0, 0, 0, 0, 1, 511, 511, 511, 511, 511 }; int i, r = 0;\n'
	'\tfor (i = 0; i < 10; i++) if (t21_adr_bin_idx(v[i]) != w[i]) { printf("idx %d -> %d\\n", v[i], t21_adr_bin_idx(v[i])); r = 1; }\n'
	'\treturn r; }\n')
open(sys.argv[2], 'w').write('#include <stdint.h>\n#include <stdio.h>\n' + s[a:b] + main)
PY
	gcc -O1 -w -o $T/clamp $T/clamp.c && $T/clamp ||
		{ echo "FAIL: T21 subsection differs from the vendor guard: bin index clamp wrong (#1434)"; return 1; }
	echo "t21_subsec: PASS ($(wc -l < t21_subsec_vendor.crc) states, $(wc -l < $T/skip.txt) out-of-bins states clamped)"
}
if [ "$1" = "--mutate" ]; then
	# the unmutated source must pass first: a crashing harness "kills" every mutant
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tout\[8\] = 4095;/\tout[8] = 4094;/
s/\tm1 = T21_ADR_MAP(5000, /\tm1 = T21_ADR_MAP(5001, /
s/#define T21_ADR_ROUND(v) t21_fp_asr((uint32_t)(v) + 512, q)/#define T21_ADR_ROUND(v) t21_fp_asr((uint32_t)(v) + 511, q)/
s/T21_ADR_ROUND(t21_fp_div(q, (int32_t)((uint32_t)m2 + (uint32_t)m1), 2)));/T21_ADR_ROUND(t21_fp_div(q, (int32_t)((uint32_t)m2 + (uint32_t)m2), 2)));/
s/\t\tif (y < knot_y\[i\]) {/\t\tif (y <= knot_y[i]) {/
s/mapped = (int32_t)out_q;/mapped = 0;/
s/\treturn idx < 0 ? 0 : idx > T21_ADR_NBINS - 1 ? T21_ADR_NBINS - 1 : idx;/\treturn idx;/
s/idx > T21_ADR_NBINS - 1 ? T21_ADR_NBINS - 1 : idx;/idx > T21_ADR_NBINS ? T21_ADR_NBINS : idx;/
s/return idx < 0 ? 0 :/return idx < 0 ? idx :/
EOM
	echo "t21_subsec: 9/9 mutations killed"
else
	check $SRC
fi
