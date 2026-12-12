#!/bin/sh
# openimp #539 (de-lift worker Z): T21 OEM-layer entries that now run a readable C register writer of
# driver/t21/tx_isp_t21_recovered.c.  For every SPEC below: the L_* entry only calls the C function, and the C body
# matches the vendor tx-isp-t21.ko on the states of t21_regw_cases.py SPEC (t21_<SPEC>_vendor.crc = frozen vendor
# results of tools/ko_emu/oracle_t21_regw.py --freeze, which also proves our compiled object in Unicorn).
# --mutate: the guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t21/tx_isp_t21_recovered.c
OEM=../driver/t21/tx_isp_t21_adr_oem.inc
T=$(mktemp -d); trap 'rm -rf $T' EXIT
# SPEC C-function blocks
SPECS='adr_params_init tiziano_adr_params_init'
check() { # src spec fn
	python3 - "$1" $OEM "$3" $T/t21_regw.inc "$2" <<'PY'
import sys
sys.path.insert(0, '.')
from t21_regw_cases import SPECS
s = open(sys.argv[1]).read(); o = open(sys.argv[2]).read(); fn = sys.argv[3]
a = o.index('static noinline uint64_t L_%s(' % fn); body = o[a:o.index('\n}\n', a)]
if 'return (uint32_t)%s();' % fn not in body: sys.exit('FAIL: L_%s does not run %s()' % (fn, fn))
a = s.index('int32_t %s(void)\n{' % fn)
open(sys.argv[4], 'w').write(s[a:s.index('\n}\n', a) + 3])
open(sys.argv[4] + '.blocks', 'w').write(' '.join('X(%s, %d)' % b for b in SPECS[sys.argv[5]]))
PY
	python3 t21_regw_cases.py "$2" 1000 539 > $T/cases.txt
	gcc -O1 -w -Wno-error=incompatible-pointer-types -no-pie -I$T "-DREGW_FN=$3" "-DREGW_BLOCKS=$(cat $T/t21_regw.inc.blocks)" -o $T/h t21_regw_host.c -lz
	$T/h < $T/cases.txt > $T/got.txt
	cmp -s $T/got.txt t21_$2_vendor.crc || { echo "FAIL: T21 $3 differs from the vendor ($(diff $T/got.txt t21_$2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t21_regw $2: PASS ($(wc -l < t21_$2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while read -r spec fn m; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c $spec $fn > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done <<'EOM'
adr_params_init tiziano_adr_params_init s/	system_reg_write(0xa7c, map\[10\]);/	system_reg_write(0xa7c, map[9]);/
adr_params_init tiziano_adr_params_init s/		((const uint32_t \*)param_adr_centre_w_dis_array)\[30\]);/		((const uint32_t *)param_adr_centre_w_dis_array)[29]);/
adr_params_init tiziano_adr_params_init s/		system_reg_write(0xe10, ctp\[3\]);/		system_reg_write(0xe10, ctp[2]);/
EOM
	echo "t21_regw: $n/$n mutations killed"
else
	echo "$SPECS" | while read -r spec fn; do check $SRC $spec $fn || exit 1; done
fi
