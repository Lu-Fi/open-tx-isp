#!/bin/sh
# check_t23_fs_ident_1720.sh [--mutate] [driver/t23 dir]   (Lu-Fi/openimp #1720)
# T23 fast_start: the kernel prime thread must not start (tx-isp open / s_stream) before the sensor's chip
# ident has succeeded (vendor: built-in sensor, identified before the fast-start sequence).  Priming on the
# bare subdev ran a 2nd g_chip_ident from s_stream concurrently with modprobe's one; the interleaved
# pwdn/reset writes left the sensor answering -EIO until a sensor module reload (device repro 3/3 on .30).
# 1. the t23_fs_thread wait loop waits for regtrace_t23_sensor_identified, before regtrace_tx_isp_open;
# 2. regtrace_t23_call_sensor_chip_ident sets the flag only when the ident returned 0.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}; f=$d/tx_isp_t23_fast_start.inc; c=$d/tx_isp_t23_core.c
[ -f "$f" ] && [ -f "$c" ] || { echo "usage: $0 [--mutate] [driver/t23 dir]" >&2; exit 2; }
run() {
	python3 - "$1" "$2" <<'PYEOF'
import re,sys
fs=open(sys.argv[1]).read(); co=open(sys.argv[2]).read(); bad=0
m=re.search(r'\nstatic int t23_fs_thread\(void \*unused\)\n\{(.*?)\n\}\n',fs,re.S)
t=m.group(1) if m else ''
w=re.search(r'while \((.*?)\) \{',t,re.S)
o=t.find('regtrace_tx_isp_open(')
if not w or 'regtrace_t23_sensor_mbus(' not in w.group(1) or \
   not re.search(r'!\s*TX_ISP_READ_ONCE\(regtrace_t23_sensor_identified\)',w.group(1)) or o < 0 or w.start() > o:
    print('t23_fs_thread: the prime does not wait for the sensor chip ident before tx-isp open'); bad=1
m=re.search(r'\nstatic int regtrace_t23_call_sensor_chip_ident\(const char \*reason\)\n\{(.*?)\n\}\n',co,re.S)
b=m.group(1) if m else ''
if not re.search(r'ret = \(\(int \(\*\)\(void \*, void \*\)\)\(uintptr_t\)ident_fn\)\(\(void \*\)sd, NULL\);\n\s*if \(!ret\)\n\s*regtrace_t23_sensor_identified = true;',b):
    print('regtrace_t23_call_sensor_chip_ident: identified flag not set only on a successful ident'); bad=1
sys.exit(bad)
PYEOF
}
out=$(run "$f" "$c") || { echo "check_t23_fs_ident_1720: #1720 failures:"; echo "$out"; exit 1; }
echo "check_t23_fs_ident_1720: ok (#1720 fast_start primes only after the sensor chip ident)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 'f:s/ ||$/) {/;/!TX_ISP_READ_ONCE(regtrace_t23_sensor_identified)) {/d' \
	 'f:s/!TX_ISP_READ_ONCE(regtrace_t23_sensor_identified)/!TX_ISP_READ_ONCE(regtrace_t23_sensor_initialized)/' \
	 'c:s/^    if (!ret)$/    if (1)/'; do
	n=$((n + 1)); w=${m%%:*}; e=${m#*:}; cp "$f" "$tmp/f"; cp "$c" "$tmp/c"
	sed -i "$e" "$tmp/$w"; [ $w = f ] && src=$f || src=$c
	cmp -s "$src" "$tmp/$w" && { echo "check_t23_fs_ident_1720: mutation $n did not apply"; exit 1; }
	run "$tmp/f" "$tmp/c" >/dev/null && { echo "check_t23_fs_ident_1720: mutation $n not detected"; exit 1; }
done
echo "check_t23_fs_ident_1720: $n mutations detected"
