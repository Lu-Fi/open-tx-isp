#!/usr/bin/env python3
"""oracle_t40_ccm_dn_1931.py OEM.ko [cases]   (openimp #1931)

Runs the stock tisp_ccm_dn_params_refresh (tx-isp-t40.ko 0x704e0) in Unicorn on generated parameter blocks and prints the
register writes and the flag byte left behind, one line per case.  tests/t40_ccm_dn_1931_vendor.txt is this output; the host
test tests/check_t40_ccm_dn_1931.sh generates the same blocks and runs the driver function.  No vendor data in the output.
The state before the call is the one of a running stream: flag byte 0, EV and CT unchanged since the last update.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

class Rnd:
    def __init__(self, s): self.x = s
    def __call__(self, n):
        self.x = (self.x * 1103515245 + 12345) & 0xffffffff
        return ((self.x >> 16) & 0x7fff) % n

def bank(r):
    d = bytearray(452)
    struct.pack_into("<3H4B", d, 0, r(2), r(64), r(64), r(256), r(256), r(256), r(16))
    for o in (0xc, 0x30, 0x54, 0x78, 0x9c, 0xc0):
        for k in range(9):
            v = r(0x900)
            struct.pack_into("<I", d, o + 4 * k, v if v < 0x600 else 0x4000 - (v - 0x600) - 1)
    a0 = 2500 + r(800); a1 = a0 + 300 + r(900); a2 = a1 + 300 + r(1500)
    struct.pack_into("<3H", d, 0xe4, a0, a1, a2)
    for t, s in ((0xec, 0x110), (0x158, 0x17c)):
        e = 0
        for k in range(9):
            e += 10 + r(3000); struct.pack_into("<I", d, t + 4 * k, e); struct.pack_into("<I", d, s + 4 * k, r(257))
    return bytes(d)

def state(r, d):
    d = bytearray(d); ev = 100 + r(20000); ct = 2000 + r(6000)
    d[0] = 0
    struct.pack_into("<2I", d, 4, ev, ev); struct.pack_into("<2H", d, 0x10, ct, ct)
    z = r(5); struct.pack_into("<2H", d, 0x16, z, z); struct.pack_into("<I", d, 0x1c, r(257))
    for k in range(9): struct.pack_into("<I", d, 0x8c + 4 * k, r(0x600))
    return bytes(d)

def main():
    oem = KoEmu(sys.argv[1], hle={"printk": lambda e: 0, "isp_printf": lambda e: 0}, max_insns=2_000_000)
    log = []; ad = oem.symaddr["system_reg_write"]; S = oem.symaddr
    def hook(uc, addr, size, ud):
        log.append((oem.get_reg(UC_MIPS_REG_A0), oem.get_reg(UC_MIPS_REG_A1)))
        oem.set_reg(UC_MIPS_REG_V0, 0); oem.set_reg(UC_MIPS_REG_PC, oem.get_reg(UC_MIPS_REG_RA))
    oem.uc.hook_add(UC_HOOK_CODE, hook, None, ad, ad)
    inter0 = oem.read(S["stMainCcmInterOri"], 228)
    for c in range(int(sys.argv[2]) if len(sys.argv) > 2 else 40):
        r = Rnd(c + 1); oem.heap_reset(); log.clear()
        nb = oem.alloc(0x18ff4, bytes(0x18ff4)); outer = oem.alloc(452, bytes(452))
        oem.write(nb + 0x10528, bank(r)); oem.write(S["stMainCcmInterOri"], state(r, inter0))
        oem.write(S["tparamsN"], struct.pack("<I", nb)); oem.write(S["stMainCcmOuter"], struct.pack("<I", outer))
        t = oem.call("tisp_ccm_params_transmit", S["pstMainCcmOri"], outer, S["stMainCcmInterOri"]); assert not t.stop, t.stop
        t = oem.call("tisp_ccm_dn_params_refresh", 0); assert not t.stop, t.stop
        print("%d %d %s" % (c + 1, oem.read(S["stMainCcmInterOri"], 1)[0], " ".join("%x=%x" % w for w in log)))
main()
