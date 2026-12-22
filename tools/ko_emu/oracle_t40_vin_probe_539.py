#!/usr/bin/env python3
"""oracle_t40_vin_probe_539.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 40]

T40 tx_isp_vin_probe(pdev): the vendor tx-isp-t40.ko 0x6b0c against ours (OUR_T40_O from tests/t40_recovered_o.sh
--noinline) in Unicorn (openimp #539).  Random platform device bytes and platform data, planned results of
private_kmalloc (also NULL) and tx_isp_subdev_init (also errors); every callee is logged with its arguments
(addresses relative to the VIN device / as symbol), isp_printf with its rendered line.  The VIN device is handed out
inside a 2048-byte random block, so a store outside its 352 bytes shows.
Compared: return value, ordered callee log, the whole 2048-byte block, the platform device bytes.
Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.

Differences on purpose:
  - VIN + 56: the vendor stores &video_input_cmd_fops, ours &t40_isp_proc_fops[0] (the open /proc/jz/isp/isp-w00
    file operations, #1119); compared as one token;
  - third argument of private_raw_mutex_init (lock class key) is not compared;
  - ours prints one "t40-core-ops:" line through printk (regtrace_core_ops_arg), not compared.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; BLK = 2048
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.log = []; self.c = None
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        put("private_kmalloc", self.h_alloc); put("memset", self.h_memset); put("isp_printf", self.h_print)
        put("private_raw_mutex_init", lambda _: self.ret(("mutex_init", self.rel(self.a(0)), self.cstr(self.a(1))), 0))
        put("tx_isp_subdev_init", lambda _: self.ret(("subdev_init", self.rel(self.a(0)), self.rel(self.a(1)), self.rel(self.a(2))), self.c["rv"]))
        put("private_kfree", lambda _: self.ret(("kfree", self.rel(self.a(0))), 0x1111))
        put("private_platform_set_drvdata", lambda _: self.ret(("set_drvdata", self.rel(self.a(0)), self.rel(self.a(1))), 0x2222))
        if ours:
            for name in ("printk", "t40_printk"): put(name, lambda _: (0, self.g(UC_MIPS_REG_V1)))
        self.fops = e.symaddr["t40_isp_proc_fops" if ours else "video_input_cmd_fops"]; self.ops = e.symaddr["vin_subdev_ops"]
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return self.g((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[n])
    def cstr(self, a):
        try: return self.e.read(a, 160).split(b"\0")[0].decode("latin1")
        except Exception: return "<bad address %#x>" % a
    def rel(self, v):
        if self.vin and self.vin <= v < self.vin + BLK: return "vin+%d" % (v - self.vin)
        if v == self.pdev: return "pdev"
        if v == self.ops: return "vin_subdev_ops"
        return v
    def ret(self, entry, rv):
        self.log.append(entry); return (rv, self.g(UC_MIPS_REG_V1))
    def h_alloc(self, _):
        self.log.append(("kmalloc", self.a(0), self.a(1)))
        if not self.c["alloc"]: return (0, self.g(UC_MIPS_REG_V1))
        self.vin = self.e.alloc(BLK, self.c["blk"]); return (self.vin, self.g(UC_MIPS_REG_V1))
    def h_memset(self, _):
        dst, v, n = self.a(0), self.a(1), self.a(2); self.log.append(("memset", self.rel(dst), v, n))
        if n <= BLK: self.e.write(dst, bytes([v & 255]) * n)
        return (dst, self.g(UC_MIPS_REG_V1))
    def h_print(self, _):                     # the rendered line: what reaches the kernel log
        reg = [self.a(k) for k in range(4)] + list(struct.unpack("<8I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[2:])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            return self.cstr(v) if t == "s" else str(v)
        self.log.append(("isp_printf", reg[0], SPEC.sub(conv, self.cstr(reg[1])))); return (0x7777, self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.vin = 0
        pdata = e.alloc(8, c["pdata"]); pd = bytearray(c["pdev"]); pd[92:96] = u32(pdata); self.pdev = e.alloc(len(pd), pd)
        r = e.call("tx_isp_vin_probe", self.pdev); v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        blk = None
        if self.vin:
            blk = bytearray(e.read(self.vin, BLK))
            if struct.unpack("<I", blk[56:60])[0] == self.fops: blk[56:60] = b"FOPS"
            blk = bytes(blk)
        return (r.stop, v0, tuple(self.log), blk, e.read(self.pdev, len(pd)) == bytes(pd))


def gen(rnd):
    ch = rnd.choice
    return {"pdev": rnd.randbytes(256), "pdata": rnd.randbytes(8), "blk": rnd.randbytes(BLK), "alloc": ch([1, 1, 1, 1, 0]),
            "rv": ch([0, 0, 0, 1, M, -12 & M, -22 & M, rnd.randrange(1 << 32)])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1)
    fn = "tx_isp_vin_probe"; VA = V.e.symaddr[fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; names = ("stop", "return value", "log", "device block", "pdev kept")
    for k in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if rv != ro:
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d alloc=%d rv=%#x: %s" % (k, c["alloc"], c["rv"], ", ".join(n for n, x, y in zip(names, rv, ro) if x != y)))
                if rv[1] != ro[1]: print("  return vendor %s ours %s" % (rv[1], ro[1]))
                for j in range(max(len(rv[2]), len(ro[2]))):
                    p = rv[2][j] if j < len(rv[2]) else None; q = ro[2][j] if j < len(ro[2]) else None
                    if p != q: print("  log[%d] vendor %s\n         ours   %s" % (j, p, q)); break
                if rv[3] and ro[3] and rv[3] != ro[3]:
                    d = [j for j in range(0, BLK, 4) if rv[3][j:j + 4] != ro[3][j:j + 4]]
                    print("  block words at byte offsets %s: vendor %s ours %s" % (d[:8], rv[3][d[0]:d[0] + 4].hex(), ro[3][d[0]:d[0] + 4].hex()))
    n = size // 4; cov = len(seen)
    print("tx_isp_vin_probe: %d cases, %d mismatches, vendor instructions run %d/%d" % (a.n, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
