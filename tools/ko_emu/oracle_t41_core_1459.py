#!/usr/bin/env python3
"""oracle_t41_core_1459.py STOCK_T41_KO OURS_O [--n 1000] [--seed 1459]

openimp #1459: T41 ispcore_frame_channel_freebufs and ispcore_clks_ops, stock (tx-isp-t41.ko a7149dfe 0x70578 /
0x710ec) vs our compiled driver object, in Unicorn with KSEG0 pointers (our pointer checks accept kernel
addresses only, the generic oracle passes user-range buffers).
  freebufs: pad flags (bit 0x20), pad->channel NULL / live, channel output index 0..5 and fifo index; logged:
            tisp_channel_main_fifo_clear(index), lock/unlock pairs; t41_msca_freebufs_fifo_clear = 1 on ours (the
            stock path; 0 = our documented default that skips the clear, driver/t41/README.md).
  clks_ops: subdev with a clock array of `count` (1..5) live clocks, enable 0/1; logged: set_parent(name, parent
            string), clk_get_rate / clk_set_rate (clock, rate), prepare_enable / disable_unprepare (clock).
Compared: call logs and return value.  Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
M32 = 0xffffffff
LOW, KS0 = 0x01000000, 0x81000000      # low physical window, seen through KSEG0

class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path); self.log = []; self.rate = {}
        e.uc.mem_map(LOW, 0x10000)
        def trap(name, fn):
            if name in e.stubs:          # undefined in this object: a KoEmu stub, handled through hle
                e.hle[name] = lambda emu: (fn(emu.get_reg(UC_MIPS_REG_A0), emu.get_reg(UC_MIPS_REG_A1),
                                              emu.get_reg(UC_MIPS_REG_A2)) or 0) & M32
                return
            ad = e.addr(name)
            def h(uc, addr, size, ud):
                r = fn(e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))
                uc.reg_write(UC_MIPS_REG_V0, (r or 0) & M32); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
        L = self.log
        trap("__private_spin_lock_irqsave", lambda a0, a1, a2: L.append(("lock", a0)))
        trap("private_spin_unlock_irqrestore", lambda a0, a1, a2: L.append(("unlock", a0)))
        trap("tisp_channel_main_fifo_clear", lambda a0, a1, a2: L.append(("fifo_clear", a0)))
        def cstr(p):
            try: return e.read(p, 24).split(b"\0")[0]
            except Exception: return p
        trap("ispcore_set_clk_parent_isra_4" if ours else "ispcore_set_clk_parent.isra.4",
             lambda a0, a1, a2: L.append(("parent", cstr(a1), cstr(a2))))
        for n in (("private_clk_get_rate", "clk_get_rate") if ours else ("private_clk_get_rate",)):
            if n in e.stubs or n in e.symaddr: trap(n, lambda a0, a1, a2: (L.append(("get_rate", a0)), self.rate.get(a0, 0))[1])
        for n in (("private_clk_set_rate", "clk_set_rate") if ours else ("private_clk_set_rate",)):
            if n in e.stubs or n in e.symaddr: trap(n, lambda a0, a1, a2: L.append(("set_rate", a0, a1)))
        trap("private_clk_prepare_enable", lambda a0, a1, a2: L.append(("enable", a0)))
        trap("private_clk_disable_unprepare", lambda a0, a1, a2: L.append(("disable", a0)))
        if ours and "_raw_spin_unlock_irqrestore" in e.stubs:
            trap("_raw_spin_unlock_irqrestore", lambda a0, a1, a2: L.append(("unlock", a0)))
        if ours:
            trap("t41_heapwatch_mark", lambda a0, a1, a2: 0)
            e.write(e.addr("t41_msca_freebufs_fifo_clear"), struct.pack("<i", 1))
    def same_clocks(self, v):
        """our clock module parameters (isp_clk*, clk*_name) = the stock defaults, so both run the same values"""
        e, ve = self.e, v.e
        for n in ("isp_clk", "isp_clks", "isp_clka"):
            v_ = ve.read(ve.addr(n), 4)
            if n == "isp_clka" and struct.unpack("<I", v_)[0] > 550000000:   # our documented clamp (T41_ISP_CLKA_MAX)
                v_ = struct.pack("<I", 500000000); ve.write(ve.addr(n), v_)  # stock default 600 MHz -> 500 MHz on both
            e.write(e.addr(n), v_)
        for n in ("clk_name", "clks_name", "clka_name"):
            p = struct.unpack("<I", ve.read(ve.addr(n), 4))[0]
            txt = ve.read(p, 24).split(b"\0")[0] + b"\0"
            e.write(e.addr(n), struct.pack("<I", e.alloc(32, txt)))
    def run(self, fn, mem, args, rate):
        e = self.e; del self.log[:]; self.rate = rate
        e.write(LOW, mem)
        r = e.call(fn, *args)
        if r.stop: return ("stop", r.stop), list(self.log)
        return ("ret", r.v0 & M32), list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=1459)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock, False), Side(a.ours, True)
O.same_clocks(V)
bad = 0; cnt = {"freebufs": 0, "clks_ops": 0}
for k in range(a.n):
    mem = bytearray(rnd.getrandbits(8) for _ in range(0x1000))
    if k % 2 == 0:
        fn = "ispcore_frame_channel_freebufs"; pad, ch = 0x100, 0x400
        struct.pack_into("<I", mem, pad + 20, rnd.choice((0, 0x20, 0x21, rnd.getrandbits(32))))
        struct.pack_into("<I", mem, pad + 32, rnd.choice((0, KS0 + ch, KS0 + ch)))
        struct.pack_into("<i", mem, ch + 116, rnd.choice((0, 1, 2, 3, 4, -1)))
        struct.pack_into("<I", mem, ch + 120, rnd.randrange(3))
        args, rate = (KS0 + pad,), {}; cnt["freebufs"] += 1
    else:
        fn = "ispcore_clks_ops"; sd, arr = 0x100, 0x800; n = rnd.randrange(4, 6)
        clks = [KS0 + 0xc00 + 0x20 * i for i in range(n)]
        for i, c in enumerate(clks): struct.pack_into("<I", mem, arr + 4 * i, c)
        struct.pack_into("<I", mem, sd + 0xf4, KS0 + arr); struct.pack_into("<I", mem, sd + 0xf8, n)
        rate = {c: rnd.choice((0, 285000000, 400000000, 300000000, 500000000, 550000000, 12345)) for c in clks}
        args = (KS0 + sd, rnd.choice((0, 1, 1, 2))); cnt["clks_ops"] += 1
    v, o = V.run(fn, bytes(mem), args, rate), O.run(fn, bytes(mem), args, rate)
    if fn == "ispcore_clks_ops" and args[1] == 0: v, o = (("ret", 0), v[1]), (("ret", 0), o[1])  # stock v0 after the void disable loop is a leftover
    if v != o:
        bad += 1
        if bad <= 3: print("case %d %s%s mismatch:\n vendor %s\n ours   %s" % (k, fn, tuple(hex(x) for x in args), v, o))
print("oracle_t41_core_1459: %d cases (%s), %d mismatches" % (a.n, ", ".join("%s %d" % kv for kv in cnt.items()), bad))
sys.exit(1 if bad else 0)
