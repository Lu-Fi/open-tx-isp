#!/bin/sh
# openimp #1539 #1532 #1547 #1523 #1522 #1549: T23 lifted subdev / VIC functions fixed vendor-equal from the stock
# tx-isp-t23.ko.  Source guard on driver/t23/tx_isp_t23_core.c (each check names the stock fact it pins):
#   ispcore_activate_module   subdev walk s0+0x38..0x74 with a 4-byte stride (stock addiu s2,s2,4), tuning event
#                             (tun, 0x4000000, 0) without the invented 4th..6th arguments
#   subdev_sensor_ops_set_input  real body: stop old sensor, list lookup, op 0x1000001 / 0x1000000, mbus code
#   subdev_sensor_ops_ioctl   0x2000003 reads +0xdc for a VALID pointer; 0x2000002/0x2000004 return the callee (readable since #539)
#                             result (-515 -> 0)
#   vin_s_stream              +0xf4 state test, ops->video->s_stream, -515
#   vic_mdma_irq_function     list links of the buffer itself, bank address copy, channel 0 mask 0x70000
#   pop_buffer_fifo           poisons the popped node, not the fifo head
# Behaviour proof: tools/ko_emu/oracle_t23_vin_1539.py and oracle_t23_mdma_1522.py (Unicorn, vendor vs our object),
# run here when T23_OEM_KO and T23_CORE_O are set (else only the source guard); the Makefile target takes the host
# defaults of oracle_local_defaults.sh and builds T23_CORE_O with t23_core_o.sh (#1564).  --mutate: every mutant must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t23/tx_isp_t23_core.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(head):
    a = s.find(head)
    if a < 0: sys.exit("FAIL: %s not found" % head.split('(')[0])
    return re.sub(r'/\*.*?\*/', '', s[a:s.index('\n}\n', a)], flags=re.S)
bad = []
f = body('int ispcore_activate_module(void *arg1) {')
if f.count('s2++;') != 5 or re.search(r's2 = \(void \*\)\(uintptr_t\)\(\(uintptr_t\)s2 \+ \(1\)\)', f): bad.append('activate: subdev stride is not 4 bytes')
if not re.search(r'\(\*\(int \(\*\*\)\(void \*, int, int\)\)\(\(char \*\)a0_6 \+ 0x40d0\)\)\(a0_6, 0x4000000, 0\);', f): bad.append('activate: tuning event call is not (tun, 0x4000000, 0)')
f = body('static int32_t subdev_sensor_ops_set_input(void *sd, int32_t *input)\n{')
for p, m in ((r'ret = op\(vin, 0x1000000, &on\);', 'set_input: no stop of the old sensor'),
             (r'ret = op\(cur, 0x1000001, NULL\);', 'set_input: no deinit of the old sensor'),
             (r'ret = op\(sensor, 0x1000001, sensor \+ 0x23c\);', 'set_input: no init of the new sensor'),
             (r'on = 1;\s*op = ', 'set_input: stream flag not 1'),
             (r'\*\(char \*\*\)\(vin \+ 0xe4\) = sensor;', 'set_input: active sensor not stored'),
             (r'sensor = \*\(char \*\*\)\(sensor \+ 0xe4\) - 0xe4\)', 'set_input: list walk'),
             (r'\*input = \*\(int32_t \*\)\(sensor \+ 0x274\) << 16 \| \*\(uint16_t \*\)\(sensor \+ 0x278\);', 'set_input: mbus code')):
    if not re.search(p, f): bad.append(m)
f = body('int32_t subdev_sensor_ops_ioctl(void *arg1, int32_t arg2, int32_t *arg3)\n{')
if 'T23_FLD(sensor, T23_SENSOR_INDEX, int32_t)' not in f or '*arg3 = (sensor != NULL && !IS_ERR(sensor)) ?' not in f: bad.append('ioctl: get-input test not as stock')
for c in ('subdev_sensor_ops_enum_input(vin, arg3)', 'subdev_sensor_ops_set_input(vin, arg3)'):
    if not re.search(re.escape('ret = ' + c + ';') + r'\s*break;', f): bad.append('ioctl: %s result dropped' % c.split('(')[0])
if 'return ret == -ENOIOCTLCMD ? 0 : ret;' not in f: bad.append('ioctl: result not returned')
f = body('int vin_s_stream(struct tx_isp_subdev *sd, int enable)\n{')
for p, m in ((r'if \(enable != 0\) \{\s*if \(state == 4\)\s*return 0;\s*\} else if \(state != 4\) \{\s*return 0;', 'vin_s_stream: no state test'),
             (r'video = \*\(void \*\*\)\(\*\(char \*\*\)\(\(char \*\)sensor \+ 0xc4\) \+ 4\);', 'vin_s_stream: video ops'),
             (r's_stream = \*\(int \(\*\*\)\(void \*, int\)\)video;', 'vin_s_stream: s_stream word'),
             (r'if \(s_stream == NULL\)\s*return -515;', 'vin_s_stream: missing op is not -515')):
    if not re.search(p, f): bad.append(m)
f = body('int vic_mdma_irq_function(struct tx_isp_vic_device *vic_dev, int channel)\n{')
if f.count('t23_mdma_add_tail(buf, vic + 0x200);') != 2 or '&' in re.sub(r'&&|& 0x|&=', '', f): bad.append('vic_mdma: list links')
if '*(uint32_t *)(buf + 8) = *(uint32_t *)(bank + 8);' not in f: bad.append('vic_mdma: bank address copy')
if '& 0xfff0ffff) | 0x70000;' not in f: bad.append('vic_mdma: channel 0 mask')
g = body('static inline void t23_mdma_add_tail(char *node, char *head)\n{')
if not all(x in g for x in ('*(char **)(head + 4) = node;', '*(char **)(node + 4) = prev;', '*(char **)(node + 0) = head;', '*(char **)(prev + 0) = node;')): bad.append('vic_mdma: list_add_tail')
f = body('struct list_head *pop_buffer_fifo(struct list_head *fifo_head)\n{')
if 'buffer->next = LIST_POISON1;' not in f or 'fifo_head->next = LIST_POISON1' in f: bad.append('pop_buffer_fifo: poisons the fifo head')
if bad: sys.exit("FAIL: T23 lift fixes differ from the vendor: " + "; ".join(bad))
PY
}
oracle() {
	[ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] || { echo "check_t23_lift_1539: oracles SKIP (T23_OEM_KO / T23_CORE_O missing)"; return 0; }
	r=0
	python3 ../tools/ko_emu/oracle_t23_vin_1539.py "$T23_OEM_KO" "$T23_CORE_O" --n 600 > $T/o1.log 2>&1 || r=1
	python3 ../tools/ko_emu/oracle_t23_mdma_1522.py "$T23_OEM_KO" "$T23_CORE_O" --n 1500 > $T/o2.log 2>&1 || r=1
	tail -4 $T/o1.log; tail -1 $T/o2.log
	[ $r = 0 ] || { echo "FAIL: T23 lift fixes differ from the vendor (oracle)"; return 1; }
}
# #1564: one behaviour mutant (vic_mdma bank copy dropped), built with t23_core_o.sh: the mdma oracle must see it
oracle_mutant() {
	[ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] && [ -r "${T23_KBUILD_CMD:-}" ] || { echo "check_t23_lift_1539: oracle mutant SKIP (T23_OEM_KO / T23_CORE_O / T23_KBUILD_CMD missing)"; return 0; }
	sed 's/\*(uint32_t \*)(buf + 8) = \*(uint32_t \*)(bank + 8);/(void)bank;/' $SRC > $T/om.c
	cmp -s $SRC $T/om.c && { echo "FAIL: oracle mutation does not apply"; return 1; }
	sh ./t23_core_o.sh $T/om.o $T/om.c > $T/omb.log 2>&1 || { echo "FAIL: oracle mutant does not build"; tail -5 $T/omb.log; return 1; }
	if python3 ../tools/ko_emu/oracle_t23_mdma_1522.py "$T23_OEM_KO" $T/om.o --n 300 > $T/om.log 2>&1; then echo "FAIL: oracle mutant survived (bank copy)"; return 1; fi
	grep -q 'mismatch' $T/om.log || { echo "FAIL: oracle mutant did not run"; tail -3 $T/om.log; return 1; }
	echo "check_t23_lift_1539: oracle mutant killed"
}
if [ "$1" = "--mutate" ]; then
	check $SRC > $T/base.log 2>&1 || { echo "FAIL: unmutated source does not pass"; cat $T/base.log; exit 1; }
	n=0
	while read -r m; do
		sed "$m" $SRC > $T/m.c
		cmp -s $SRC $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T/m.c > $T/mut.log 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		grep -q 'differ from the vendor\|not found' $T/mut.log || { echo "FAIL: mutation did not run: $m"; cat $T/mut.log; exit 1; }
		n=$((n + 1))
	done < check_t23_lift_1539_mutations.txt
	echo "check_t23_lift_1539: $n/$n mutations killed"
	oracle_mutant || exit 1
else
	check $SRC || exit 1
	echo "check_t23_lift_1539: OK"
	oracle || exit 1
fi
