#!/usr/bin/env python3
"""T40 #189 layout class: the two OEM .bss/.data objects the lifted code used to reach through stray anchors.

1. isp_vic_interrupt_service_routine: the 75 VIC interrupt counters (OEM .bss vic_err, 3 instances x 25) are the real object
   vic_irq_cnt[3][25].  No `&isp_memopt` / `&vic_err` anchor is left in the function, the 23 status-bit counters (bits 9..31)
   are bumped by one loop behind the bit test, the two DMA overflow counters behind bits 2 / 3 of the second status word and
   every exit returns 1 like the OEM (readable C since #539; behaviour: tools/ko_emu/oracle_t40_vic_isr.py).
2. ispcore_core_ops_init reads the 44-byte output format descriptors from the real table t40_isp_output_fmt (OEM isp_output_fmt,
   9 entries: name[32], id, bits per pixel, 0), not from `&sclk_name - 7384`.
Run with the vendor module against the compiled functions: tools/ko_emu/diff_vic_isr.py and diff_fmt_table.py.
Usage: t40_vic_layout_check.py [driver.c]"""
import os, re, sys
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "../driver/t40/tx_isp_t40_recovered.c")
text = open(src, encoding="utf-8", errors="replace").read()
bad = []

def func(name_sig):
    m = re.search(r"^" + re.escape(name_sig) + r"\n\{", text, re.M)
    if not m:
        bad.append("%s not found" % name_sig); return None
    i = m.start(); end = text.index("\n}\n", m.end()) + 2
    return text[i:end]

isr = func("int64_t isp_vic_interrupt_service_routine(uintptr_t a0, uint32_t a1)")
if isr:
    for stray in ("isp_memopt", "&vic_err", "sclk_name"):
        if stray in isr: bad.append("ISR still reaches the stray anchor %s" % stray)
    # readable C since #539 (behaviour proof: tools/ko_emu/oracle_t40_vic_isr.py): one loop for the 23 status-bit counters,
    # the two DMA overflow counters behind their bits (VIC 2 counts them without a print), every exit returns 1
    flat = re.sub(r"\s+", " ", isr)
    for what, pat in (("status bits 9..31 -> vic_irq_cnt[vic][bit - 9]",
                       "for (bit = 9; bit < 32; bit++) if (status & 1u << bit) vic_irq_cnt[vic][bit - 9]++;"),
                      ("dma bit 2 -> counter 23", "if (dma & 4) { vic_irq_cnt[vic][23]++;"),
                      ("dma bit 3 -> counter 24", "if (dma & 8) { vic_irq_cnt[vic][24]++;"),
                      ("VIC 2 dma bit 2 -> counter 23", "if (dma & 4) vic_irq_cnt[2][23]++;"),
                      ("VIC 2 dma bit 3 -> counter 24", "if (dma & 8) vic_irq_cnt[2][24]++;"),
                      ("VIC from the interrupt number", "vic = sd->irq[0] == a1 ? 0 : sd->irq[1] == a1 ? 1 : 2;"),
                      ("unmasked status", "status = ~mask & readl(")):
        if flat.count(pat) != 1: bad.append("ISR: %s: expected once: %s" % (what, pat))
    if len(re.findall(r"vic_irq_cnt\[", isr)) != 5: bad.append("ISR: vic_irq_cnt is bumped at other places than the five OEM ones")
    rets = re.findall(r"\breturn ([^;]+);", isr)
    if not rets or any(r.strip() != "1" for r in rets): bad.append("ISR exit does not return 1 (OEM: every exit returns 1): %s" % rets)

core = func("int64_t ispcore_core_ops_init(uintptr_t a0, uintptr_t a1)")
if core:
    if re.search(r"v1 = v1 - 7384;", core): bad.append("ispcore_core_ops_init still reads the format table through &sclk_name - 7384")
    if "t40_isp_output_fmt" not in core: bad.append("ispcore_core_ops_init does not use t40_isp_output_fmt")
OEM_FMT = [("YUV 4:2:0 semi planar, Y/CbCr", 0, 12), ("YUV 4:2:0 semi planar, Y/CrCb", 1, 12), ("YUV 4:2:2 semi planar, Y/CrCb", 2, 16),
           ("YUV 4:2:2 semi planar, Y/CbCr", 3, 16), ("YUV 4:2:2 semi planar, CrCb/Y", 4, 16), ("YUV 4:2:2 semi planar, CbCr/Y", 5, 16),
           ("RAW8, BGGR", 6, 8), ("RAW16, BGGR", 7, 16), ("undetermine", 0, 0)]
m = re.search(r"static const struct t40_isp_output_fmt t40_isp_output_fmt\[(\d+)\][^=]*=\s*\{(.*?)\n\};", text, re.S)
if not m: bad.append("t40_isp_output_fmt not found")
else:
    ents = re.findall(r'\{\s*"([^"]*)",\s*(\d+),\s*(\d+),\s*0\s*\}', m.group(2))
    got = [(n, int(i), int(b)) for n, i, b in ents]
    if m.group(1) != "9" or got != OEM_FMT: bad.append("t40_isp_output_fmt differs from the OEM isp_output_fmt: %s" % got)
    if not re.search(r"struct t40_isp_output_fmt \{\s*char name\[32\];\s*uint32_t id;\s*uint32_t bits;\s*uint32_t reserved;\s*\};", text):
        bad.append("struct t40_isp_output_fmt is not the OEM 44 byte entry")
if bad:
    print("t40_vic_layout_check: FAIL"); [print("  " + b) for b in bad]; sys.exit(1)
print("t40_vic_layout_check: ok (75 VIC counters, 9 format descriptors)")
