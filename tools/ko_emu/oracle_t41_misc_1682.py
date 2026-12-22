#!/usr/bin/env python3
"""oracle_t41_misc_1682.py STOCK_T41_KO OURS_O [--n 2000] [--seed 1682]

openimp #1682 / #1683 / #539: T41 subdev_sensor_ops_release_all_sensor and ispcore_frame_channel1_debug_qbuf, stock
(tx-isp-t41.ko a7149dfe 0x63ec / 0x6f618) vs our compiled driver object, in Unicorn with KSEG0 pointers.
  release_all_sensor: sd NULL / live, devnode state sd+304, a circular sensor list at sd+276 of 0..4 nodes with
      type node+40 = 1 (I2C: client node-20, adapter client+24 NULL / live), 2 (SPI) or another value.
      Logged: i2c_put_adapter, i2c_unregister_device, isp_printf.  Compared: log, return, all memory.
  channel1_debug_qbuf: pad / subdev / core / channel / buffer NULL, ERR_PTR or live, channel format chan+12,
      width / height, isp_nv12_wbit / hbit alignments, debug device core+560 NULL / live.  Logged: lock / unlock,
      isp_printf (texts, line, stack args), the device op (dev, cmd, the 3 record words).  Compared: log, return,
      all memory.  Our extra NULL-op skip is not exercised (op always live).
Every stock instruction of both functions must run.  Exit 0 = all equal.  Nothing of the vendor module is stored."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_SP)
M32 = 0xffffffff
LOW, KS0 = 0x01000000, 0x81000000
OP = 0xf000                            # debug device op trap (KSEG0 code address)
FNS = ("subdev_sensor_ops_release_all_sensor", "ispcore_frame_channel1_debug_qbuf")

class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path); self.log = []
        e.uc.mem_map(LOW, 0x10000)
        L = self.log; A = lambda r: e.get_reg(r)
        def cstr(p):
            try: return e.read(p, 64).split(b"\0")[0]
            except Exception: return p
        def stk(i): return struct.unpack("<I", e.read(A(UC_MIPS_REG_SP) + 16 + 4 * i, 4))[0]
        def trap(names, fn):
            hit = 0
            for name in names:
                if name in e.stubs:
                    e.hle[name] = lambda emu: (fn() or 0) & M32; hit = 1
                elif name in e.symaddr:
                    ad = e.addr(name)
                    def h(uc, addr, size, ud):
                        r = fn(); uc.reg_write(UC_MIPS_REG_V0, (r or 0) & M32); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
                    e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad); hit = 1
            if not hit: raise SystemExit("oracle_t41_misc_1682: %s not found in %s" % (names, path))
        def printf():
            t = ("printf", A(UC_MIPS_REG_A0), cstr(A(UC_MIPS_REG_A1)), cstr(A(UC_MIPS_REG_A2)), A(UC_MIPS_REG_A3), cstr(stk(0)), stk(1))
            if b"buf = %p" in t[2]: t += (stk(2), stk(3))
            L.append(t)
        trap(("isp_printf",), printf)
        trap(("private_i2c_put_adapter", "i2c_put_adapter"), lambda: L.append(("put_adapter", A(UC_MIPS_REG_A0))))
        trap(("private_i2c_unregister_device", "i2c_unregister_device"), lambda: L.append(("unregister", A(UC_MIPS_REG_A0))))
        trap(("__private_spin_lock_irqsave", "_raw_spin_lock_irqsave"), lambda: L.append(("lock", A(UC_MIPS_REG_A0))) or 0)
        trap(("private_spin_unlock_irqrestore", "_raw_spin_unlock_irqrestore"),
             lambda: L.append(("unlock", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        def op(uc, addr, size, ud):
            rec = struct.unpack("<3I", e.read(A(UC_MIPS_REG_A2), 12))
            L.append(("op", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1)) + rec)
            uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, op, begin=KS0 + OP, end=KS0 + OP)
        if ours:
            for n in ("t41_heapwatch_mark", "t41_note"):
                if n in e.symaddr or n in e.stubs: trap((n,), lambda: 0)
        self.wh = (e.addr("isp_nv12_wbit"), e.addr("isp_nv12_hbit"))
    def run(self, fn, mem, args, wh):
        e = self.e; del self.log[:]
        e.write(LOW, mem)
        for ad, v in zip(self.wh, wh): e.write(ad, struct.pack("<I", v))
        r = e.call(fn, *args)
        return (("stop", r.stop) if r.stop else ("ret", r.v0 & M32)), e.read(LOW, 0x10000), list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1682)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock, False), Side(a.ours, True)
cov, rng = set(), []
for n in FNS:
    sym = [x for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == n][0]
    lo = V.e.addr(n); rng.append((lo, lo + sym["st_size"]))
    V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: cov.add(ad), begin=lo, end=lo + sym["st_size"] - 1)
ERR = lambda: (-rnd.randrange(1, 4096)) & M32
P = lambda off: KS0 + off
bad = 0; cnt = {}
for k in range(a.n):
    fn = FNS[k % 2]
    mem = bytearray(rnd.getrandbits(8) for _ in range(0x10000))
    wh = (rnd.choice((1, 2, 4, 8, 16, 32, 64)), rnd.choice((1, 2, 4, 8, 16)))
    if fn == FNS[0]:
        sd, head = 0x100, 0x100 + 276
        struct.pack_into("<I", mem, sd + 304, rnd.choice((1, 0, 0, 0, 2, rnd.getrandbits(32))))
        n = rnd.randrange(5); nodes = [0x1000 + 0x200 * i for i in range(n)]
        ring = [head] + nodes
        for i, x in enumerate(ring):
            struct.pack_into("<I", mem, x, P(ring[(i + 1) % len(ring)]))
            struct.pack_into("<I", mem, x + 4, P(ring[i - 1]))
        for i, x in enumerate(nodes):
            struct.pack_into("<I", mem, x + 40, rnd.choice((1, 1, 2, 2, 0, 3, rnd.getrandbits(32))))
            cl = 0x3000 + 0x40 * i
            struct.pack_into("<I", mem, x - 20, P(cl))
            struct.pack_into("<I", mem, cl + 24, rnd.choice((0, P(0x4000 + 0x40 * i))))
        args = (rnd.choice((0,) + (P(sd),) * 12),)
        key = "release"
    else:
        pad, sd, core, chan, buf, dev = 0x100, 0x200, 0x400, 0x800, 0xa00, 0xc00
        c = rnd.random(); struct.pack_into("<I", mem, pad, 0 if c < 0.05 else ERR() if c < 0.1 else P(sd))
        c = rnd.random(); struct.pack_into("<I", mem, sd + 268, 0 if c < 0.08 else ERR() if c < 0.12 else P(core))
        c = rnd.random(); struct.pack_into("<I", mem, pad + 32, 0 if c < 0.1 else ERR() if c < 0.14 else P(chan))
        struct.pack_into("<I", mem, chan + 12, rnd.choice((0, 1, 1, 2, 3, rnd.getrandbits(32))))
        struct.pack_into("<I", mem, chan + 4, rnd.choice((1920, 1280, 640, 642, rnd.getrandbits(12))))
        struct.pack_into("<I", mem, chan + 8, rnd.choice((1080, 720, 360, 361, rnd.getrandbits(12))))
        struct.pack_into("<I", mem, core + 560, rnd.choice((0, P(dev), P(dev))))
        struct.pack_into("<I", mem, dev + 156, P(OP))
        c = rnd.random(); vb = 0 if c < 0.05 else ERR() if c < 0.1 else P(buf)
        args = (P(pad), vb)
        key = "qbuf"
    v, o = V.run(fn, bytes(mem), args, wh), O.run(fn, bytes(mem), args, wh)
    key += " " + (v[0][0] if v[0][0] == "stop" else "ret%d" % (v[0][1] - (1 << 32) if v[0][1] >> 31 else v[0][1]))
    cnt[key] = cnt.get(key, 0) + 1
    if v != o:
        bad += 1
        if bad <= 3:
            db = [hex(i) for i in range(0x10000) if v[1][i] != o[1][i]][:8]
            print("case %d %s%s mismatch: ret %s / %s mem %s\n vendor %s\n ours   %s" % (k, fn, tuple(hex(x) for x in args), v[0], o[0], db, v[2][:8], o[2][:8]))
tot = sum((hi - lo) // 4 for lo, hi in rng); miss = [V.e.where(x) for lo, hi in rng for x in range(lo, hi, 4) if x not in cov]
print("stock coverage %d/%d instructions%s" % (tot - len(miss), tot, (" missing " + " ".join(miss[:8])) if miss else ""))
print("oracle_t41_misc_1682: %d cases (%s), %d mismatches" % (a.n, ", ".join("%s %d" % kv for kv in sorted(cnt.items())), bad + len(miss)))
sys.exit(1 if bad or miss else 0)
