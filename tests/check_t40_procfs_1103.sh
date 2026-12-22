#!/bin/sh
# check_t40_procfs_1103.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1103 T40 isp-w02 write, #1232 VIC completion)
# Source guard against stock tx-isp-t40.ko (Eufy, md5 e64d88e9):
#  isp_vic_frd_fops (.data 0xb9c) .write = isp_vic_cmd_set 0x3c00..0x467c: snapraw / mode / dir / help with the stock
#  strings (dir: count >= 5 copies count - 5 bytes, stock e48557c2 0x3a4c..0x3aa4); vinum slot stride 0x60 (+0x114 w, +0x118 h, +0x148 attr, +0x158 fps), RAW16 w*2 / NV12 w*3>>1 per line,
#  mode 2 = MDNS buffer reg (vinum + 0x1e) * 0x800 + 0x40 with module-control bit 13, WDR 0x1ac = 0x4440 / 0x4441 /
#  0x4410, vic_mdma_enable(vic, vinum, 0, wdr, num, paddr, fmt), file "%s/snap%d.%s"; snapraw_mode default 2 (.data
#  0xc08), dir "/tmp" (.data 0xc0c); bounded MDMA wait (open deviation, stock waits 20 jiffies once).
#  vic_mdma_enable 0x3934 (readable): stack args 5..7 (lw 72(sp) frames, lw 76(sp) paddr, lbu 80(sp) fmt), ring regs.
#  ISP memory pool (#1233): find_new_buffer 0xd8c0, isp_mem_init 0xd954 (kernel ispmem_base/size), isp_malloc_buffer
#  0xd9f4, isp_free_buffer 0xdb28.
#  VIC IRQ: MDMA done (0x1e4 bit 0/1) -> vic_mdma_irq_function0 like the vendor ISR 0x5cfc..0x5d48 (during a capture).
#  tx_isp_vic_probe 0x1f24: init_completion(vic + 672) -> struct t40_vic_device.completion at +0x2a0.
# --mutate: reverted pieces must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
run() {
	python3 - "$1" <<'EOF'
import re,sys
src=open(sys.argv[1]).read(); bad=0
def body(name):
    m=re.search(r'^[a-zA-Z][\w \*]*\b%s\([^;{]*\)\s*\n\{' % name, src, re.M)
    if not m: return ''
    return src[m.end():src.index('\n}\n', m.end())]
def fops(name):
    m=re.search(r'static struct file_operations %s T40C2 = \{(.*?)\n\};' % name, src, re.S)
    return m.group(1) if m else ''
b=body('t40_isp_vic_cmd_set'); me=body('vic_mdma_enable')
need=[(fops('t40_isp_vic_frd_fops'), r'\.write = t40_isp_vic_cmd_set,', 'isp-w02 fops .write = t40_isp_vic_cmd_set (stock isp_vic_cmd_set 0x3c00)'),
      (b, r'slot = vic \+ vinum \* 0x60;', 'per-vinum slot stride 0x60'),
      (b, r'attr = \*\(uintptr_t \*\)\(slot \+ 0x148\);', 'sensor attr at slot +0x148'),
      (b, r'isize = \(nv12 \? w \* 3 >> 1 : w \* 2\) \* h;', 'line size NV12 w*3>>1 / RAW16 w*2'),
      (b, r'if \(w > 0xf00\)', 'width limit 3840'),
      (b, r'\*\(uint32_t \*\)\(vic \+ 0x298\)\) \{\s*seq_printf\(m, "The node is busy!\\n"\);', 'busy = snap paddr +0x298'),
      (b, r'system_reg_read\(\(vinum \+ 0x1e\) \* 0x800 \+ 0x40\)', 'mode 2 MDNS buffer register'),
      (b, r'ctl \|= 1U << 13;[\s\S]*ctl &= ~\(1U << 13\);', 'mode 2 module-control bit 13 set and cleared'),
      (b, r'loops == 1 \? 0x4441 : 0x4440', 'WDR 0x1ac 0x4440 then 0x4441'),
      (b, r'= 0x4410;', 'WDR 0x1ac restore 0x4410'),
      (b, r'vic_mdma_enable\(vic, vinum, 0, !nv12 && \*\(uint32_t \*\)\(attr \+ 0x94\) != 0, num, pa, nv12 \? 7 : 0\);', 'vic_mdma_enable(vic, vinum, 0, wdr, num, paddr, fmt)'),
      (b, r'wait_for_completion_timeout\(\(struct completion \*\)\(vic \+ 0x2a0\), 20\)', 'MDMA completion +0x2a0, 20 jiffies per try'),
      (b, r'for \(tries = 0; tries < 50; tries\+\+\)', 'bounded MDMA wait (50 tries)'),
      (b, r'"%s/snap%d\.%s", t40_vic_dir_buf, nv12 \? i : loops - 1 \+ i \* 2,', 'stock file name and index'),
      (b, r'memcpy\(t40_vic_dir_buf, buf \+ 4, count - 5\);', 'dir copy (count - 5)'),
      (b, r'if \(count > 0x43\)', 'dir length limit 0x43'),
      (b, r'if \(count >= 5\) \{\s*memset\(t40_vic_dir_buf, 0, sizeof\(t40_vic_dir_buf\)\);', 'dir write of 5 bytes clears the dir (stock e48557c2 0x3a7c, no length test; as T41 #1732)'),
      (b, r'kfree\(\(void \*\)\(uintptr_t\)va\);[\s\S]*isp_free_buffer\(pa\);', 'mode 0/1 buffers released'),
      (me, r'uint32_t fmt = \(uint8_t\)fmt_arg, num = buf_num, pa = buf_phys;', 'vic_mdma_enable stack args 5..7 = frames, DMA address, format byte'),
      (me, r'slot = vic_addr \+ index \* T40_VIC_SLOT_STRIDE;', 'vic_mdma_enable slot = vic + vinum * 0x60 (byte offset)'),
      (src, r'\n#define T40_VIC_SLOT_STRIDE +0x60\n', 'vic_mdma_enable slot stride 0x60'),
      (me, r'uint32_t line = fmt == 7 \? w : w << 1;', 'vic_mdma_enable line NV12 w / RAW16 w * 2'),
      (me, r'r\[0x31c / 4\] = pa \+ 2 \* p;[\s\S]*r\[0x31c / 4\] = pa \+ p;', 'vic_mdma_enable ring WDR / linear'),
      (me, r'r\[0x300 / 4\] = \(num < 8 \? num << 16 \| 0x80000020U : 0x80080020U\) \| fmt;', 'vic_mdma_enable 0x300 enable word'),
      (body('isp_mem_init'), r't40_kernel_u32\("ispmem_base"\);\s*t40_ispmem\.size = t40_kernel_u32\("ispmem_size"\);', '#1233 pool from the kernel ispmem_base / ispmem_size'),
      (body('isp_malloc_buffer'), r'sz = \(\(uint32_t\)size \+ 4095\) & ~4095u;[\s\S]*for \(n = t40_ispmem\.head; n; n = n->next\)', '#1233 first fit on the pool list, 4 KB aligned'),
      (body('isp_free_buffer'), r'n->addr \+ n->size != nx->addr', '#1233 free merges neighbours'),
      (body('regtrace_vic_irq_ack_filter'), r'if \(\(pending1 & 0x3U\) && READ_ONCE\(vic_mdma_bypass_onoff\)\) \{\s*if \(pending1 & 0x1\)\s*vic_mdma_irq_function0\(\(void \*\)vic_dev, \(int\)t40_snap_vinum, 0\);', 'VIC IRQ dispatches MDMA done to vic_mdma_irq_function0 (vendor ISR 0x5d1c)'),
      (b, r'reinit_completion\(\(struct completion \*\)\(vic \+ 0x2a0\)\);', 'completion re-armed per capture'),
      (b, r'if \(tries == 50\) \{[^}]*?t40_snap_mdma_disarm\(vic, vinum\);', '#1254 timeout disarms the MDMA before the buffer is freed'),
      (body('t40_snap_mdma_disarm'), r'r\[0x300 / 4\] = 0;\s*r\[0x308 / 4\] = 0;[\s\S]*msleep\(100\);', '#1254 disarm: 0x300 = 0, 0x308 = 0, 100 ms grace'),
      (body('isp_malloc_buffer'), r'__asm__ volatile\("" : : "r"\(ispmem\), "r"\(g_abs_b436c\)\);', 'lift .bss anchors ispmem / g_abs_b436c referenced (layout)'),
      (src, r'uint8_t reserved_completion\[0x2a0 - 0x284\];\s*struct completion completion;', 'VIC completion at +0x2a0 (#1232)'),
      (src, r'_Static_assert\(offsetof\(struct t40_vic_device, completion\) == 0x2a0', 'static assert of the completion offset'),
      (src, r'snapraw_mode\[4\] = \{\s*0x02, 0x00, 0x00, 0x00,', 'snapraw mode default 2 (stock .data 0xc08)'),
      (src, r'static char t40_vic_dir_buf\[64\] T40C2 = "/tmp";', 'snapraw dir default /tmp (stock .data 0xc0c)')]
for txt,rx,msg in need:
    if not re.search(rx, txt): print('missing: '+msg); bad=1
stock=['Can\'t ops the node!\\n', '[%s %d] [ %s:%d ] vinum %d is wrong!!!\\n',
       'vinum is %d, width is %d, height is %d, imagesize is %d\\n, snap num is %d, buf size is %d\\n',
       'Can\'t output the width(%d)!\\n', 'Enter mode 0!!!\\n', 'Enter mode 1!!!\\n', 'Enter mode 2!!!\\n', 'snapraw mode error!\\n',
       'func is %s,line is %d,snap paddr is 0x%x,imagesize is %d,width is %d,hegiht is %d,size is %d, addr is 0x%x,0x%x\\n',
       'Can not support this snapraw mode!!!', 'snapraw mode set to %d\\n', 'The directory name cannot exceed %d characters !!!\\n',
       'snapraw dir set to [%s]\\n', 'help:\\n', '\\t cmd:\\n', '\\t\\t snapraw\\n', '\\t\\t\\t use cmd \\" snapraw\\"\\n',
       '\\t\\t\\t please use this cmd: \\n\\t\\"echo snapraw sensornum savenum > /proc/jz/isp/isp-w02\\"\\n',
       '\\t\\t\\t \\"snapraw\\"  is cmd; \\n', '\\t\\t\\t \\"sensornum\\" is the num of sensor.\\n ',
       '\\t\\t\\t \\"savenum\\" is the num of you save raw picture.\\n ', 'snapraw timeout!\\n']
for s in stock:
    if '"'+s+'"' not in b: print('stock string missing: '+s); bad=1
for c,n in (('snapraw',7),('mode',4),('dir',3),('help',4)):
    if 'strncmp(buf, "%s", %d)' % (c,n) not in b: print('command compare %s/%d' % (c,n)); bad=1
sys.exit(bad)
EOF
}
out=$(run "$f") || { echo "check_t40_procfs_1103: failures:"; echo "$out" | head -40; exit 1; }
echo "check_t40_procfs_1103: ok (#1103 isp-w02 write like stock isp_vic_cmd_set, #1232 completion +0x2a0, #1254 timeout disarm)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/    .write = t40_isp_vic_cmd_set,.*//' \
	 's/isize = (nv12 ? w \* 3 >> 1 : w \* 2) \* h;/isize = (nv12 ? w * 3 : w * 2) * h;/' \
	 's/system_reg_read((vinum + 0x1e) \* 0x800 + 0x40)/system_reg_read((vinum + 0x1e) * 0x800 + 0x44)/' \
	 's/            ctl \&= ~(1U << 13);//' \
	 's/loops == 1 ? 0x4441 : 0x4440/loops == 1 ? 0x4440 : 0x4441/' \
	 's/for (tries = 0; tries < 50; tries++)/for (;;)/' \
	 's/uint32_t fmt = (uint8_t)fmt_arg, num = buf_num, pa = buf_phys;/uint32_t fmt = 0, num = buf_num, pa = buf_phys;/' \
	 's/r\[0x300 \/ 4\] = (num < 8 ? num << 16 | 0x80000020U : 0x80080020U) | fmt;/r[0x300 \/ 4] = 0x80080020U | fmt;/' \
	 's/uint8_t reserved_completion\[0x2a0 - 0x284\];/uint8_t reserved_completion[0x288 - 0x284];/' \
	 's/"%s\/snap%d.%s", t40_vic_dir_buf, nv12 ? i : loops - 1 + i \* 2,/"%s\/snap%d.%s", t40_vic_dir_buf, i,/' \
	 's/        isp_printf(1, "\\t\\t\\t \\"snapraw\\"  is cmd; \\n");//' \
	 's/strncmp(buf, "dir", 3)/strncmp(buf, "dir ", 4)/' \
	 's/        if (count >= 5) {/        if (count > 5) {/' \
	 's/            vic_mdma_irq_function0((void \*)vic_dev, (int)t40_snap_vinum, 0);//' \
	 's/    __asm__ volatile("" : : "r"(ispmem), "r"(g_abs_b436c));//' \
	 's/    for (n = t40_ispmem.head; n; n = n->next) {/    for (n = (void *)\&private_clk_enable; n; n = n->next) {/' \
	 's/                t40_snap_mdma_disarm(vic, vinum);//'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t40_procfs_1103: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t40_procfs_1103: mutation $n not detected"; exit 1; }
done
echo "check_t40_procfs_1103: $n mutations detected"
