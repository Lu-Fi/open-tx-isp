#!/bin/sh
# openimp #539 (translator E): the rewritten T23 ADR / defog OEM-layer functions in
# driver/t23/tx_isp_t23_adr_oem.inc match the vendor tx-isp-t23.ko on the states of
# tools/ko_emu/oracle_t23_ld_fn.py (both OEM blobs + the ADR / defog slice of tparams random, per-function state
# rules; call log, written words, v0).  t23_ld_<fn>_vendor.crc = frozen vendor results (oracle --freeze, which also
# proves the compiled MIPS object against the vendor in Unicorn).  --mutate: every line of
# t23_ld_fn_mutations.txt ("fn<TAB>sed expr") must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_adr_oem.inc
ROD=../driver/t23/tx_isp_t23_ae_oem.inc
FNS="tiziano_adr_5x5_param tiziano_adr_params_refresh tisp_s_adr_str_internal tiziano_defog_params_refresh tiziano_defog_algorithm defog_3x3_5x5_params_init tisp_adr_set_params tiziano_adr_get_data"
T=$(mktemp -d); trap 'rm -rf $T' EXIT
grep -m1 '^static const uint8_t oem_rodata\[' $ROD > $T/t23_ld_fn_rodata.inc
grep -m1 '^static const char oemd_str_4680\[' $SRC >> $T/t23_ld_fn_rodata.inc
check() {	# check SRC FN
	python3 - "$1" $T/t23_ld_fn.inc "$2" <<'PY'
import sys
s = open(sys.argv[1]).read(); fn = sys.argv[3]
def cut(start, name):		# from the start text to the end of the function LD_<name>
    d = s.index(start); e = s.index('\nLD_%s(uint32_t ' % name, d)
    return s[d:s.index('\n}\n', e) + 3]
START = {'tiziano_adr_5x5_param': '/* tiziano_adr_5x5_param: vendor addresses of its data */',
         'tisp_s_adr_str_internal': '/* strength above neutral:', 'defog_3x3_5x5_params_init': '#define T23_DEFOG35_CENT3_ENTRIES'}
d = s.index('/*\n * Words of the OEM ADR / defog data by vendor')
o = s[d:s.index('static noinline uint64_t LD_tiziano_adr_init(', d)]	# accessors + block loader
if fn == 'tiziano_adr_5x5_param': o += cut('#define T23_ADR_5X5_DIST_STEP', 'tiziano_adr_5x5_param_distance')
if fn == 'tisp_adr_set_params':		# its register writer lives with tiziano_adr_params_init
    d = s.index('/* registers reg, reg + 4, ... = p[i] | p[i + 1] << 16'); o += s[d:s.index('\n}\n', d) + 3]
o += cut(START.get(fn, '/*\n * OEM %s (vendor tx-isp-t23.ko' % fn), fn)
open(sys.argv[2], 'w').write(o)
PY
	v=; case $2 in tisp_s_adr_str_internal|tisp_adr_set_params) v=-DFN_VOID;; esac
	gcc -O1 -w -I$T -DFN=$2 -DFN_$2 $v -o $T/h t23_ld_fn_host.c -lz
	$T/h "$(wc -l < t23_ld_$2_vendor.crc)" > $T/got.txt
	cmp -s $T/got.txt t23_ld_$2_vendor.crc || { echo "FAIL: T23 $2 differs from the vendor ($(diff $T/got.txt t23_ld_$2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_ld_fn $2: PASS ($(wc -l < t23_ld_$2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while IFS='	' read -r fn m; do
		sed "$m" $SRC > $T/m.inc
		cmp -s $SRC $T/m.inc && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.inc "$fn" > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $fn $m"; exit 1; fi
		grep -q 'differs from the vendor' $T/mut.log || { echo "FAIL: mutation did not build: $fn $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < t23_ld_fn_mutations.txt
	echo "t23_ld_fn: $n/$n mutations killed"
else
	for fn in $FNS; do check $SRC $fn; done
fi
