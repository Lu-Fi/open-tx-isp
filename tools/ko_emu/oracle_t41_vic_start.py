#!/usr/bin/env python3
"""oracle_t41_vic_start.py VENDOR_T41_KO OUR_T41_O [--n 3000] [--seed 41] [--types 2,3,4,5]

The vendor tx_isp_vic_start (tx-isp-t41.ko) against ours (OUR_T41_O = tx_isp_t41_recovered.o built with the Kbuild
flags) in Unicorn.  Each call gets a fresh VIC object (register pointer +232, mirror word +392, per link the sensor
attribute pointer +328, width +276, height +280, mbus code +284) and a random sensor attribute block (bus type +20
and every field the function reads).  The register block is plain memory.  Compared: return value, the ordered list
of register writes (offset, value), the isp_printf log (format + arguments) and the VIC / attribute bytes after the
call.  --types limits the bus types (+20); default = all but MIPI (1), which our driver serves from its own
hand-written start function.  Coverage: share of the vendor instructions executed.  Nothing of the vendor module is
stored here.
"""
import argparse, copy, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FN = "tx_isp_vic_start"; VICSZ = 0x400; REGSZ = 0x10200; ATTRSZ = 0x100
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")
MBUS = [0x5100, 0x5101, 0x5103, 0x5104, 0x50ff, 0x5200, 0x5203, 0x5204, 0x5207, 0x5208, 0x520b, 0x520c, 0x52ff, 0x5300, 0x530f,
        0x5310, 0x531f, 0x5320, 0x532f, 0x5330, 0x2006, 0]


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.wr = []; self.regs = None
        e.hle["isp_printf"] = self.h_print
        if "isp_printf" in e.symaddr: e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
    def g(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        try: d = self.e.read(a, 100)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); f = self.cstr(self.g(UC_MIPS_REG_A1))
        raw = [self.g(UC_MIPS_REG_A2), self.g(UC_MIPS_REG_A3)] + list(struct.unpack("<6I", self.e.read(sp + 16, 24)))
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append((self.g(UC_MIPS_REG_A0), f, tuple(args))); return (0, self.g(UC_MIPS_REG_V1))
    def on_write(self, uc, access, addr, size, value, ud): self.wr.append((addr - self.regs, size, value & M))

    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []; self.wr = []
        regs = e.alloc(REGSZ); vic = e.alloc(VICSZ); attrs = [e.alloc(ATTRSZ) for _ in (0, 1)]
        if self.regs is None:
            self.regs = regs; e.uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write, None, regs, regs + REGSZ - 1)
        assert regs == self.regs
        e.write(regs, b"\0" * REGSZ); e.write(vic, c["vic"])
        e.write(vic + 232, struct.pack("<I", regs)); e.write(vic + 392, struct.pack("<I", c["mirror"]))
        for l in (0, 1):
            e.write(attrs[l], c["attr"][l]); e.write(vic + 328 + 96 * l, struct.pack("<I", attrs[l]))
            e.write(vic + 276 + 96 * l, struct.pack("<3I", *c["whf"][l]))
        vic0 = e.read(vic, VICSZ); self.wr = []
        r = e.call(FN, vic, c["link"])
        return (r.stop, self.g(UC_MIPS_REG_V0) if r.stop is None else None, tuple(self.wr), tuple(self.log),
                e.read(vic, VICSZ) == vic0, tuple(bytes(e.read(a, ATTRSZ)) for a in attrs) == tuple(c["attr"]))


def gen(rnd, types):
    ch = rnd.choice; attr = []
    for _ in (0, 1):
        a = bytearray(rnd.randbytes(ATTRSZ))
        def w(off, v): a[off:off + 4] = struct.pack("<I", v & M)
        w(20, ch(types)); w(24, ch([0, 0, 1, 1, 2, 3, 4, 5])); w(28, ch([0, 1, 2, 2, 3]))
        a[32:34] = struct.pack("<H", ch([0, 0, 1, 0x234])); a[34:36] = struct.pack("<H", ch([0, 0, 2, 0x123]))
        a[36] = ch([0, 1, 2, 2, 3]); a[37] = ch([0, 1, 2, 2, 3]); w(40, ch([0, 1, 1, 2, 3])); w(48, ch([0, 640, 1920, 2592, 33]))
        for off in (68, 72, 76, 96, 100, 104, 108, 112, 116): w(off, ch([0, 1, 2, 3, rnd.randrange(64)]))
        w(120, ch([0, 0, 1, 2, 3])); w(124, ch([0, 1, 2, 3])); w(128, ch([0, 1, 2, 7, 3, 8])); w(148, ch([0, 1, 1, 5]))
        attr.append(bytes(a))
    return {"link": ch([0, 0, 1]), "vic": rnd.randbytes(VICSZ), "mirror": ch([0, 0, 2, 0x10, 0x101, rnd.randrange(1 << 32)]), "attr": attr,
            "whf": [(ch([1920, 1280, 2592, 640]), ch([1080, 720, 1944, 480]), ch(MBUS)) for _ in (0, 1)]}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=41)
    ap.add_argument("--types", default="2,3,4,5,0,6,7")
    a = ap.parse_args(); types = [int(x) for x in a.types.split(",")]
    V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; cov = {}; badt = {}
    for n in range(a.n):
        c = gen(rnd, types); t = struct.unpack("<I", c["attr"][c["link"]][20:24])[0]
        rv = V.run(copy.deepcopy(c)); ro = O.run(copy.deepcopy(c)); cov[t] = cov.get(t, 0) + 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; badt[t] = badt.get(t, 0) + 1
            if bad <= 4:
                d = [i for i in range(len(rv)) if rv[i] != ro[i]]; x = {}
                for i in d:
                    if isinstance(rv[i], tuple) and isinstance(ro[i], tuple):
                        k = next((k for k in range(min(len(rv[i]), len(ro[i]))) if rv[i][k] != ro[i][k]), min(len(rv[i]), len(ro[i])))
                        x[i] = "first diff at %d of %d/%d: vendor %s ours %s" % (k, len(rv[i]), len(ro[i]), str(rv[i][k:k + 2])[:200], str(ro[i][k:k + 2])[:200])
                    else: x[i] = "vendor %s ours %s" % (rv[i], ro[i])
                print("case %d type %d link %d differs: %s" % (n, t, c["link"], x))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t41_vic_start: %d cases, %d mismatches (by type %s); vendor insns run %d/%d; never run: %s; cases by type %s" % (a.n, bad,
          " ".join("%d:%d" % kv for kv in sorted(badt.items())) or "-", len(seen), size // 4,
          " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", " ".join("%d:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
