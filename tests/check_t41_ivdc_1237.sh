#!/bin/sh
# openimp #1237: T41 IVDC direct mode like stock tx-isp-t41.ko 4bf4e6fb (Ghidra vendor41l):
#  ispcore_frame_channel_reqbufs 0x7f598 stores the count when bit 5 is clear; QBUF of frame channel 0 after
#  the REQBUFS count only counts (g_banks); streamoff resets g_banks for channel 0 (0x211e4); the ISR 0x74494
#  completes channel 0 on bit 13 / 20 and refills the MSCA FIFO with 0x80000000 on bit 0.
# openimp #1257: tisp_msca_chx_cfg_load gives channel 0 the 4096-byte IVDC stride when ISP 0x100 == 5 (stock 0x6008c);
# ivdc_disable_irq calls irqdev.disable_irq like stock 1.2.5 0xd158 (no 'Unbalanced enable for IRQ 21').
# usage: check_t41_ivdc_1237.sh [--mutate] <driver/t41 dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver/t41}; F=$D/tx_isp_t41_recovered.c
chk() {
  python3 -I - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(name):
    m = re.search(r'\n[a-z_0-9 ]*\b' + name + r'\([^;{]*\)\s*\{(.*?)\n\}', s, re.S)
    return m.group(1) if m else ''
c = [
 ('reqbufs', re.search(r'if \(!flag\) \{', body('ispcore_frame_channel_reqbufs'))),
 ('qbuf g_banks', re.search(r'direct_mode &&\s*\+\+g_banks > g_banks_sum', body('t41_frame_channel_qbuf_clean'))),
 ('qbuf no ivdc sync', re.search(r'\(int32_t\)vbuf\[TX_ISP_FRAME_WORD_DMA\] >= 0 \|\| !direct_mode', body('t41_frame_channel_qbuf_clean'))),
 ('streamoff g_banks', re.search(r'0x2dc\) == 0 && direct_mode\)\s*g_banks = 0;', body('tx_isp_t41_frame_channel_streamoff'))),
 ('isr bit13/20', re.search(r'BIT\(13\)\) && \(ivdc_vb_type & 0xff\) == 1\) \|\|\s*\(\(status0 & BIT\(20\)\) && \(ivdc_vb_type & 0xff\) == 0', s)),
 ('disable_irq calls irqdev.disable_irq (#1257)', re.search(r'enabled == 1\) \{\s*sd->irqdev\.disable_irq\(&sd->irqdev, 0\);\s*sd->irqdev\.enabled = 0;', body('ivdc_disable_irq'))),
 ('msca ch0 IVDC stride 0x1000 (#1257)', re.search(r'if \(channel == 0 && system_reg_read\(0x100U\) == 5U\) \{\s*system_reg_write\(0x0f0180U, 0x1000U\);\s*system_reg_write\(0x0f0198U, 0x1000U\);', body('tisp_msca_chx_cfg_load'))),
 ('isr refill', re.search(r'if \(direct_mode\) \{[^}]*tisp_msca_addr_fifo_write\([^;]*0x80000000U, 0x81000000U\);', s, re.S)),
]
bad = [n for n, ok in c if not ok]
print("t41_ivdc_1237:", "ok" if not bad else "FAIL " + ",".join(bad))
sys.exit(1 if bad else 0)
PY
}
chk "$F" || exit 1
if [ $MUT = 1 ]; then
  T=$(mktemp); sed 's/    if (!flag) {/    if (flag) {/' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_1237: mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_1237: mutation caught"
  T=$(mktemp); sed '/^        sd->irqdev.disable_irq(&sd->irqdev, 0);$/d' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_1237: #1257 mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_1237: #1257 mutation caught"
fi
