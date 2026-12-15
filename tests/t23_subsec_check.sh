#!/bin/sh
# openimp #1435 (beyond vendor, user OK 2026-12-15): states where the vendor read knot[-1] are listed with our knot-0 result in t23_subsec_1435.txt (crc_cmp_1435.py).
# openimp #539 (de-lift worker Z5): the rewritten T23 subsection (LD_subsection with LD_subsection_map in
# driver/t23/tx_isp_t23_adr_oem.inc) matches the vendor tx-isp-t23.ko 0x2a5fc on the states of t23_subsec_cases.py
# (the nine ADR section points from four map / inverse-curve rounds, the 4091..4094 tail) and clamps the bin index
# (openimp #1391, beyond vendor) on the states of t23_subsec_skip.txt.  t23_subsec_vendor.crc =
# frozen vendor results (tools/ko_emu/oracle_t23_subsec.py --freeze, which also proves the compiled MIPS object against
# the vendor in Unicorn with every vendor instruction run).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t23_subsec_cases.py 2000 539 t23_subsec_skip.txt > $T/cases.txt
check() {
	python3 - "$1" $T/t23_subsec.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
o = ''
for d0, f in (('/*\n * OEM subsection (vendor tx-isp-t23.ko 0x2a5fc', 'static noinline uint64_t LD_subsection(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{'),
              ('/*\n * OEM subsection_map (vendor tx-isp-t23.ko 0x2a390', 'static noinline uint64_t LD_subsection_map(uint32_t value, uint32_t base, uint32_t gain, uint32_t knot_x_addr, uint32_t csp)\n{')):
    d = s.index(d0); e = s.index(f, d); o += s[d:s.index('\n}\n', e) + 3]
open(sys.argv[2], 'w').write(o)
PY
	gcc -O1 -w -fwrapv -no-pie -I$T -o $T/h t23_subsec_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	python3 crc_cmp_1435.py $T/got.txt t23_subsec_vendor.crc t23_subsec_1435.txt "T23 subsection" || return 1
	# openimp #1391 (beyond vendor): the states where the stock reads outside the bins, twice (bins at the end /
	# the start of a page between PROT_NONE pages): the clamped index must not fault
	python3 t23_subsec_cases.py 2000 539 > $T/all.txt
	awk 'NR == FNR { k[$1 + 1] = 1; next } FNR in k' t23_subsec_skip.txt $T/all.txt > $T/skip.txt
	cat $T/skip.txt $T/skip.txt > $T/skip2.txt
	$T/h guard < $T/skip2.txt > $T/g.txt 2>/dev/null && [ "$(wc -l < $T/g.txt)" = "$(wc -l < $T/skip2.txt)" ] ||
		{ echo "FAIL: T23 subsection differs from the vendor guard: bin index not clamped (#1391)"; return 1; }
	echo "t23_subsec: PASS ($(wc -l < t23_subsec_vendor.crc) states, $(wc -l < $T/skip.txt) out-of-bins states clamped)"
}
if [ "$1" = "--mutate" ]; then
	# the unmutated source must pass first: a crashing harness "kills" every mutant (Z5 2026-12-12)
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_subsec_mutations.txt
	echo "t23_subsec: $n/$n mutations killed"
else
	check $SRC
fi
