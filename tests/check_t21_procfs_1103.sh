#!/bin/sh
# check_t21_procfs_1103.sh [--mutate] [driver/t21]   (Lu-Fi/openimp #1103, T21 isp-w00 write)
# Stock libt21-firmware 1.0.33 video_input_cmd_fops (.data+0x6c8) .write = video_input_cmd_set (.text 0x1f74):
# seq->private (vin subdev) +0xd8 -> vin, +0xe4 -> sensor, sensor +0xc4 -> core ops, g_register / s_register,
# dbg name = sensor +140, "r sen_reg" / "w sen_reg" with the stock texts and line 629, other text -> "null".
# Also isp-w02 .write = isp_vic_cmd_set (.text 0xb40: snapraw/saveraw/help), the msca_ch_* / channel pad
# globals it and isp-w00 "mscaler" (0x226c) read, set in frame_channel_unlocked_ioctl like stock.
# And the stock ispmem allocator (#1230: isp_malloc_buffer 0x5ed4 / isp_free_buffer 0x6000 / find_new_buffer 0x5da0).
# --mutate: eight reverted pieces must fail the check.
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
# isp-w02 write (stock isp_vic_cmd_set .text 0xb40) + its channel globals, isp-w00 mscaler (0x226c)
m=re.search(r'static struct file_operations isp_vic_frd_fops = \{(.*?)\n\};', src, re.S)
if not m or not re.search(r'\.write\s*=\s*t21_isp_vic_cmd_set\s*,', m.group(1)): bad.append('isp_vic_frd_fops .write is not t21_isp_vic_cmd_set')
b=re.search(r'\nssize_t t21_isp_vic_cmd_set\(struct file \*file[^)]*\)\n\{(.*?)\n\}\n', src, re.S)
if not b: bad.append('t21_isp_vic_cmd_set body not found')
else:
    t=b.group(1)
    # the VIC words are read through views (#539); the BUILD_BUG_ON lines pin the stock offsets
    for need in ['vic = sd->host;', 'offsetof(struct t21_subdev_host_view, host) != 0xd4);', '"snapraw", 7', '"saveraw", 7', '"help", 4',
                 'w = vic->width;', 'h = vic->height;', 'offsetof(struct t21_vic_start_view, width) != 0xdc);',
                 'offsetof(struct t21_vic_start_view, height) != 0xe0);', 'if (vic->snap_paddr) {', 'vic->snap_paddr = paddr;',
                 'vic->snap_vaddr = paddr + T21_KSEG0_BASE;', 'offsetof(struct t21_vic_start_view, snap_paddr) != 0x13c);',
                 'offsetof(struct t21_vic_start_view, snap_vaddr) != 0x140);',
                 'w > 2688', 'msca_ch_nrvbs < 2', 'msca_ch_buf_addr', '0xb3302304', '"/tmp/snap.raw"', '"count is %d\\n"']:
        if need not in t: bad.append('isp-w02: missing %s' % need)
for need in ['msca_ch_nrvbs = ch->num_buffers;', 'msca_ch_buf_addr = buffer->dma_addr;', 't21_main_channel_pad = ch->remote_pad;',
             't21_second_channel_pad = ch->remote_pad;', 'ret = t21_vin_mscaler(', 'tisp_channel_attr_set_crop_scaler(*(u8 *)(pad + 4), a);',
             # ispmem allocator (#1230): stock 20-byte nodes, isp_malloc_buffer defined, no list_head walk
             'int32_t isp_malloc_buffer(int32_t size)\n{', 'sz = ((u32)size + 4095) & ~4095u;', 'memset(n, 0, sizeof(*n));\n\t\t\tn->slot = 1;',
             'if (n->used || !nx || nx->used || n->addr + n->size != nx->addr) {']:
    if need not in src: bad.append('missing %s' % need)
print('\n'.join(bad)); sys.exit(1 if bad else 0)
PY
}
out=$(run "$f") || { echo "check_t21_procfs_1103: failures:"; echo "$out"; exit 1; }
echo "check_t21_procfs_1103: ok (#1103 T21 isp-w00/isp-w02 writes = stock video_input_cmd_set / isp_vic_cmd_set shape)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for sub in 's/    .write = t21_video_input_cmd_set,//' 's/fn, 629)/fn, 630)/' 's/(char \*)vin + 0xe4)/(char *)vin + 0xe8)/' \
	   's/\t.write = t21_isp_vic_cmd_set,//' 's/msca_ch_nrvbs = ch->num_buffers;//' 's/t21_subdev_host_view, host) != 0xd4);/t21_subdev_host_view, host) != 0xd8);/' \
	   's/t21_vic_start_view, snap_paddr) != 0x13c);/t21_vic_start_view, snap_paddr) != 0x138);/' 's/\tw = vic->width;/\tw = vic->height;/' \
	   's/ret = t21_vin_mscaler(count/ret = -EOPNOTSUPP; (void)(count/' 's/sz = ((u32)size + 4095) \& ~4095u;/sz = size;/'; do
	n=$((n+1)); sed "$sub" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t21_procfs_1103: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t21_procfs_1103: mutation $n not detected"; exit 1; }
done
echo "check_t21_procfs_1103: --mutate ok ($n mutations detected)"
