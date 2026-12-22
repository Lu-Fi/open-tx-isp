#!/bin/sh
# check_t31_framedone_1717.sh [--mutate]   (openimp #1717, T31 follow-up of #1710)
# Stock vic_framedone_irq_function (tx-isp-t31.ko 86b9235f 0x23ac): raw pipe on (+0x214) and stream off (+0x210)
# returns at once (0x23bc), else the bank count goes into VIC 0x300 and the GPIO table armed by 0xc00456e9 is applied
# once.  Ours ran the GPIO step also with the raw pipe on and the stream off.  The GPIO ioctls and the live call from
# the VIC ISR are #408 (tests/tx_isp_t31_gpio_test.c).
# Source guard on driver/t31/tx_isp_vic.c; behaviour proof tools/ko_emu/oracle_t31_framedone_1717.py when
# T31_OEM_KO and T31_VIC_O are set (else SKIP); --mutate: source mutants must fail, and with T31_KBUILD_CMD set the
# old early-return-free code must fail the oracle.
set -e
cd "$(dirname "$0")"
SRC=../driver/t31/tx_isp_vic.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" <<'PY' || return 1
import re, sys
s = open(sys.argv[1]).read()
def body(head):
    a = s.find(head)
    if a < 0: sys.exit("FAIL: %s not found" % head.split('(')[0])
    return re.sub(r'/\*.*?\*/', '', s[a:s.index('\n}\n', a)], flags=re.S)
bad = []
f = body('int vic_framedone_irq_function(struct tx_isp_vic_device *vic_dev)\n{')
if not re.search(r'if \(LIFT_LIKELY\(vic_dev->processing != 0\)\) \{\s*if \(vic_dev->stream_state == 0\)\s*return 0;', f):
    bad.append('framedone: no early return with the raw pipe on and the stream off')
if not re.search(r'if \(vic_gpio\.switch_state != 0\) \{', f): bad.append('framedone: no GPIO step')
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
	grep -q 'vic_framedone_irq_function(vic_dev);' ../driver/t31/tx_isp_module.c || { echo "FAIL: VIC ISR does not call vic_framedone_irq_function"; return 1; }
}
oracle() {
	[ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_VIC_O:-}" ] || { echo "check_t31_framedone_1717: oracle SKIP (T31_OEM_KO / T31_VIC_O missing)"; return 0; }
	python3 ../tools/ko_emu/oracle_t31_framedone_1717.py "$T31_OEM_KO" "$T31_VIC_O" --n 1500 > $T/o.log 2>&1 || { tail -6 $T/o.log; echo "FAIL: framedone differs from the vendor (oracle)"; return 1; }
	tail -1 $T/o.log
}
oracle_mutant() {
	[ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_KBUILD_CMD:-}" ] || { echo "check_t31_framedone_1717: oracle mutant SKIP (T31_OEM_KO / T31_KBUILD_CMD missing)"; return 0; }
	sed 's/^        if (vic_dev->stream_state == 0)$/        if (0)/' $SRC > $T/om.c
	cmp -s $SRC $T/om.c && { echo "FAIL: oracle mutation does not apply"; return 1; }
	sh ./t31_vic_o.sh $T/om.o $T/om.c > $T/omb.log 2>&1 || { echo "FAIL: oracle mutant does not build"; tail -5 $T/omb.log; return 1; }
	if python3 ../tools/ko_emu/oracle_t31_framedone_1717.py "$T31_OEM_KO" $T/om.o --n 300 > $T/om.log 2>&1; then echo "FAIL: oracle mutant survived (GPIO step with the stream off)"; return 1; fi
	grep -q ' mismatches' $T/om.log || { echo "FAIL: oracle mutant did not run"; tail -3 $T/om.log; return 1; }
	echo "check_t31_framedone_1717: oracle mutant killed"
}
if [ "$1" = "--mutate" ]; then
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	k=0
	for m in 's/^        if (vic_dev->stream_state == 0)$/        if (vic_dev->stream_state == 1)/' \
		 '/^        if (vic_dev->stream_state == 0)$/,/^            return 0;$/d' \
		 's/^    if (vic_gpio.switch_state != 0) {$/    if (0) {/'; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > /dev/null 2>&1; then echo "FAIL: mutant survived: $m"; exit 1; fi
		k=$((k + 1))
	done
	echo "check_t31_framedone_1717: $k source mutants killed"
	oracle_mutant
	exit 0
fi
check $SRC
oracle
echo "check_t31_framedone_1717: OK"
