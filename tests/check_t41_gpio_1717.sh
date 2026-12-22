#!/bin/sh
# check_t41_gpio_1717.sh [--mutate]   (openimp #1717, T41 follow-up of #1710)
# Stock tx-isp-t41.ko (a7149dfe) switches GPIOs frame-synchronously: tx_isp_unlocked_ioctl 0xc004548e / 0xc004548f
# (tx_isp_set_gpio_init / _sta, 0x147f8 / 0x16128) copies 42 bytes and sends them as 0x100000c / 0x100000d through
# sd->notify to vic_core_ops_ioctl, and isp_vic_interrupt_service_routine applies an armed table once on frame done
# (0x4cd4..0x4d54).  Our module answered both ioctls 0 without effect and had no frame-done GPIO step.
# Source guard on driver/t41/tx_isp_t41_recovered.c; behaviour proof tools/ko_emu/oracle_t41_gpio_1717.py when
# T41_OEM_KO and T41_RECOVERED_O are set (else SKIP); --mutate: source mutants must fail, and with T41_KBUILD_CMD
# set one behaviour mutant (the GPIO step does not disarm the table) must fail the oracle.
set -e
cd "$(dirname "$0")"
SRC=../driver/t41/tx_isp_t41_recovered.c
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
f = body('int64_t isp_vic_interrupt_service_routine(uintptr_t a0, uint32_t a1, uint32_t a2)\n{')
if not re.search(r'complete\(&globe_wait_attr\.comp\);\s*if \(\*\(uint32_t \*\)\(vic \+ 0x400\)\) \{', f):
    bad.append('ISR: no frame-done GPIO step after the VIC-done completion')
if not re.search(r'\*\(uint32_t \*\)\(vic \+ 0x400\) = 0;\s*for \(i = 0; i != 10 && g\[i\] != 0xff; i\+\+\) \{', f):
    bad.append('ISR: GPIO step not one-shot / not 10 entries ending at 0xff')
if not re.search(r'private_gpio_direction_output\(g\[i\], g\[i \+ 10\]\);\s*if \(ret < 0\) \{[^}]*break;', f):
    bad.append('ISR: GPIO step does not stop at the first error')
f = body('int64_t tx_isp_unlocked_ioctl(uintptr_t a0, uint32_t a1, uint32_t a2)\n{')
if not re.search(r'if \(a1 == 0xc004548eU \|\| a1 == 0xc004548fU\)\s*return t41_ioctl_gpio\(a0, a1 == 0xc004548eU, a2\);', f):
    bad.append('ioctl: 0xc004548e/f not handled')
f = body('static int t41_ioctl_gpio(uintptr_t file, bool init, uint32_t user_arg)\n{')
if 'private_copy_from_user(gpio, (const void __user *)(uintptr_t)user_arg, 42)' not in f: bad.append('ioctl: not 42 bytes')
if 'return notify(sd, init ? 0x0100000cU : 0x0100000dU, (uintptr_t)gpio);' not in f: bad.append('ioctl: not sent as 0x100000c / 0x100000d')
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
oracle() {
	[ -r "${T41_OEM_KO:-}" ] && [ -r "${T41_RECOVERED_O:-}" ] || { echo "check_t41_gpio_1717: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O missing)"; return 0; }
	python3 ../tools/ko_emu/oracle_t41_gpio_1717.py "$T41_OEM_KO" "$T41_RECOVERED_O" --n 1500 > $T/o.log 2>&1 || { tail -6 $T/o.log; echo "FAIL: GPIO ioctl / frame-done step differs from the vendor (oracle)"; return 1; }
	tail -1 $T/o.log
}
oracle_mutant() {
	[ -r "${T41_OEM_KO:-}" ] && [ -r "${T41_KBUILD_CMD:-}" ] || { echo "check_t41_gpio_1717: oracle mutant SKIP (T41_OEM_KO / T41_KBUILD_CMD missing)"; return 0; }
	python3 - $SRC $T/om.c <<'PY'
import sys
s = open(sys.argv[1]).read()
a = '            *(uint32_t *)(vic + 0x400) = 0;\n'
if s.count(a) != 1: sys.exit("FAIL: oracle mutation does not apply")
open(sys.argv[2], 'w').write(s.replace(a, '', 1))
PY
	sh ./t41_recovered_o.sh $T/om.o $T/om.c > $T/omb.log 2>&1 || { echo "FAIL: oracle mutant does not build"; tail -5 $T/omb.log; return 1; }
	if python3 ../tools/ko_emu/oracle_t41_gpio_1717.py "$T41_OEM_KO" $T/om.o --n 300 > $T/om.log 2>&1; then echo "FAIL: oracle mutant survived (table not disarmed)"; return 1; fi
	grep -q ' mismatches' $T/om.log || { echo "FAIL: oracle mutant did not run"; tail -3 $T/om.log; return 1; }
	echo "check_t41_gpio_1717: oracle mutant killed"
}
if [ "$1" = "--mutate" ]; then
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	k=0
	for m in 's/^        if (\*(uint32_t \*)(vic + 0x400)) {$/        if (0) {/' \
		 's/^            \*(uint32_t \*)(vic + 0x400) = 0;$/            ;/' \
		 's/for (i = 0; i != 10 \&\& g\[i\] != 0xff; i++) {/for (i = 0; i != 10; i++) {/' \
		 '/t41_1139_282, t41_1139_283, 959/,/^                    break;$/{/^                    break;$/d}' \
		 's/if (a1 == 0xc004548eU || a1 == 0xc004548fU)   \/\* #1717/if (a1 == 0xc004548eU)   \/* #1717/' \
		 's/return notify(sd, init ? 0x0100000cU : 0x0100000dU, (uintptr_t)gpio);/return notify(sd, init ? 0x0100000dU : 0x0100000cU, (uintptr_t)gpio);/'; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > /dev/null 2>&1; then echo "FAIL: mutant survived: $m"; exit 1; fi
		k=$((k + 1))
	done
	echo "check_t41_gpio_1717: $k source mutants killed"
	oracle_mutant
	exit 0
fi
check $SRC
oracle
echo "check_t41_gpio_1717: OK"
