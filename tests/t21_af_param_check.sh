#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 tisp_af_param_array_get/_set (L_tisp_af_param_array_get/_set in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x2f2e0 / 0x2f484 on the states of t21_af_param_cases.py
# (ids 385..413 incl. unknown ones, block copy, length store, AF register rewrite, the vendor log texts).  t21_af_param_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_af_param.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_af_param_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_af_param.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('static const char t21_af_param_id_msg[]')
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', s.index('static noinline uint64_t L_tisp_af_param_array_set(', a)) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_af_param_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_af_param_vendor.crc || { echo "FAIL: T21 tisp_af_param_array_get/_set differs from the vendor ($(diff $T/got.txt t21_af_param_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_af_param: PASS ($(wc -l < t21_af_param_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tcase 405: \*len = 20; return AFParam_Tilt;/\tcase 405: *len = 16; return AFParam_Tilt;/
s/\tcase 407: \*len = 12; return AFParam_Fv;/\tcase 407: *len = 12; return AFParam_FvWmean;/
s/\tt21_lift_call5(L_tiziano_af_set_regs, 0, 0, 0, 0, 0);/\t;/
s/isp_printf(2, t21_af_param_id_msg, t21_af_param_get_fn, 670, id);/isp_printf(2, t21_af_param_id_msg, t21_af_param_get_fn, 671, id);/
s/\tmemcpy(blk, (const void \*)(uintptr_t)src, len);/\tmemcpy(blk, (const void *)(uintptr_t)src, len - 1);/
EOM
	echo "t21_af_param: 5/5 mutations killed"
else
	check $SRC
fi
