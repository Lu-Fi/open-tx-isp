#!/usr/bin/env python3
"""oracle_t40_set_input_539.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40]

T40 subdev_sensor_ops_set_input(vin, int in[2]): the vendor tx-isp-t40.ko 0x67d4 against ours (OUR_T40_O from
tests/t40_recovered_o.sh --noinline) in Unicorn (openimp #539).  Random VIN device (inside a 1024-byte random
block, so a store outside its 352 bytes shows), 0..3 listed sensor objects plus one unlisted, random slot table,
state words, input count, event callbacks (also NULL, also one that clears its own pointer) with planned results,
NULL arguments.
Compared: return value, ordered callee log (mutex lock/unlock, both event callbacks with arguments, isp_printf as the
rendered line), the VIN block, every sensor object, the two input words.
Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; BLK = 1024; VOFF = 64; SBLK = 832; CB = 0x71000000
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")
FN = "subdev_sensor_ops_set_input"


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); self.log = []; self.c = None
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        put("isp_printf", self.h_print)
        put("private_mutex_lock", lambda _: self.ret(("mutex_lock", self.rel(self.a(0))), 0x3333))
        put("private_mutex_unlock", lambda _: self.ret(("mutex_unlock", self.rel(self.a(0))), 0x4444))
        e.uc.mem_map(CB, 0x1000)               # event callbacks: one slot for the VIN, one per sensor object
        for k in range(8):
            e.stubname[CB + 16 * (k + 1)] = "cb%d" % k; e.hle["cb%d" % k] = (lambda k: lambda _: self.h_cb(k))(k)
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return self.g((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[n])
    def cstr(self, a):
        try: return self.e.read(a, 160).split(b"\0")[0].decode("latin1")
        except Exception: return "<bad address %#x>" % a
    def rel(self, v):
        for name, base, n in self.objs:
            if base - VOFF <= v < base - VOFF + n: return "%s%+d" % (name, v - base)
        return v
    def ret(self, entry, rv):
        self.log.append(entry); return (rv, self.g(UC_MIPS_REG_V1))
    def h_cb(self, k):
        self.log.append(("event", k, self.rel(self.a(0)), self.a(1), self.rel(self.a(2))))
        rv = self.rets.pop(0) if self.rets else 0
        if self.c["clear"] and self.a(1) == 0x1000001 and self.a(2): self.e.write(self.a(0) + 128, u32(0))   # callback unregisters itself
        return (rv, self.g(UC_MIPS_REG_V1))
    def h_print(self, _):                     # the rendered line: what reaches the kernel log
        reg = [self.a(k) for k in range(4)] + list(struct.unpack("<8I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[2:])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            return self.cstr(v) if t == "s" else str(v)
        self.log.append(("isp_printf", reg[0], SPEC.sub(conv, self.cstr(reg[1])))); return (0x7777, self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.rets = list(c["rets"]); self.objs = []
        blk = e.alloc(BLK, c["blk"]); vin = blk + VOFF; self.objs.append(("vin", vin, BLK))
        names = [e.alloc(16, b"sensor%d\0" % k) for k in range(4)]; sens = []
        for k, s in enumerate(c["sens"]):
            b = bytearray(s["blk"]); o = VOFF
            b[o + 128:o + 132] = u32(CB + 16 * (k + 2) if s["cb"] else 0); b[o + 280:o + 284] = u32(s["index"])
            b[o + 380:o + 382] = struct.pack("<H", s["slot"]); b[o + 396:o + 400] = u32(names[k])
            p = e.alloc(SBLK, b) + VOFF; sens.append(p); self.objs.append(("sensor%d" % k, p, SBLK))
        listed = [p for p, s in zip(sens, c["sens"]) if s["listed"]]; head = vin + 276
        chain = [head] + [p + 288 for p in listed] + [head]
        for x, y in zip(chain, chain[1:]): e.write(x, u32(y))
        e.write(vin + 128, u32(CB + 16 if c["vin_cb"] else 0))
        e.write(vin + 116, u32(CB + 32 + 16 * 5 if c["ghost_cb"] else 0))      # "sensor" head - 288: its event word
        e.write(vin + 368, struct.pack("<H", c["ghost_slot"]))                 # ... and its slot number
        for k, v in enumerate(c["slots"]): e.write(vin + 284 + 4 * k, u32(sens[v] if v is not None else 0))
        for k, v in enumerate(c["state"]): e.write(vin + 312 + 4 * k, u32(v))
        e.write(vin + 328, u32(c["input_num"]))
        arg = e.alloc(32, u32(*c["arg"]) + bytes(24)); self.objs.append(("in", arg + VOFF, 32))
        self.objs[-1] = ("in", arg, 32 + VOFF)
        r = e.call(FN, vin if c["have_vin"] else 0, arg if c["have_arg"] else 0)
        v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        return (r.stop, v0, tuple(self.log), e.read(blk, BLK), tuple(e.read(p - VOFF, SBLK) for p in sens), e.read(arg, 32))


def gen(rnd):
    ch = rnd.choice; n = rnd.randrange(5)
    sens = [{"blk": rnd.randbytes(SBLK), "cb": ch([1, 1, 1, 0]), "index": ch([0, 1, 2, 3, k]), "slot": ch([0, 1, 2, 3, k]),
             "listed": k < n - 1 or ch([0, 1])} for k in range(n)]
    return {"blk": rnd.randbytes(BLK), "sens": sens, "vin_cb": ch([1, 1, 1, 0]), "ghost_cb": ch([0, 0, 1]), "ghost_slot": rnd.randrange(4),
            "slots": [ch([None] + list(range(n)) * 2) for _ in range(4)], "state": [ch([4, 3, 3, 2, rnd.randrange(1 << 32)]) for _ in range(4)],
            "input_num": ch([1, 1, 2, 0, rnd.randrange(1 << 32)]), "arg": (ch([0, 0, 1, 1, rnd.randrange(1 << 32)]), rnd.randrange(4)),
            "rets": [ch([0, 0, 0, 0, 1, M, -22 & M, rnd.randrange(1 << 32)]) for _ in range(6)],
            "clear": ch([0] * 7 + [1]), "have_vin": ch([1] * 15 + [0]), "have_arg": ch([1] * 15 + [0])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; names = ("stop", "return value", "log", "VIN block", "sensor objects", "input words")
    for k in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if rv != ro:
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d in=%s slots=%s: %s" % (k, c["arg"], c["slots"], ", ".join(n for n, x, y in zip(names, rv, ro) if x != y)))
                if rv[:2] != ro[:2]: print("  stop/return vendor %s %s ours %s %s" % (rv[0], rv[1], ro[0], ro[1]))
                for j in range(max(len(rv[2]), len(ro[2]))):
                    p = rv[2][j] if j < len(rv[2]) else None; q = ro[2][j] if j < len(ro[2]) else None
                    if p != q: print("  log[%d] vendor %s\n         ours   %s" % (j, p, q)); break
                if rv[3] != ro[3]:
                    d = [j - VOFF for j in range(0, BLK, 4) if rv[3][j:j + 4] != ro[3][j:j + 4]]; print("  VIN words differ at offsets %s" % d[:8])
    n = size // 4; cov = len(seen)
    if cov != n: print("vendor instructions not run: %s" % " ".join("%#x" % (x - VA) for x in range(VA, VA + size, 4) if x not in seen))
    print("%s: %d cases, %d mismatches, vendor instructions run %d/%d" % (FN, a.n, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
