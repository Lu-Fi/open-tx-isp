#!/bin/sh
# openimp #539 (translator E): the rewritten T23 AE OEM-layer functions in driver/t23/tx_isp_t23_ae_oem.inc match
# the vendor tx-isp-t23.ko on the states of tools/ko_emu/oracle_t23_la_fn.py (all AE objects random, per-function
# state rules; call log, written words, v0).  t23_la_<fn>_vendor.crc = frozen vendor results (oracle --freeze,
# which also proves the compiled MIPS object against the vendor in Unicorn).  --mutate: every line of
# t23_la_fn_mutations.txt ("fn<TAB>sed expr") must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_ae_oem.inc
FNS="tiziano_ae_init_exp_th tisp_ae0_ctrls_update tisp_ae0_get_hist tiziano_ae_init tisp_ae0_process_impl"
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
         'tisp_ae0_get_hist': '/* IspAeStatic words: the two 256-bin', 'tiziano_ae_init': '/* tisp_ae_hist: 1044 bytes of bins',
         'tisp_ae0_process_impl': '/* ae_show_info words: reported exposure value'}
c = "".join(l + "\n" for l in s.split("\n") if l.startswith("#define T23_AE_WORDS(") or l.startswith("#define T23_AE_VA("))
if fn == 'tisp_ae0_ctrls_update': c += cut(START['tiziano_ae_init_exp_th'], 'tiziano_ae_init_exp_th').split('/*\n * OEM tiziano_ae_init_exp_th')[0]
if fn == 'tisp_ae0_process_impl': c += cut(START['tiziano_ae_init'], 'tiziano_ae_init').split('/*\n * Caller stack handed to the callees: four')[0]
c += cut(START[fn], fn)
open(T + "/t23_la_fn.inc", "w").write(c)
PY
	v=-DFN_VOID; case $2 in tisp_ae0_ctrls_update|tiziano_ae_init|tisp_ae0_process_impl) v=;; esac
	gcc -O1 -w -I"$T" -DFN=$2 -DFN_$2 $v -o "$T/h" t23_la_fn_host.c -lz
	[ -s t23_la_$2_vendor.crc ] || { echo "FAIL: T23 $2: no frozen vendor states (t23_la_$2_vendor.crc missing or empty)"; return 1; }
	"$T/h" "$(wc -l < t23_la_$2_vendor.crc)" > "$T/got.txt"
	cmp -s "$T/got.txt" t23_la_$2_vendor.crc || { echo "FAIL: T23 $2 differs from the vendor ($(diff "$T/got.txt" t23_la_$2_vendor.crc | grep -c '^<') states)"; return 1; }
	echo "t23_la_fn $2: PASS ($(wc -l < t23_la_$2_vendor.crc) states)"
}
depth() {	# depth SRC: openimp #1704, a delay-line depth outside 0..8 acts like the bound (beyond vendor)
	check "$1" tisp_ae0_process_impl > /dev/null || return 1
	for m in 1 2; do
		gcc -O1 -w -I"$T" -DFN=tisp_ae0_process_impl -DFN_tisp_ae0_process_impl -DDEPTH_1704=$m -o "$T/d$m" t23_la_fn_host.c -lz
		(ulimit -c 0; "$T/d$m" 600 x > "$T/d$m.txt") 2> /dev/null || return 1	# an unbounded depth may fault
	done
	[ "$(wc -l < "$T/d1.txt")" = 600 ] && cmp -s "$T/d1.txt" "$T/d2.txt"
}
if [ "$1" = "--depth" ]; then
	# the ae_show_info buffer is static: no allocation that can fail (stock: memset(NULL) after a failed kmalloc)
	sed -n '/^static noinline __attribute__((noipa)) void \*t23_aelift_kmalloc/,/^}/p' ../driver/t23/tx_isp_t23_ae_oem_glue.inc > "$T/km.txt"
	grep -q 't23_aelift_buf = t23_aelift_show;' "$T/km.txt" && ! grep -q 'k[zm]alloc(size' "$T/km.txt" ||
		{ echo "FAIL: T23 t23_aelift_kmalloc can fail again (openimp #1704)"; exit 1; }
	depth $SRC || { echo "FAIL: T23 AE delay-line depth outside 0..8 is not bounded (openimp #1704)"; exit 1; }
	n=0
	for m in 's/return depth > T23_AE_DELAY_MAX ? T23_AE_DELAY_MAX : depth;/return depth;/' \
		 's/^#define T23_AE_DELAY_MAX\t8$/#define T23_AE_DELAY_MAX\t9/' \
		 '/^static inline int32_t t23_ae_delay_depth/,/^}/s/^\t\treturn 0;$/\t\treturn depth;/' \
		 's/n = t23_ae_delay_depth((int32_t)\(T23_AE_WORDS(oem__exp_parameter)\[T23_AE_EXP_PARAM_SKIP\]\));/n = (int32_t)\1;/'; do
		sed "$m" $SRC > "$T/m.inc"
		cmp -s $SRC "$T/m.inc" && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if depth "$T/m.inc"; then echo "FAIL: mutation survived: $m"; exit 1; fi
		n=$((n + 1))
	done
	echo "t23_la_fn depth bound (openimp #1704): PASS (600 states, $n/$n mutations killed)"
elif [ "$1" = "--mutate" ]; then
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
