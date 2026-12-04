#!/bin/sh
# check_t21_procfs_1103.sh [--mutate] [driver/t21]   (Lu-Fi/openimp #1103, T21 isp-w00 write)
# Stock libt21-firmware 1.0.33 video_input_cmd_fops (.data+0x6c8) .write = video_input_cmd_set (.text 0x1f74):
# seq->private (vin subdev) +0xd8 -> vin, +0xe4 -> sensor, sensor +0xc4 -> core ops, g_register / s_register,
# dbg name = sensor +140, "r sen_reg" / "w sen_reg" with the stock texts and line 629, other text -> "null".
# --mutate: three reverted pieces must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t21}
f=$d/tx_isp_t21_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t21]" >&2; exit 2; }
run() {
	python3 - "$1" <<'PY'
import re,sys
src=open(sys.argv[1]).read(); bad=[]
m=re.search(r'static struct file_operations video_input_cmd_fops = \{(.*?)\n\};', src, re.S)
if not m or not re.search(r'\.write\s*=\s*t21_video_input_cmd_set\s*,', m.group(1)): bad.append('video_input_cmd_fops .write is not t21_video_input_cmd_set')
b=re.search(r'\nssize_t t21_video_input_cmd_set\(struct file \*file[^)]*\)\n\{(.*?)\n\}\n', src, re.S)
if not b: bad.append('t21_video_input_cmd_set body not found')
else:
    t=b.group(1)
    for need in ['(char *)sd + 0xd8', '(char *)vin + 0xe4', '(char *)sns + 0xc4', '(char *)sns + 140', '"r sen_reg", 9', '"w sen_reg", 9',
                 '"isp: sensor reg read 0x%x(0x%x)\\n"', '"isp: sensor reg write 0x%x(0x%x)\\n"', '"0x%x\\n"', '"##### err %s.%d\\n", fn, 629',
                 '->g_register', '->s_register', '"null"', "don't have active sensor, please set sensor firstly!\\n"]:
        if need not in t: bad.append('missing %s' % need)
print('\n'.join(bad)); sys.exit(1 if bad else 0)
PY
}
out=$(run "$f") || { echo "check_t21_procfs_1103: failures:"; echo "$out"; exit 1; }
echo "check_t21_procfs_1103: ok (#1103 T21 isp-w00 write = stock video_input_cmd_set shape)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for sub in 's/    .write = t21_video_input_cmd_set,//' 's/fn, 629)/fn, 630)/' 's/(char \*)vin + 0xe4)/(char *)vin + 0xe8)/'; do
	n=$((n+1)); sed "$sub" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t21_procfs_1103: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t21_procfs_1103: mutation $n not detected"; exit 1; }
done
echo "check_t21_procfs_1103: --mutate ok ($n mutations detected)"
