#!/bin/sh
# check_t23_isp_fs.sh [--mutate] [driver/t23 dir]   (Lu-Fi/openimp #1120)
# /proc/jz/isp/isp-fs on T23: the open FS probe (regtrace_t23_probe_fs_safe) has no vendor channel array at fs+0xdc
# (the vendor show on it reset the T23 Jooan on 2026-12-02), so:
# 1. the probe hands the FS subdev to the proc node (t23_proc_sd[1] = fs) and creates it (t23_proc_more_create);
# 2. t23_isp_framesource_show walks fs+0xdc only when it holds a kernel pointer, else reads the open state
#    (t23_isp_framesource_show_open), and the open show never reads fs+0xdc.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}; f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23 dir]" >&2; exit 2; }
run() {
	python3 - "$1" <<'PYEOF'
import re,sys
s=open(sys.argv[1]).read(); bad=0
def body(name):
    m=re.search(r'\n(?:static )?int '+name+r'\([^)]*\)\n\{(.*?)\n\}\n',s,re.S); return m.group(1) if m else None
p=body('regtrace_t23_probe_fs_safe')
if not p or 't23_proc_sd[1] = fs;' not in p or 't23_proc_more_create();' not in p:
    print('probe_fs_safe: isp-fs node not created (t23_proc_sd[1] = fs + t23_proc_more_create)'); bad=1
sh=body('t23_isp_framesource_show')
if not sh or not re.search(r'if \(\*\(uintptr_t \*\)\(fs \+ 0xdc\) < 0x80000000U\)[^\n]*\n\s*return t23_isp_framesource_show_open\(m, fs\);',sh):
    print('t23_isp_framesource_show: no guarded fallback to the open state before the fs+0xdc walk'); bad=1
so=body('t23_isp_framesource_show_open')
if not so or '0xdc' in so or 'regtrace_framechan_streaming[i]' not in so:
    print('t23_isp_framesource_show_open: missing, or reads fs+0xdc'); bad=1
sys.exit(bad)
PYEOF
}
out=$(run "$f") || { echo "check_t23_isp_fs: #1120 failures:"; echo "$out"; exit 1; }
echo "check_t23_isp_fs: ok (#1120 isp-fs created, open-state show, no fs+0xdc walk on the open FS)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/^    t23_proc_sd\[1\] = fs;$//' 's/return t23_isp_framesource_show_open(m, fs);/;/' \
	 's/regtrace_framechan_streaming\[i\] ? "running"/*(int32_t *)(fs + 0xdc) ? "running"/'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/c.c"
	cmp -s "$f" "$tmp/c.c" && { echo "check_t23_isp_fs: mutation $n did not apply"; exit 1; }
	run "$tmp/c.c" >/dev/null && { echo "check_t23_isp_fs: mutation $n not detected"; exit 1; }
done
echo "check_t23_isp_fs: $n mutations detected"
