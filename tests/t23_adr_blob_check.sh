#!/bin/sh
# openimp #539 (de-lift worker Z6): the rewritten T23 ADR OEM-layer functions in driver/t23/tx_isp_t23_adr_oem.inc
# match the vendor tx-isp-t23.ko on the states of tools/ko_emu/oracle_t23_adr_blob.py (both OEM blobs random,
# control words 0 / 1 / random; register writes, written words, v0).  t23_adr_<fn>_vendor.crc = frozen vendor
# results (oracle --freeze, which also proves the compiled MIPS object against the vendor in Unicorn with every
# vendor instruction run).  --mutate: every line of t23_adr_blob_mutations.txt ("fn<TAB>sed expr") must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_adr_oem.inc
FNS="tiziano_adr_params_init tiziano_defog_params_init"
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {	# check SRC FN
	python3 - "$1" $T/t23_adr_blob.inc $FNS <<'PY'
import sys
s = open(sys.argv[1]).read(); o = ""
for fn in sys.argv[3:]:		# every rewritten block, in file order (later blocks use the macros of the first)
    d = s.index('/*\n * OEM %s (vendor tx-isp-t23.ko' % fn)
    e = s.index('static noinline uint64_t LD_%s(uint32_t r_a0, uint32_t r_a1, uint32_t r_a2, uint32_t r_a3, uint32_t csp)\n{' % fn, d)
    o += s[d:s.index('\n}\n', e) + 3]
open(sys.argv[2], 'w').write(o)
PY
	gcc -O1 -w -I$T -o $T/h t23_adr_blob_host.c -lz
	$T/h "$2" "$(wc -l < t23_adr_$2_vendor.crc)" > $T/got.txt
	cmp -s $T/got.txt t23_adr_$2_vendor.crc || { echo "FAIL: T23 $2 differs from the vendor ($(diff $T/got.txt t23_adr_$2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_adr_blob $2: PASS ($(wc -l < t23_adr_$2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while IFS='	' read -r fn m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc "$fn" > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_adr_blob_mutations.txt
	echo "t23_adr_blob: $n/$n mutations killed"
else
	for fn in $FNS; do check $SRC $fn; done
fi
