#!/bin/sh
# openimp #1298: the mbus-code -> format-name switch of the lifted T23 isp_info_show.isra.1 selects the same $LCn
# string as the vendor tx-isp-t23.ko (0x6922c..0x695b4) for every code 0..65535. t23_info_show_1298_vendor.txt = the
# vendor result (Unicorn run of the vendor switch with the $LC relocations patched to 0x80000000+n; all codes not
# listed give $LC26). The 4 bnel arms at 0x69674 0x696a4 0x69910 0x69930 are text-checked. --mutate: guard must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 t23_info_show_1298_cut.py "$1" $T/h.c
	gcc -O0 -w -Wno-int-conversion -o $T/h $T/h.c
	$T/h | awk '$2!=26' > $T/got.txt
	cmp -s $T/got.txt t23_info_show_1298_vendor.txt || { echo "FAIL: switch differs from the vendor"; return 1; }
	n=$(awk '/static int32_t isp_info_show_isra_1\(uintptr_t ctx\)$/{f=1} f&&/branch likely, the delay slot/{c++} END{print c+0}' "$1")
	[ "$n" = 16 ] || { echo "FAIL: $n of 16 branch-likely arms restored"; return 1; }
	a=$(awk '/static int32_t isp_info_show_isra_1\(uintptr_t ctx\)$/{f=1} f&&/^    if \(val0 != val1\)$/{c++} END{print c+0}' "$1")
	b=$(awk '/static int32_t isp_info_show_isra_1\(uintptr_t ctx\)$/{f=1} f&&/^    if \(val1 != val0\)$/{c++} END{print c+0}' "$1")
	[ "$a $b" = "1 3" ] || { echo "FAIL: bnel arms $a $b (want 1 3)"; return 1; }
	echo "t23_info_show_1298: PASS (65536 codes, 16 arms)"
}
if [ "$1" = "--mutate" ]; then
	python3 - "$SRC" $T/m1.c <<'PY'
import sys,re
s=open(sys.argv[1]).read()
# mutation 1: a taken arm loses its condition (old lift behaviour: delay-slot value unconditional)
m=re.search(r'if \(val0 == val1\) \{\n *sv0 = \(uintptr_t \*\)&LC11;',s)
open(sys.argv[2],'w').write(s[:m.start()]+'if (0) {'+s[m.start()+len('if (val0 == val1) {'):])
PY
	if check $T/m1.c >/dev/null 2>&1; then echo "FAIL: mutation 1 survived"; exit 1; fi
	python3 - "$SRC" $T/m2.c <<'PY'
import sys,re
s=open(sys.argv[1]).read()
m=re.search(r'if \(val0 != val1\)\n +direction',s)
open(sys.argv[2],'w').write(s[:m.start()]+'if (val0 == val1)\n        direction'+s[m.end():])
PY
	if check $T/m2.c >/dev/null 2>&1; then echo "FAIL: mutation 2 survived"; exit 1; fi
	echo "t23_info_show_1298: 2/2 mutations killed"
else
	check $SRC
fi
