#!/bin/sh
# openimp #539 (translator E): the rewritten T23 AE OEM-layer functions in driver/t23/tx_isp_t23_ae_oem.inc match
# the vendor tx-isp-t23.ko on the states of tools/ko_emu/oracle_t23_la_fn.py (all AE objects random, per-function
# state rules; call log, written words, v0).  t23_la_<fn>_vendor.crc = frozen vendor results (oracle --freeze,
# which also proves the compiled MIPS object against the vendor in Unicorn).  --mutate: every line of
# t23_la_fn_mutations.txt ("fn<TAB>sed expr") must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_ae_oem.inc
FNS="tiziano_ae_init_exp_th tisp_ae0_ctrls_update tisp_ae0_get_hist tisp_ae0_get_statistics tisp_ae0_process system_reg_write_ae fix_point_mult2_32 fix_point_mult3_32 fix_point_div_32 tisp_ae_g_luma AePweightCalculate"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
check() {	# check SRC FN
	python3 - "$1" "$T" "$2" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); T = sys.argv[2]; fn = sys.argv[3]
obj = []
for m in re.finditer(r'\{ 0x(1[49][0-9a-f]{6})u, (\d+)u, [^\n]*?&oem_(\w+) \+ 0', s):
    va = int(m.group(1), 16); obj.append((va >= 0x19000000, va & 0xffffff, m.group(3), int(m.group(2))))
obj.sort()
o = ""; t = "static const struct obj objs[] = {\n"; off = 0
for _, _, name, size in obj:		# the oracle's object order; packed, 8-byte aligned
    o += "#undef oem_%s\n#define oem_%s ((uint8_t *)(LO + %#x))\n" % (name, name, off)
    t += '\t{ "%s", %#x, %d },\n' % (name, off, size); off += (size + 7) & ~7
open(T + "/t23_la_fn_objs.inc", "w").write(o + t + "};\n")
def cut(start, name):		# from the start text to the end of the function LA_<name>
    d = s.index(start); e = s.index('\nLA_%s(uint32_t ' % name, d)
    return s[d:s.index('\n}\n', e) + 3]
START = {'tiziano_ae_init_exp_th': '/*\n * Exposure limit words:', 'tisp_ae0_ctrls_update': '/* ae_show_info words',
         'tisp_ae0_get_hist': '/* IspAeStatic words: the two 256-bin',
         'tisp_ae0_get_statistics': '/*\n * OEM tisp_ae0_get_statistics (vendor'}
c = "".join(l + "\n" for l in s.split("\n") if l.startswith("#define T23_AE_WORDS(") or l.startswith("#define T23_AE_VA("))
if fn == 'tisp_ae0_ctrls_update': c += cut(START['tiziano_ae_init_exp_th'], 'tiziano_ae_init_exp_th').split('/*\n * OEM tiziano_ae_init_exp_th')[0]
c += cut(START.get(fn, '/*\n * OEM %s (vendor' % fn), fn)
open(T + "/t23_la_fn.inc", "w").write(c)
PY
	case $2 in
	tisp_ae0_ctrls_update|tisp_ae0_process|system_reg_write_ae|tisp_ae_g_luma|AePweightCalculate) v=;;
	fix_point_*) v=-DFN_V1;;
	*) v=-DFN_VOID;;
	esac
	gcc -O1 -w -I"$T" -DFN=$2 -DFN_$2 $v -o "$T/h" t23_la_fn_host.c -lz
	"$T/h" "$(wc -l < t23_la_$2_vendor.crc)" > "$T/got.txt"
	cmp -s "$T/got.txt" t23_la_$2_vendor.crc || { echo "FAIL: T23 $2 differs from the vendor ($(diff "$T/got.txt" t23_la_$2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_la_fn $2: PASS ($(wc -l < t23_la_$2_vendor.crc) states)"
}
if [ "$1" = "--mutate" ]; then
	n=0
	while IFS='	' read -r fn m; do
		sed "$m" $SRC > "$T/m.inc"
		cmp -s $SRC "$T/m.inc" && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check "$T/m.inc" "$fn" > "$T/mut.log" 2>&1; then echo "FAIL: mutation survived: $fn $m"; exit 1; fi
		grep -q 'differs from the vendor' "$T/mut.log" || { echo "FAIL: mutation did not build: $fn $m"; cat "$T/mut.log"; exit 1; }
		n=$((n + 1))
	done < t23_la_fn_mutations.txt
	echo "t23_la_fn: $n/$n mutations killed"
else
	for fn in $FNS; do check $SRC $fn; done
fi
