#!/usr/bin/env python3
"""oracle_t41_vin_pm.py VENDOR_T41_KO OUR_T41_O [--n 2000] [--seed 41] [--mutate K]

The vendor tx_isp_vin_resume_module (tx-isp-t41.ko 0x59b4) and tx_isp_vin_suspend_module (0x5b20) against ours
(OUR_T41_O = tx_isp_t41_recovered.o built with the Kbuild flags) in Unicorn.  A case is: the VIN device pointer
(NULL, error pointer or valid) with 0..4 sensor subdevs on its list (+276, link at sensor +288); every sensor has
its ops table (+252) with or without core / video ops and with or without the two hooks (core[0], video[0]), which
answer from the case, and its attribute block (+776) with the name pointer.  isp_printf is trapped.
Compared: return value, the ordered calls (prints by level, format text and decoded arguments; hooks by sensor
index, with the second argument as offset into the sensor or as the word it points to and its alignment), the VIN device and the
sensors, the stack pointer.
--mutate K: K single-instruction mutants of each of OUR two functions must fail.  Coverage: share of the vendor
instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ
from mutate_insn import mutate_run, report
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP

M = 0xffffffff; FNS = ("tx_isp_vin_resume_module", "tx_isp_vin_suspend_module"); VINSZ = 0x150; SDSZ = 0x310
CORE_HOOK = HEAP + HEAP_SZ - 0x300; VIDEO_HOOK = HEAP + HEAP_SZ - 0x280
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []
        for n in FNS + ("isp_printf",):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        e.stubname[e.symaddr["isp_printf"]] = "isp_printf"; e.hle["isp_printf"] = self.h_isp_printf; e.hle["printk"] = lambda e: 0
        e.stubname[CORE_HOOK] = "core_hook"; e.hle["core_hook"] = lambda e: self.hook("core")
        e.stubname[VIDEO_HOOK] = "video_hook"; e.hle["video_hook"] = lambda e: self.hook("video")
    def a(self, i): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    def cstr(self, a):
        try: d = self.e.read(a, 120)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def hook(self, kind):
        sd = self.a(0); i = self.sds.index(sd) if sd in self.sds else -1; a1 = self.a(1)
        arg = ("sd+", a1 - sd) if sd <= a1 < sd + SDSZ else ("word", struct.unpack("<I", self.e.read(a1, 4))[0], a1 & 3)
        self.log.append((kind, i, arg)); return self.c["sensors"][i][kind + "_ret"] if i >= 0 else 0
    def h_isp_printf(self, e):
        sp = e.get_reg(UC_MIPS_REG_SP); f = self.cstr(self.a(1)); raw = [self.a(2), self.a(3)] + list(struct.unpack("<4I", e.read(sp + 16, 16)))
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append(("isp_printf", self.a(0), f, tuple(args))); return self.c["junk"]

    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []
        vin = e.alloc(VINSZ); e.write(vin, c["vin"]); self.sds = []; blocks = [(vin, VINSZ)]
        for s in c["sensors"]:
            sd = e.alloc(SDSZ); e.write(sd, s["bytes"]); ops = e.alloc(32); core = e.alloc(16); video = e.alloc(16); attr = e.alloc(16); name = e.alloc(32, s["name"] + b"\0")
            e.write(ops, struct.pack("<II", core if s["core"] != "none" else 0, video if s["video"] != "none" else 0))
            e.write(core, struct.pack("<I", CORE_HOOK if s["core"] == "hook" else 0)); e.write(video, struct.pack("<I", VIDEO_HOOK if s["video"] == "hook" else 0))
            e.write(attr, struct.pack("<I", name)); e.write(sd + 252, struct.pack("<I", ops)); e.write(sd + 776, struct.pack("<I", attr))
            self.sds.append(sd); blocks.append((sd, SDSZ))
        links = [vin + 276] + [sd + 288 for sd in self.sds]
        for i, l in enumerate(links): e.write(l, struct.pack("<II", links[(i + 1) % len(links)], links[i - 1]))
        arg = {"ok": vin, "null": 0, "err": c["errptr"]}[c["kind"]]
        r = e.call(c["fn"], arg)
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log), tuple(e.read(a, n) for a, n in blocks), e.get_reg(UC_MIPS_REG_SP))


def gen(rnd):
    ch = rnd.choice; r32 = lambda: rnd.getrandbits(32)
    sensors = [{"bytes": rnd.randbytes(SDSZ), "name": ch([b"gc5603", b"sc5336", b"imx415", b""]), "core": ch(["none", "nohook", "hook", "hook"]), "video": ch(["none", "nohook", "hook", "hook", "hook"]),
                "core_ret": ch([0, M - 21, r32()]), "video_ret": ch([0, 0, M - 514, M - 21, 1, r32()])} for _ in range(ch([0, 1, 1, 2, 3, 4]))]
    return {"fn": ch(FNS), "kind": ch(["ok"] * 10 + ["null", "err"]), "errptr": ch([0xfffff001, M, 0xfffffff4]), "vin": rnd.randbytes(VINSZ), "sensors": sensors, "junk": r32()}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours)
    seen = set(); rng = []
    for fn in FNS:
        va = V.e.symaddr[fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
        V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, va, va + size - 1); rng += list(range(va, va + size, 4))
    cases = [gen(rnd) for _ in range(a.n)]; bad = {fn: 0 for fn in FNS}
    for n, c in enumerate(cases):
        rv = V.run(c); ro = O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad[c["fn"]] += 1
            if sum(bad.values()) <= 6:
                i = next(i for i in range(len(rv)) if rv[i] != ro[i]); x, y = rv[i], ro[i]
                if i == 2:
                    k = next((k for k in range(min(len(x), len(y))) if x[k] != y[k]), min(len(x), len(y))); x, y = x[k:k + 1], y[k:k + 1]
                print("case %d %s kind=%s sensors=%d differs in field %d: vendor %s ours %s" % (n, c["fn"], c["kind"], len(c["sensors"]), i, str(x)[:200], str(y)[:200]))
    miss = sorted(set(rng) - seen)
    print("oracle_t41_vin_pm: %d cases, %d mismatches (resume %d, suspend %d); vendor insns run %d/%d; never run: %s" % (a.n, sum(bad.values()),
          bad[FNS[0]], bad[FNS[1]], len(seen), len(rng), " ".join("%#x" % (x - V.e.symaddr[FNS[0]]) for x in miss[:16]) or "-"))
    if sum(bad.values()): sys.exit(1)
    if a.mutate:
        for fn in FNS:
            sub = [c for c in cases if c["fn"] == fn][:500]
            if not report(fn, mutate_run(O.e, fn, a.mutate, rnd, lambda: any(V.run(c) != O.run(c) for c in sub))): sys.exit(2)
    sys.exit(0)


if __name__ == "__main__":
    main()
