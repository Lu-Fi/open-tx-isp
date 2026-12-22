#!/bin/sh
# openimp #1305 / #539: T40 /dev/tx-isp ioctl split.  The stock tx_isp_unlocked_ioctl loops over the sensor subdevs for
# five commands and skips -ENOIOCTLCMD (-515) answers.  Here regtrace_tx_isp_ioctl answers those five (and ten more
# stock commands) before it delegates, so tx_isp_unlocked_ioctl must not handle them a second time.
# Text guard: (1) every front-end command is tested before the delegate call and is no case of tx_isp_unlocked_ioctl,
# (2) the two front-end handlers that call the sensor ioctl treat -ENOIOCTLCMD, (3) the four OpenIMP algo commands
# have a case (#1723: two of them were unreachable in the lift).  --mutate: each mutant must fail.
set -e
cd "$(dirname "$0")"
SRC=../driver/t40/tx_isp_t40_recovered.c
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(sig):
    p = s.find(sig); assert p >= 0, sig
    return s[p:s.find('\n}\n', p)]
defs = dict(re.findall(r'#define (REGTRACE_TISP_\w+) (0x[0-9a-fA-F]+)U?', s))
front = body('\nstatic long regtrace_tx_isp_ioctl(struct file *file, unsigned int cmd, unsigned long arg)\n{')
cut = front.find('ret = tx_isp_unlocked_ioctl(')
bad = []
if cut < 0: bad.append('front end no longer delegates to tx_isp_unlocked_ioctl'); cut = len(front)
tested = set()
for m in re.finditer(r'cmd == (0x[0-9a-fA-F]+|REGTRACE_TISP_\w+)', front[:cut]):
    v = m.group(1); tested.add(int(defs.get(v, v) if not v.startswith('0x') else v, 16))
want = {0xc0045402, 0x80085403, 0xc0085404, 0x80645405, 0x80645406, 0xc040540d, 0x8040540e, 0x800c540f, 0x800c5410,
        0x800c5411, 0x800c5412, 0xc004542a, 0xc004542c, 0xc004542d}
for c in sorted(want - tested): bad.append('front end does not answer %#x before the delegate call' % c)
ioc = body('\nint64_t tx_isp_unlocked_ioctl(uintptr_t a0, uint32_t a1, uint32_t a2)\n{')
cases = {int(x, 16) for x in re.findall(r'\n    case (0x[0-9a-fA-F]+):', ioc)}
if len(cases) < 30: bad.append('tx_isp_unlocked_ioctl: only %d case labels found' % len(cases))
for c in sorted(cases & want): bad.append('tx_isp_unlocked_ioctl handles %#x, the front end answers it' % c)
for c in sorted({0x800456dd, 0x800456de, 0xc00456e3, 0xc00456e4} - cases): bad.append('tx_isp_unlocked_ioctl has no case for the OpenIMP algo command %#x (openimp #1723)' % c)
for fn in ('regtrace_tx_isp_set_input_ioctl(', 'regtrace_t40_sensor_register_ioctl('):
    p = s.find('\nstatic long ' + fn)
    if p < 0: p = s.find('\nstatic int ' + fn)
    b = s[p:s.find('\n}\n', p)] if p >= 0 else ''
    if 'ret == -ENOIOCTLCMD' not in b: bad.append(fn[:-1] + ' does not treat -ENOIOCTLCMD')
for b in bad: print('FAIL ' + b)
sys.exit(1 if bad else 0)
PY
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT
	check $SRC >/dev/null || { echo "t40_ioctl_enoioctlcmd_1305: base red"; exit 1; }
	n=0
	for e in '0,/^    if (ret == -ENOIOCTLCMD) {$/s//    if (ret == -ENOTTY) {/' \
		'0,/^        if (ret == -ENOIOCTLCMD)$/s//        if (ret == -ENOTTY)/' \
		's/^    if (cmd == REGTRACE_TISP_VIDIOC_S_INPUT) {$/    if (cmd == 1) {/' \
		's/^    if (cmd == 0xc004542cU || cmd == 0xc004542dU) {$/    if (cmd == 0xc004542cU) {/' \
		's/^    case 0xc00456e3:   \/\* OpenIMP AWB algo open/    case 0xc00456e5:   \/* OpenIMP AWB algo open/' \
		's/^    case 0xc0045430:   \/\* OEM tx_isp_set_pre_dqtime/    case 0xc0045402:   \/* OEM tx_isp_set_pre_dqtime/'; do
		sed "$e" $SRC > $T/m.c
		cmp -s $T/m.c $SRC && { echo "FAIL: mutant did not apply: $e"; exit 1; }
		if check $T/m.c >/dev/null 2>&1; then echo "FAIL: mutant survived: $e"; exit 1; fi
		n=$((n + 1))
	done
	echo "t40_ioctl_enoioctlcmd_1305: $n/6 mutations killed"
else
	check $SRC && echo "t40_ioctl_enoioctlcmd_1305: PASS (front end answers 14 commands, 2 handlers treat -ENOIOCTLCMD)"
fi
