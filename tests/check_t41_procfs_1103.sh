#!/bin/sh
# check_t41_procfs_1103.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1103, T41 isp-m2 / isp-ivdc / isp-fs)
# Source guard against stock tx-isp-t41.ko (md5 61eb2efa):
#  isp-m2   aisp_info_proc_fops (.data 0x12d0): open dump_aisp_info_open 0x8300 = single_open_size(aisp_core_debug_show,
#           1024), write aisp_save_cmd_set 0x82f8 = return count;
#  isp-ivdc ivdc_proc_fops (.data 0x1508): open proc_ivdc_open 0xde0c = single_open_size(tx_isp_ivdc_show, 2048),
#           readable tx_isp_ivdc_show 0xde54 with the stock strings;
#  isp-fs   isp_framesource_fops (.data 0x166c): open dump_isp_framesource_open 0xfe80 = single_open_size(
#           isp_framesource_show, 2048), filled in the FS probe, readable isp_framesource_show 0xfec8.
# No proc fops may point at t41_unrecovered_proc_open (open = -EOPNOTSUPP).
# isp-w00 / isp-w01 writes: stock video_input_cmd_set 0x5e20 and isp_csi_cmd_set 0x7bb0 (tx-isp-t41.ko md5 4bf4e6fb).
# isp-w02 / isp-ivdc / core info writes: stock isp_vic_cmd_set 0x3904, proc_ivdc_writel 0xe138, isp_save_cmd_set 0x6fbd8
# (4bf4e6fb): fops wired, snapraw buffer + MDMA call shape, snapyuv IVDC regs, tx_isp_core_ioctl_mask = ushort [12].
# --mutate: nine reverted pieces must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	python3 - "$1" <<'EOF'
import re,sys
src=open(sys.argv[1]).read(); bad=0
def body(name):
    m=re.search(r'^[a-zA-Z][\w \*]*\b%s\([^;{]*\)\s*\n\{' % name, src, re.M)
    if not m: return ''
    return src[m.end():src.index('\n}\n', m.end())]
def fops(name):
    m=re.search(r'static struct file_operations %s = \{(.*?)\n\};' % name, src, re.S)
    return m.group(1) if m else ''
need=[(body('dump_aisp_info_open'), r'single_open_size\([^;]*aisp_core_debug_show[^;]*1024\)', 'dump_aisp_info_open: single_open_size(aisp_core_debug_show, 1024)'),
      (body('aisp_save_cmd_set'), r'return \(int32_t\)count;', 'aisp_save_cmd_set returns the count (stock move v0,a2)'),
      (fops('aisp_info_proc_fops'), r'\.open = [^\n]*dump_aisp_info_open,', 'aisp_info_proc_fops.open'),
      (fops('aisp_info_proc_fops'), r'\.write = ', 'aisp_info_proc_fops.write'),
      (body('proc_ivdc_open'), r'single_open_size\([^;]*tx_isp_ivdc_show[^;]*2048\)', 'proc_ivdc_open: single_open_size(tx_isp_ivdc_show, 2048)'),
      (fops('ivdc_proc_fops'), r'\.open = [^\n]*proc_ivdc_open,', 'ivdc_proc_fops.open'),
      (body('tx_isp_ivdc_show'), r't41_ivdc_fmt_rows\[17\]', 'tx_isp_ivdc_show prints the 18 stock rows'),
      (body('dump_isp_framesource_open'), r'single_open_size\([^;]*isp_framesource_show[^;]*2048\)', 'dump_isp_framesource_open: single_open_size(isp_framesource_show, 2048)'),
      (src, r'isp_framesource_fops\.open = dump_isp_framesource_open;', 'FS probe fills isp_framesource_fops'),
      (body('isp_framesource_show'), r'n \* 820|BUILD_BUG_ON\(sizeof\(struct t41_fs_show_channel\) != 820\);', 'isp_framesource_show walks the 820-byte channels'),
      (fops('video_input_cmd_fops'), r'\.write = t41_video_input_cmd_set,', 'video_input_cmd_fops.write (isp-w00, stock video_input_cmd_set 0x5e20)'),
      (src, r'isp_csi_fops\.write = t41_isp_csi_cmd_set;', 'isp_csi_fops.write (isp-w01, stock isp_csi_cmd_set 0x7bb0)'),
      (body('t41_video_input_cmd_set'), r'op = \*\(void \*\*\)\(\*\(uintptr_t \*\)core \+ 0x10\);[\s\S]*op = \*\(void \*\*\)\(\*\(uintptr_t \*\)core \+ 0x1c\);', 'w00: g_register +0x10 / s_register +0x1c'),
      (body('t41_isp_csi_cmd_set'), r'\*\(uint32_t \*\)\(dev \+ 0x174\) = 3;[\s\S]*csi_phy_start\(dev, 0\);', 'w01 reset: state +0x174 = 3, csi_phy_start(dev, 0)'),
      (body('video_input_cmd_show'), r'la %0, t41_vin_cmd_text', 'isp-w00 shows the w00 command text'),
      (src, r'isp_vic_frd_fops\.write = t41_isp_vic_cmd_set;', 'isp_vic_frd_fops.write (isp-w02, stock isp_vic_cmd_set 0x3904)'),
      (fops('ivdc_proc_fops'), r'\.write = t41_proc_ivdc_writel,', 'ivdc_proc_fops.write (stock proc_ivdc_writel 0xe138)'),
      (fops('isp_info_proc_fops'), r'\.write = t41_isp_save_cmd_set,', 'isp_info_proc_fops.write (stock isp_save_cmd_set 0x6fbd8)'),
      (body('t41_isp_vic_cmd_set'), r'vic_mdma_enable\(vic, 0, 0, fmt != 7 && attr->wdr_mode != 0, num,\s*dev->snap_paddr, fmt\);', 'w02 snapraw: vic_mdma_enable(vic, 0, 0, wdr, num, paddr, fmt)'),
      (body('t41_isp_vic_cmd_set'), r'bpl = dev->width \* 3 >> 1;', 'w02 snapraw: NV12 line = width * 3 / 2'),
      (src, r'uint8_t reserved_084\[0x94 - 0x84\];\s*uint32_t wdr_mode;', 'w02 snapraw: sensor attr +0x94 = WDR mode'),
      (src, r'uint8_t reserved_0ec\[0x114 - 0xec\];\s*uint32_t width;', 'w02 snapraw: VIC +0x114 = width'),
      (src, r'uint8_t reserved_14c\[0x1a8 - 0x14c\];\s*uint32_t snap_paddr;', 'w02 snapraw: VIC +0x1a8 = snap buffer paddr'),
      (body('t41_proc_ivdc_writel'), r'\*\(uint32_t \*\)\(regs \+ 0xbc\) = stride << 16 \| stride;', 'ivdc snapyuv: stride register +0xbc'),
      (src, r'module_param_array_named\(tx_isp_core_ioctl_mask, t41_core_ioctl_mask, ushort, NULL, 0644\);', 'tx_isp_core_ioctl_mask is the stock ushort [12] array, 0644'),
      (src, r'static char t41_vic_dir_buf\[64\][^;]*= "/tmp";', 'snapraw dir default /tmp (stock .data 0xfac)'),
      (src, r'static uint32_t t41_snapraw_mode [^;]*= 2;', 'snapraw mode default 2 (stock .data 0xfa8)')]
for txt,rx,msg in need:
    if not re.search(rx, txt): print('missing: '+msg); bad=1
if re.search(r'\.open = t41_unrecovered_proc_open', src): print('a proc fops still opens t41_unrecovered_proc_open'); bad=1
strs={'t41_ivdc_fmt_clk':'clk is %d, fmt_cnt_max is %ld, suggest set %ld ~ %ld\\n',
      't41_ivdc_fmt_addr':' IVDC DDR Addr               : 0x%08x\\n',
      't41_fs_fmt_hdr':'############## framesource %d ###############\\n',
      't41_fs_fmt_buf':'buf:%d, state:%d, buf_state:%d, buf_qcnt:%d, buf_dqcnt:%d\\n'}
for k,v in strs.items():
    m=re.search(r'static const char %s\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);' % k, src)
    if not m or ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))) != v: print('string %s != stock' % k); bad=1
sys.exit(bad)
EOF
}
out=$(run "$f") || { echo "check_t41_procfs_1103: failures:"; echo "$out" | head -40; exit 1; }
echo "check_t41_procfs_1103: ok (#1103 isp-m2, isp-ivdc, isp-fs open/show like stock)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/    return (int32_t)count;/    return 0;/' \
	 's/    .open = (int (\*)(struct inode \*, struct file \*))proc_ivdc_open,/    .open = t41_unrecovered_proc_open,/' \
	 's/	isp_framesource_fops.open = dump_isp_framesource_open;/	isp_framesource_fops.open = NULL;/' \
	 's/    .write = t41_video_input_cmd_set,//' \
	 's/(dev + 0x174) = 3;/(dev + 0x170) = 3;/' \
	 's/    isp_vic_frd_fops.write = t41_isp_vic_cmd_set;.*//' \
	 's/    .write = t41_proc_ivdc_writel,//' \
	 's/bpl = dev->width \* 3 >> 1;/bpl = dev->width * 3;/' \
	 's/uint8_t reserved_14c\[0x1a8 - 0x14c\];/uint8_t reserved_14c[0x1a4 - 0x14c];/' \
	 's/t41_snapraw_mode __attribute__((section(".data.t41_1103w"))) = 2;/t41_snapraw_mode __attribute__((section(".data.t41_1103w"))) = 0;/'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t41_procfs_1103: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t41_procfs_1103: mutation $n not detected"; exit 1; }
done
echo "check_t41_procfs_1103: $n mutations detected"
