#!/usr/bin/env python3
"""oracle_t41_vin_probe.py VENDOR_T41_KO OUR_T41_O [--n 1500] [--seed 41] [--mutate K]

Two small vendor functions of tx-isp-t41.ko against ours (OUR_T41_O = tx_isp_t41_recovered.o built with the Kbuild
flags) in Unicorn:
- tx_isp_vin_probe (0x5c54): __kmalloc (may fail; the block is pre-filled), tx_isp_subdev_init (may fail; writes
  case bytes into the subdev head), kfree, __mutex_init, isp_printf are trapped; the private_* wrappers run as they
  are.  Compared: return value, ordered callees with arguments (prints by format text and decoded arguments), the
  VIN device (336 bytes) and the platform device.  Words that hold the address of the same symbol on both sides
  count as equal.  Not compared: the lock-class key argument of __mutex_init (ours NULL).
- ispcore_sensor_ops_release_all_sensor (0x6f060): sixteen remote subdevs (NULL, without sensor ops, without the
  hook, or with a hook that answers from the case).  Compared: return value and the ordered hook calls.
--mutate K: K single-instruction mutants of each of OUR two functions must fail.  Coverage: share of the vendor
instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ
from mutate_insn import mutate_run, report
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP

M = 0xffffffff; PROBE = "tx_isp_vin_probe"; REL = "ispcore_sensor_ops_release_all_sensor"; VINSZ = 336; PDEVSZ = 0x200
HOOK = HEAP + HEAP_SZ - 0x200          # release hook stub
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []
        for n in (PROBE, REL, "tx_isp_subdev_init", "isp_printf"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        for n in ("tx_isp_subdev_init", "isp_printf"): e.stubname[e.symaddr[n]] = n; e.hle[n] = getattr(self, "h_" + n)
        for n in ("__kmalloc", "kfree", "__mutex_init"): e.hle[n] = getattr(self, "h_" + n)
        e.hle["printk"] = lambda e: 0
        e.stubname[HOOK] = "release_hook"; e.hle["release_hook"] = self.h_release_hook
        self.fn = {}
        for sym in e.elf.get_section_by_name(".symtab").iter_symbols():
            if sym["st_info"]["type"] in ("STT_FUNC", "STT_OBJECT") and sym.name in e.symaddr: self.fn.setdefault(e.symaddr[sym.name], sym.name)
    def a(self, i): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    def cstr(self, a):
        try: d = self.e.read(a, 120)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def sym(self, v): return self.fn.get(v, v)
    def h___kmalloc(self, e):
        size = self.a(0); self.log.append(("kmalloc", size, self.a(1)))
        if self.c["fail"] == "kmalloc": return 0
        self.vin = e.alloc(max(size, 16) + 16); e.write(self.vin, bytes((i * 7 + 0xa5) & 255 for i in range(size + 16))); return self.vin
    def h_kfree(self, e): self.log.append(("kfree", self.a(0))); return self.c["junk"]
    def h___mutex_init(self, e): self.log.append(("mutex_init", self.a(0), self.cstr(self.a(1)))); return self.c["junk"]
    def h_tx_isp_subdev_init(self, e):
        self.log.append(("subdev_init", self.a(0), self.a(1), self.sym(self.a(2)))); e.write(self.a(1), self.c["sdhead"])
        return self.c["sdret"] if self.c["fail"] == "subdev" else 0
    def h_isp_printf(self, e):
        sp = e.get_reg(UC_MIPS_REG_SP); f = self.cstr(self.a(1))
        raw = [self.a(2), self.a(3)] + list(struct.unpack("<6I", e.read(sp + 16, 24)))
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append(("isp_printf", self.a(0), f, tuple(args))); return self.c["junk"]
    def h_release_hook(self, e):
        sd = self.a(0); self.log.append(("release", sd)); return self.c["rets"][self.sds.index(sd)]

    def probe(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.vin = None
        pdev = e.alloc(PDEVSZ); board = e.alloc(16); e.write(pdev, c["pdev"]); e.write(board, c["board"]); e.write(pdev + 92, struct.pack("<I", board))
        r = e.call(PROBE, pdev)
        vin = tuple(self.sym(w) for w in struct.unpack("<%dI" % (VINSZ // 4 + 4), e.read(self.vin, VINSZ + 16))) if self.vin else None    # 16 guard bytes behind
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log), vin, e.read(pdev, PDEVSZ), e.read(board, 16), e.get_reg(UC_MIPS_REG_SP))

    def release(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.sds = []
        core = e.alloc(0x100); e.write(core, c["core"])
        for i, kind in enumerate(c["kinds"]):
            sd = 0
            if kind != "null":
                sd = e.alloc(0x100); chain = e.alloc(16); ops = e.alloc(16)
                e.write(sd + 252, struct.pack("<I", chain)); e.write(chain + 12, struct.pack("<I", 0 if kind == "noops" else ops))
                e.write(ops, struct.pack("<I", 0 if kind == "nohook" else HOOK))
            self.sds.append(sd); e.write(core + 60 + 4 * i, struct.pack("<I", sd))
        r = e.call(REL, core)
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(core, 0x100), e.get_reg(UC_MIPS_REG_SP))


def gen(rnd):
    ch = rnd.choice; r32 = lambda: rnd.getrandbits(32)
    if rnd.random() < 0.5:
        return {"fn": "probe", "fail": ch(["none", "none", "kmalloc", "subdev", "subdev"]), "sdret": ch([1, M - 21, M - 11, r32() | 1]), "junk": r32(),
                "sdhead": rnd.randbytes(64), "pdev": rnd.randbytes(PDEVSZ), "board": rnd.randbytes(16)}
    err = rnd.random() < 0.5
    return {"fn": "release", "junk": r32(), "core": rnd.randbytes(0x100), "kinds": [ch(["null", "null", "noops", "nohook", "hook", "hook", "hook"]) for _ in range(16)],
            "rets": [ch([0, 0, 0, M - 514, M - 514] + ([M - 21, 1, M, M - 515, M - 513, r32()] if err else [])) for _ in range(16)]}


def run(S_, c): return S_.probe(c) if c["fn"] == "probe" else S_.release(c)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours)
    seen = set(); total = 0; rng = []
    for fn in (PROBE, REL):
        va = V.e.symaddr[fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
        V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, va, va + size - 1); total += size // 4; rng += list(range(va, va + size, 4))
    cases = [gen(rnd) for _ in range(a.n)]; bad = {"probe": 0, "release": 0}
    for n, c in enumerate(cases):
        rv = run(V, c); ro = run(O, c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad[c["fn"]] += 1
            if sum(bad.values()) <= 6:
                i = next(i for i in range(len(rv)) if rv[i] != ro[i]); print("case %d %s differs in field %d: vendor %s ours %s" % (n, c["fn"], i, str(rv[i])[:260], str(ro[i])[:260]))
    miss = sorted(set(rng) - seen)
    print("oracle_t41_vin_probe: %d cases, %d mismatches (probe %d, release_all %d); vendor insns run %d/%d; never run: %s" % (a.n, sum(bad.values()),
          bad["probe"], bad["release"], len(seen), total, " ".join("%#x" % (x - V.e.symaddr[PROBE]) for x in miss[:16]) or "-"))
    if sum(bad.values()): sys.exit(1)
    if a.mutate:
        for fn, kind in ((PROBE, "probe"), (REL, "release")):
            sub = [c for c in cases if c["fn"] == kind][:500]
            if not report(fn, mutate_run(O.e, fn, a.mutate, rnd, lambda: any(run(V, c) != run(O, c) for c in sub))): sys.exit(2)
    sys.exit(0)


if __name__ == "__main__":
    main()
