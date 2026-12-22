#!/usr/bin/env python3
"""oracle_t41_core_probe.py VENDOR_T41_KO OUR_T41_O [--n 1500] [--seed 41]

The vendor tx_isp_core_probe (tx-isp-t41.ko) against ours (OUR_T41_O = tx_isp_t41_recovered.o built with the Kbuild
flags) in Unicorn.  The callees are trapped on both sides and answered from the case: __kmalloc (may fail on the
first or second call; the block is pre-filled with a pattern), tx_isp_subdev_init (may fail; fills the head of the
subdev with case bytes, the channel count +256 and the output pad table +260), isp_core_tuning_init (may fail;
it sets the core state word +296 from the case, which decides the ispcore_slake_module call on its failure path),
kfree, __mutex_init, tx_isp_subdev_deinit, sensor_early_init, ispcore_slake_module, isp_printf, printk.  The
private_* wrappers of the vendor module run as they are (ours inlines them), so spin lock words and the platform
drvdata are real stores.
Compared: return value, the ordered callee list with arguments, the core device (880 bytes), the channel table, the
output pads, ispcore_sd, the platform device, and for the two first error paths the print (format, function name,
line, arguments).
Words that hold the address of the same symbol on both sides (function pointers, ops tables) count as equal.
Not compared (documented differences of ours): the lock-class key argument of __mutex_init (ours NULL),
the texts of the later error prints (channel table allocation, tuning init), a channel count of 0 or above 16 and a
missing pad table (ours refuses with -EINVAL; the cases use 1..16 channels).
Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP

M = 0xffffffff; FN = "tx_isp_core_probe"; CORESZ = 880; PADSZ = 36; CHSZ = 232; PDEVSZ = 0x200; TUNSZ = 0x100
TRAPS = ("tx_isp_subdev_init", "isp_core_tuning_init", "tx_isp_subdev_deinit", "sensor_early_init", "ispcore_slake_module", "isp_printf")
KERNEL = ("__kmalloc", "kfree", "__mutex_init", "printk")          # reached through the private_* wrappers (ours inlines them)
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        for n in TRAPS + (FN, "ispcore_sd"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        for n in TRAPS: e.stubname[e.symaddr[n]] = n; e.hle[n] = getattr(self, "h_" + n)
        for n in KERNEL: e.hle[n] = getattr(self, "h_" + n)
        self.fn = {}
        for sym in e.elf.get_section_by_name(".symtab").iter_symbols():
            if sym["st_info"]["type"] in ("STT_FUNC", "STT_OBJECT") and sym.name in e.symaddr: self.fn.setdefault(e.symaddr[sym.name], sym.name)
    def a(self, i): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    def cstr(self, a):
        try: d = self.e.read(a, 120)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h___kmalloc(self, e):
        self.nk += 1; size, flags = self.a(0), self.a(1); self.log.append(("kmalloc", size, flags))
        if self.c["fail"] == "kmalloc%d" % self.nk: return 0
        p = e.alloc(max(size, 16)); e.write(p, bytes((i * 7 + 0xa5) & 255 for i in range(size))); self.blocks.append((p, size)); return p
    def h_tx_isp_subdev_init(self, e):
        sd = self.a(1); self.log.append(("subdev_init", self.a(0), sd, self.a(2)))
        e.write(sd, self.c["sdhead"]); e.write(sd + 256, struct.pack("<H", self.c["count"])); e.write(sd + 260, struct.pack("<I", self.pads))
        return self.c["sdret"] if self.c["fail"] == "subdev" else 0
    def h_isp_core_tuning_init(self, e):
        self.log.append(("tuning_init", self.a(0))); e.write(self.a(0) + 296, struct.pack("<I", self.c["state"]))
        if self.c["fail"] == "tuning": return 0
        t = e.alloc(TUNSZ); e.write(t, self.c["tuning"]); return t
    def h_kfree(self, e): self.log.append(("kfree", self.a(0))); return 0
    def h___mutex_init(self, e): self.log.append(("mutex_init", self.a(0), self.cstr(self.a(1)))); return 0
    def h_tx_isp_subdev_deinit(self, e): self.log.append(("subdev_deinit", self.a(0))); return 0
    def h_sensor_early_init(self, e): self.log.append(("sensor_early_init", self.a(0))); return 0
    def h_ispcore_slake_module(self, e): self.log.append(("slake", self.a(0))); return 0
    def h_isp_printf(self, e):
        sp = e.get_reg(UC_MIPS_REG_SP); f = self.cstr(self.a(1))
        raw = [self.a(2), self.a(3)] + list(struct.unpack("<6I", e.read(sp + 16, 24)))
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.prints.append((self.a(0), f, tuple(args))); return 0
    def h_printk(self, e): return 0     # the vendor private_kmalloc logs a failed allocation itself (openimp #1676)
    def words(self, a, n): return struct.unpack("<%dI" % (n // 4), self.e.read(a, n))

    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.prints = []; self.blocks = []; self.nk = 0
        pdev = e.alloc(PDEVSZ); board = e.alloc(16); self.pads = e.alloc(PADSZ * 16)
        e.write(pdev, c["pdev"]); e.write(board, c["board"]); e.write(pdev + 92, struct.pack("<I", board)); e.write(self.pads, c["pads"])
        e.write(e.symaddr["ispcore_sd"], struct.pack("<I", 0x11223344))
        r = e.call(FN, pdev)
        v = e.get_reg(UC_MIPS_REG_V0); head = c["fail"] in ("kmalloc1", "subdev")
        return (r.stop, None if r.stop else v, tuple(self.log), tuple(self.prints) if head else len(self.prints) > 0,
                tuple(self.words(p, (n + 3) & ~3) for p, n in self.blocks), self.words(self.pads, PADSZ * 16),
                self.words(e.symaddr["ispcore_sd"], 4), self.words(pdev, PDEVSZ))


def named(V, O, x, y):
    """Word tuples (also nested): a word pair that is the same symbol on both sides becomes that symbol's name."""
    if isinstance(x, tuple) and isinstance(y, tuple) and len(x) == len(y):
        r = [named(V, O, p, q) for p, q in zip(x, y)]; return tuple(p for p, _ in r), tuple(q for _, q in r)
    if isinstance(x, int) and isinstance(y, int) and x in V.fn and V.fn[x] == O.fn.get(y): return V.fn[x], V.fn[x]
    return x, y


def gen(rnd):
    ch = rnd.choice; pads = bytearray(rnd.randbytes(PADSZ * 16))
    for i in range(16): pads[i * PADSZ + 5] = ch([0, 1, 1, 1, rnd.randrange(256)])
    return {"fail": ch(["none"] * 6 + ["kmalloc1", "subdev", "kmalloc2", "tuning"]), "count": ch([1, 2, 3, 3, 4, 5, 6, 6, 7, 16, rnd.randrange(1, 17)]),
            "state": ch([0, 0, 1, 2, 3, 0xffffffff]), "sdret": ch([1, 0xffffffea, 0xfffffff4, rnd.getrandbits(32) | 1]), "sdhead": rnd.randbytes(256), "pads": bytes(pads),
            "pdev": rnd.randbytes(PDEVSZ), "board": rnd.randbytes(16), "tuning": rnd.randbytes(TUNSZ)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=41)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    bad = 0; byfail = {}; NAMES = ("stop", "ret", "calls", "prints", "blocks", "pads", "ispcore_sd", "pdev")
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c); rv, ro = named(V, O, rv, ro)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; byfail[c["fail"]] = byfail.get(c["fail"], 0) + 1
            if bad <= 4:
                x = {}
                for i in range(len(rv)):
                    if rv[i] == ro[i]: continue
                    if isinstance(rv[i], tuple) and isinstance(ro[i], tuple):
                        k = next((k for k in range(min(len(rv[i]), len(ro[i]))) if rv[i][k] != ro[i][k]), min(len(rv[i]), len(ro[i])))
                        if rv[i] and isinstance(rv[i][0], tuple) and k < min(len(rv[i]), len(ro[i])) and len(rv[i][k]) > 8:
                            j = next(j for j in range(len(rv[i][k])) if j >= len(ro[i][k]) or rv[i][k][j] != ro[i][k][j])
                            x[NAMES[i]] = "block %d word +%d: vendor %s ours %s" % (k, 4 * j, rv[i][k][j], ro[i][k][j] if j < len(ro[i][k]) else None)
                        else: x[NAMES[i]] = "first diff at %d of %d/%d: vendor %s ours %s" % (k, len(rv[i]), len(ro[i]), str(rv[i][k:k + 2])[:220], str(ro[i][k:k + 2])[:220])
                    else: x[NAMES[i]] = "vendor %s ours %s" % (rv[i], ro[i])
                print("case %d fail=%s count=%d differs: %s" % (n, c["fail"], c["count"], x))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t41_core_probe: %d cases, %d mismatches (by path %s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(byfail.items())) or "-", len(seen), size // 4, " ".join("+%x" % (x - VA) for x in miss[:16]) or "-"))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
