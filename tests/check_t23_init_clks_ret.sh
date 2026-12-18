#!/bin/sh
# openimp #539 (T23 isp_subdev_init_clks): when clk_set_rate fails the stock function returns that error
# (tx-isp-t23.ko: move s1,v0 after the call, move v0,s1 at the exit).  The lift left the return value unset on this
# path (the object returned a stale stack slot).  Source guard: the failure branch assigns the clk_set_rate result
# to the return value before the unwind.  Behaviour proof: tools/ko_emu/oracle_t23_init_clks.py (Unicorn, vendor
# vs our object; run by hand with the vendor module).  --mutate: the guard must fail without the assignment.
set -e
cd "$(dirname "$0")"
SRC=${2:-../driver/t23}/tx_isp_t23_core.c
[ "$1" = "--mutate" ] || SRC=${1:-../driver/t23}/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
a = s.index('int isp_subdev_init_clks(void *sd, int32_t *clk_table)\n{'); f = s[a:s.index('\n}\n', a)]
f = re.sub(r'/\*.*?\*/', '', f, flags=re.S)
k = f.index('"Failed to set %s clock rate'); e = f.index('done_bytes = (uintptr_t)index << 2;', k)
m = re.search(r'\berr = private_clk_set_rate\(clk, rate\);', f)
if not m or not re.search(r'\bresult = \(int32_t \*\)\(intptr_t\)err;', f[k:e]) or not re.search(r'\breturn result;', f[e:]):
    sys.exit("FAIL: T23 isp_subdev_init_clks does not return the clk_set_rate error")
PY
}
if [ "$1" = "--mutate" ]; then
	check $SRC || exit 1
	sed '/result = (int32_t \*)(long)err;/d' $SRC > $T/m.c
	cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply"; exit 1; }
	if check $T/m.c > $T/mut.log 2>&1; then echo "FAIL: mutation survived"; exit 1; fi
	echo "check_t23_init_clks_ret: 1/1 mutations killed"
else
	check $SRC && echo "check_t23_init_clks_ret: OK"
fi
