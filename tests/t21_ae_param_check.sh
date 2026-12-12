#!/bin/sh
# openimp #539 (de-lift worker Z): the rewritten T21 tisp_ae_param_array_get/_set (L_tisp_ae_param_array_get/_set in
# driver/t21/tx_isp_t21_adr_oem.inc) matches the vendor tx-isp-t21.ko 0x2d73c / 0x2d8fc on the states of t21_ae_param_cases.py
# (all ids incl. unknown ones, block copy and length, read-only ids 19..21, deflicker LUT rebuild, length check
# after the copy, refresh triggers, the vendor log texts).  t21_ae_param_vendor.crc = frozen vendor results
# (tools/ko_emu/oracle_t21_ae_param.py --freeze, which also proves the compiled MIPS object against the vendor in
# Unicorn).  --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 t21_ae_param_cases.py 3000 539 > $T/cases.txt
check() {
	python3 - "$1" $T/t21_ae_param.inc <<'PY'
import sys
s = open(sys.argv[1]).read()
a = s.index('static const char t21_ae_param_id_msg[]')
open(sys.argv[2], 'w').write(s[a:s.index('\n}\n', s.index('static noinline uint64_t L_tisp_ae_param_array_set(', a)) + 3])
PY
	gcc -O1 -w -no-pie -I$T -o $T/h t21_ae_param_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_ae_param_vendor.crc || { echo "FAIL: T21 tisp_ae_param_array_get/_set differs from the vendor ($(diff $T/got.txt t21_ae_param_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_ae_param: PASS ($(wc -l < t21_ae_param_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	while read -r m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
	done <<'EOM'
s/\tcase 7: \*len = 40; return _ev_list;/\tcase 7: *len = 36; return _ev_list;/
s/\tif (id <= 18)$/\tif (id <= 19)/
s/\tif (id == 11) {/\tif (id == 10) {/
s/\tif (got != len) {/\tif (got != len \&\& got) {/
s/\ttrig = 1;$/\ttrig = 0;/
s/isp_printf(2, t21_ae_param_id_msg, t21_ae_param_get_fn, 2383, id);/isp_printf(2, t21_ae_param_id_msg, t21_ae_param_get_fn, 2384, id);/
EOM
	echo "t21_ae_param: 6/6 mutations killed"
else
	check $SRC
fi
