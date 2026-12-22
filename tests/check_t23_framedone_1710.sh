#!/bin/sh
# check_t23_framedone_1710.sh [--mutate]   (openimp #1710)
# Stock isp_vic_interrupt_service_routine (tx-isp-t23.ko 0x3124) runs vic_framedone_irq_function (0x2bbc) on every VIC
# frame done: raw pipe frame count into VIC 0x300 bits 16.., then the GPIO table that tx_isp_set_gpio_sta (ioctl
# 0xc00456e9 -> TX_ISP_EVENT_SET_GPIO_STATE) stored.  Source guard on driver/t23/tx_isp_t23_core.c:
#   1. the live VIC path helper t23_vic_irq_count calls vic_framedone_irq_function on frame done
#      (tests/check_t23_vic_irq_count_1705.sh pins the call count against the stock ISR);
#   2. regtrace_tx_isp_ioctl_body forwards 0xc00456e8 / 0xc00456e9 (42 bytes) as 0x2000017 / 0x2000018 to
#      vic_sensor_ops_ioctl (the stub tx_isp_unlocked_ioctl returned 0 and dropped them).
# Behaviour proof: tools/ko_emu/oracle_t23_framedone_1710.py (Unicorn, vendor vs our object) when T23_OEM_KO and
# T23_CORE_O are set (else SKIP); --mutate: source mutants must fail the guard, and with T23_KBUILD_CMD set one
# behaviour mutant (GPIO step dropped on the raw pipe, the old lift) must fail the oracle.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
. ./oracle_local_defaults.sh
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(head):
    a = s.find(head)
    if a < 0: sys.exit("FAIL: %s not found" % head.split('(')[0])
    return re.sub(r'/\*.*?\*/', '', s[a:s.index('\n}\n', a)], flags=re.S)
bad = []
f = body('static void t23_vic_irq_count(unsigned char *sd, u32 pending, u32 pending2)\n{')
if not re.search(r'if \(pending & 0x1U\) \{\s*vic->frame_count \+= 1;\s*vic_framedone_irq_function\(vic\);\s*\}', f):
    bad.append('live VIC path: no vic_framedone_irq_function on frame done')
f = body('static long regtrace_tx_isp_ioctl_body(struct file *file, unsigned int cmd,\n                                        unsigned long arg)\n{')
if not re.search(r'if \(cmd == 0xc00456e8U \|\| cmd == 0xc00456e9U\) \{', f): bad.append('ioctl: 0xc00456e8/e9 not handled')
if not re.search(r'copy_from_user\(gpio, \(void __user \*\)arg, 42\)', f): bad.append('ioctl: not 42 bytes')
if not re.search(r'vic_sensor_ops_ioctl\(\(uintptr_t\)regtrace_t23_vic_sd,\s*cmd == 0xc00456e8U \? 0x2000017U : 0x2000018U,', f):
    bad.append('ioctl: not forwarded as 0x2000017 / 0x2000018')
f = body('void vic_framedone_irq_function(void *arg1)\n{')
if not re.search(r'if \(gpio_switch_state == 0\)\s*return;\s*gpio_switch_state = 0;', f): bad.append('framedone: GPIO step not one-shot')
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
oracle() {
	[ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] || { echo "check_t23_framedone_1710: oracle SKIP (T23_OEM_KO / T23_CORE_O missing)"; return 0; }
	python3 ../tools/ko_emu/oracle_t23_framedone_1710.py "$T23_OEM_KO" "$T23_CORE_O" --n 1500 > $T/o.log 2>&1 || { tail -6 $T/o.log; echo "FAIL: framedone differs from the vendor (oracle)"; return 1; }
	tail -1 $T/o.log
}
oracle_mutant() {
	[ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_KBUILD_CMD:-}" ] || { echo "check_t23_framedone_1710: oracle mutant SKIP (T23_OEM_KO / T23_KBUILD_CMD missing)"; return 0; }
	python3 - $SRC $T/om.c <<'PY'
import sys
s = open(sys.argv[1]).read()
a = '    if (gpio_switch_state == 0)\n        return;\n    gpio_switch_state = 0;'
if s.count(a) != 1: sys.exit("FAIL: oracle mutation does not apply")
open(sys.argv[2], 'w').write(s.replace(a, a.replace('== 0)', '== 0 || *(uint32_t *)(vic + 0x218) != 0)', 1)))
PY
	sh ./t23_core_o.sh $T/om.o $T/om.c > $T/omb.log 2>&1 || { echo "FAIL: oracle mutant does not build"; tail -5 $T/omb.log; return 1; }
	if python3 ../tools/ko_emu/oracle_t23_framedone_1710.py "$T23_OEM_KO" $T/om.o --n 300 > $T/om.log 2>&1; then echo "FAIL: oracle mutant survived (raw pipe GPIO step)"; return 1; fi
	grep -q ' mismatches' $T/om.log || { echo "FAIL: oracle mutant did not run"; tail -3 $T/om.log; return 1; }
	echo "check_t23_framedone_1710: oracle mutant killed"
}
if [ "$1" = "--mutate" ]; then
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	k=0
	for m in 's/        vic_framedone_irq_function(vic);   \/\* #1710/        (void)vic;   \/* #1710/' \
		 's/if (cmd == 0xc00456e8U || cmd == 0xc00456e9U) {/if (cmd == 0xc00456e8U) {/' \
		 's/copy_from_user(gpio, (void __user \*)arg, 42)/copy_from_user(gpio, (void __user *)arg, 40)/' \
		 's/cmd == 0xc00456e8U ? 0x2000017U : 0x2000018U,/cmd == 0xc00456e8U ? 0x2000018U : 0x2000017U,/' \
		 '/^    if (gpio_switch_state == 0)$/,/^    gpio_switch_state = 0;$/{/^    gpio_switch_state = 0;$/d}'; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > /dev/null 2>&1; then echo "FAIL: mutant survived: $m"; exit 1; fi
		k=$((k + 1))
	done
	echo "check_t23_framedone_1710: $k source mutants killed"
	oracle_mutant
	exit 0
fi
check $SRC
oracle
echo "check_t23_framedone_1710: OK"
