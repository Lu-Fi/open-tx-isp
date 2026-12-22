#!/bin/sh
# check_t40_fchan_1666.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1666 #1689)
# Source guard: T40 tx_isp_frame_chan_misc_register returns -2 on a misc_register failure and names the node by its
# log_name (+0x2b8) like tx-isp-t40.ko 0x102e4; fs_core_ops_ioctl unwinds only the channels this call registered
# (beyond vendor, user OK 2026-12-22).  --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
run() { # $1 = source file
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
bad = 0
def body(name):
    m = re.search(r'^int32_t ' + name + r'\([^;{]*\)\n\{\n(.*?)\n\}\n', s, re.S | re.M)
    return m.group(1) if m else None
def need(name, pat, why):
    global bad
    b = body(name)
    if b is None or not re.search(pat, b, re.S):
        print('check_t40_fchan_1666: %s: %s' % (name, why)); bad = 1
need('tx_isp_frame_chan_misc_register', r'if \(private_misc_register\(\(struct miscdevice \*\)node\) < 0\) \{[^}]*return -2;', '#1689: misc_register failure must return -2')
need('tx_isp_frame_chan_misc_register', r'node->name = node->log_name;', '#1689: name must be the node log_name (+0x2b8)')
need('tx_isp_frame_chan_misc_register', r'return -2;\n    \}\n    isp_printf\(1[^;]*;\n    node->registered = 1;', '#1689: +0x28 only set after success')
need('fs_core_ops_ioctl', r'unwind:\n    while \(i-- > first\) \{', '#1666: unwind only this call\'s channels, below the failed one')
need('fs_core_ops_ioctl', r'private_misc_deregister\(\(struct miscdevice \*\)p\);\n        \*\(uint32_t \*\)\(p \+ 40\) = 0;', '#1666: deregister and clear +40')
need('fs_core_ops_ioctl', r'case 2:\n        first = 3;\n        last = 6;', '#1666: mode 2 owns channels 3..5')
need('fs_core_ops_ioctl', r'case 3:\n        first = 6;\n        last = 7;', '#1666: mode 3 owns channel 6')
sys.exit(bad)
PY
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
	n=0
	for m in 's/return -2;/return 0;/' 's/node->name = node->log_name;/node->name = node->log_name + 0;/' \
		's/while (i-- > first) {/while (i-- > 0) {/' 's/^        \*(uint32_t \*)(p + 40) = 0;/        (void)p;/' \
		's/^        first = 3;/        first = 0;/' 's/^        first = 6;/        first = 0;/' \
		's/^    if (private_misc_register((struct miscdevice \*)node) < 0) {/    if (private_misc_register((struct miscdevice *)node) < -1) {/'; do
		sed "$m" "$f" >"$t/x.c"
		cmp -s "$f" "$t/x.c" && { echo "check_t40_fchan_1666: mutation did not apply: $m"; exit 1; }
		run "$t/x.c" >/dev/null && { echo "check_t40_fchan_1666: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t40_fchan_1666: $n mutants killed"
fi
echo "check_t40_fchan_1666: ok"
