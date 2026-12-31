#!/usr/bin/env python3
"""oracle_t40_lsc_dn_2564.py OEM.ko [cases]   (openimp #2564)

Runs stock tisp_lsc_init, tisp_lsc_ct_update, tisp_lsc_gain_update and then tisp_lsc_dn_params_refresh (tx-isp-t40.ko
0x38350) with a second bank in Unicorn and prints, per case, the CT, the gain, the config registers and a CRC of the mesh
that tisp_lsc_real_write_lut streams.  tests/t40_lsc_dn_2564_vendor.txt is this output; tests/check_t40_lsc_dn_2564.sh runs
the driver functions on the same blocks.  The blocks are generated, no vendor data in the output.
"""
import os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

W, H, CELL = 640, 360, 0x40
ROWS, STRIDE = H // CELL + 2, (W // CELL + 2) & ~1
WORDS = ROWS * STRIDE // 2 * 3

class Rnd:
    def __init__(self, s): self.x = s
    def __call__(self, n):
        self.x = (self.x * 1103515245 + 12345) & 0xffffffff
        return ((self.x >> 16) & 0x7fff) % n

def bank(r):
    d = bytearray(0xa324)
    struct.pack_into("<4H", d, 0, r(4), STRIDE // 2, CELL, CELL)
    for o in (8, 16): struct.pack_into("<4H", d, o, r(2), 0, 2 + r(30), 0)
    for o in (24, 46):
        for k in range(11): struct.pack_into("<H", d, o + 2 * k, r(256))
    struct.pack_into("<H", d, 68, r(2)); struct.pack_into("<H", d, 120, WORDS)
    c = 2000
    for k in range(4):
        c += 200 + r(1500); struct.pack_into("<H", d, 122 + 2 * k, c)
    for o in (292, 14116, 27940):
        for k in range(WORDS): struct.pack_into("<I", d, o + 4 * k, r(4096) << 12 | r(4096))
    return bytes(d)

def main():
    e = KoEmu(sys.argv[1], hle={"printk": lambda e: 0, "isp_printf": lambda e: 0, "kfree": lambda e: 0, "_raw_spin_lock_irqsave": lambda e: 0, "_raw_spin_unlock_irqrestore": lambda e: 0,
                             "__kmalloc": lambda e: e.alloc(e.get_reg(UC_MIPS_REG_A0))}, max_insns=5_000_000)
    log = []; S = e.symaddr; ad = S["system_reg_write"]
    def hook(uc, addr, size, ud):
        log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    e.uc.hook_add(UC_HOOK_CODE, hook, None, ad, ad)
    def call(n, *a):
        t = e.call(n, *a); assert not t.stop, (n, t.stop); return t
    for c in range(int(sys.argv[2]) if len(sys.argv) > 2 else 32):
        r = Rnd(c + 1); e.heap_reset()
        day, night = bank(r), bank(r); ct = 1900 + r(7000); gain = r(12) << 16 | r(0x7fff)
        nb = e.alloc(0x18ff4, bytes(0x18ff4)); e.write(S["tparamsN"], struct.pack("<I", nb))
        e.write(nb + 13036, day)
        call("tisp_lsc_init", 0, W, H)
        call("tisp_lsc_ct_update", 0, 0, ct, 0, 100, 0); call("tisp_lsc_gain_update", 0, 0, gain, 0)
        e.write(nb + 13036, night); log.clear()
        call("tisp_lsc_dn_params_refresh", 0); call("tisp_lsc_real_write_lut", 0)
        cfg = [w for w in log if w[0] < 0x50000]; lut = [w for w in log if w[0] >= 0x50000]
        print("%d %d %x %s %d %08x" % (c + 1, ct, gain, " ".join("%x=%x" % w for w in cfg), len(lut),
                                       zlib.crc32(b"".join(struct.pack("<2I", *w) for w in lut))))
main()
