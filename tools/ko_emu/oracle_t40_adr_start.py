#!/usr/bin/env python3
"""oracle_t40_adr_start.py STOCK_T40_KO OURS_NOINLINE_O   (openimp #2678)

The previous ADR block curves (24 x 14 words) that the rate limiter of the first frames starts from: stock
tisp_adr_main_init (tx-isp-t40.ko e48557c2 0x575e0, copy at 0x57a84) against our t40_adr_init, both run on the same
tuning bank.  Our context is one allocation, so the stock block has to be found in it.  Exit 0 = found."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t41_dev1906 as B
B.WIN = 0x1000000; B.ARENA = B.KS0 + 0x100000
W, H, BANK = 3840, 2160, B.KS0 + 0x40000

def init(path, ours):
    s = B.Side(path, ours); e = s.e; e.max_insns = 20_000_000
    def zalloc(n, *_): a = s.h_alloc(n); e.write(a, bytes(n)); return a
    for n in ("vzalloc", "private_vzalloc", "kzalloc", "kmalloc_order", "private_vmalloc", "vmalloc", "__get_free_pages"): s.trap(n, zalloc)
    for n in ("mips_dma_map", "dma_cache_sync", "wake_up_process", "__might_sleep"): s.trap(n, lambda *_: 0)
    s.seed = 1; s.rnd_regs = False; s.ptr = B.ARENA; e.gp = B.KS0 + 0xc000
    e.write(e.addr("tparamsN"), struct.pack("<I", BANK))
    r = e.call("t40_adr_init" if ours else "tisp_adr_main_init", W, H)
    return s, r

v, rv = init(sys.argv[1], 0)
want = v.e.read(struct.unpack("<I", v.e.read(v.bss(17808), 4))[0], 672)
if len(set(struct.unpack("<14h", want[:28]))) != 14: sys.exit("oracle_t40_adr_start: could not run: no stock curves (stop %s)" % rv.stop)
o, ro = init(sys.argv[2], 1)
if not o.allocs: sys.exit("oracle_t40_adr_start: could not run: no context allocated (stop %s)" % ro.stop)
ok = any(want in o.e.read(a, n) for a, n in o.allocs if n >= 672)
print("oracle_t40_adr_start: stock starts from %s, ours %s" % (list(struct.unpack("<14h", want[:28])), "the same (24 blocks)" if ok else "from something else"))
sys.exit(0 if ok else 1)
