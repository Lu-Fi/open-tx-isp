#!/usr/bin/env python3
"""oracle_t40_vic_isr.py VENDOR_T40_KO OUR_T40_O [--n 3000] [--seed 40]

The vendor isp_vic_interrupt_service_routine (tx-isp-t40.ko) against ours (OUR_T40_O = tx_isp_t40_recovered.o built
with the Kbuild flags and -fno-inline, tests/t40_recovered_o.sh --noinline: our helpers must stay real calls to be
answered here) in Unicorn.  Each call gets a fresh VIC object (0x8a4 random bytes: interrupt numbers +144 /
+148, register pointer +232, self pointer +268 - mostly the object itself, sometimes a second object, 0 or an error
pointer -, owner callback +128, selector +588; the second object has its own selector and a register pointer 0x40
higher) and a register block of three 64 KiB banks with random status / mask
words (+0x1e0..+0x1ec per bank).  The interrupt number is one of the two stored ones or a third.  The counter block
(vendor vic_err, ours vic_irq_cnt, 75 words) starts with the same random words.
Logged stubs: isp_printf, queue_work_on (the work object by name), vic_mdma_irq_function0/1/2 (arguments and the
MDMA counters +764..+787 at the time of the call) and the frame-done report (vendor: the owner callback +128 with
(sd, 0x1000004, {?, vic}); ours: regtrace_t40_vic_notify_frame_done(sd, vic), which sends the same pair to the core
tuning node - logged as the same event).  Our flight-recorder mark is answered with 0.
Compared: stop reason, return value, the ordered register writes, the event log, the VIC object(s) and the counter
block after the call.  Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored
here.
"""
import argparse, copy, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff; FN = "isp_vic_interrupt_service_routine"; CB = 0x71000000; VICSZ = 0x8a4; REGSZ = 0x30100; NCNT = 75
MD = ("vic_mdma_irq_function0", "vic_mdma_irq_function1", "vic_mdma_irq_function2")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.wr = []; self.regs = None
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        self.cnt = e.symaddr["vic_irq_cnt" if "vic_irq_cnt" in e.symaddr else "vic_err"]
        self.work = {e.symaddr[n]: n for n in ("main_fs_work", "sec_fs_work")}
        e.uc.mem_map(CB, 0x1000); e.stubname[CB] = "owner_cb"; e.hle["owner_cb"] = self.h_cb
        hl = [("isp_printf", self.h_print), ("queue_work_on", self.h_work), ("regtrace_fr_mark", lambda _: self.r(0)),
              ("regtrace_t40_vic_notify_frame_done", self.h_notify)] + [(n, lambda _, k=k: self.h_mdma(k)) for k, n in enumerate(MD)]
        if "vic_irq_cnt" in e.symaddr:      # ours: an inlined helper cannot be answered
            miss = [n for n in ("regtrace_fr_mark", "regtrace_t40_vic_notify_frame_done") if n not in e.symaddr]
            if miss: sys.exit("%s: %s inlined - build the object with tests/t40_recovered_o.sh --noinline" % (path, ", ".join(miss)))
        for n, f in hl:
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    def g(self, r): return self.e.get_reg(r)
    def r(self, v): return (v & M, self.g(UC_MIPS_REG_V1))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))
    def obj(self, a): return ("sd", a - self.sd) if self.sd <= a < self.sd + VICSZ else ("dev", a - self.dev) if self.dev <= a < self.dev + VICSZ else a
    def h_print(self, _):
        d = self.e.read(self.g(UC_MIPS_REG_A1), 80); self.log.append(("print", self.g(UC_MIPS_REG_A0), bytes(d[:d.index(b"\0")]))); return self.r(0)
    def h_work(self, _): self.log.append(("work", self.g(UC_MIPS_REG_A0), self.work.get(self.g(UC_MIPS_REG_A2), "?"))); return self.r(1)
    def h_mdma(self, k):
        self.log.append(("mdma", k, self.obj(self.g(UC_MIPS_REG_A0)), self.g(UC_MIPS_REG_A1), self.g(UC_MIPS_REG_A2), self.rd(self.dev + 764, 6)))
        return self.r(0x5a5a0000 + k)
    def h_cb(self, _):          # vendor: owner(sd, 0x1000004, {?, vic})
        assert self.g(UC_MIPS_REG_A1) == 0x1000004
        self.log.append(("frame_done", self.obj(self.g(UC_MIPS_REG_A0)), self.rd(self.g(UC_MIPS_REG_A2) + 4)[0])); return self.r(0)
    def h_notify(self, _):      # ours: regtrace_t40_vic_notify_frame_done(sd, vic); it tests the callback word itself too
        self.log.append(("frame_done", self.obj(self.g(UC_MIPS_REG_A0)), self.g(UC_MIPS_REG_A1))); return self.r(0)
    def on_write(self, uc, access, addr, size, value, ud): self.wr.append((addr - self.regs, size, value & M))

    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []
        regs = e.alloc(REGSZ); sd = self.sd = e.alloc(VICSZ); other = e.alloc(VICSZ)
        if self.regs is None:
            self.regs = regs; e.uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write, None, regs, regs + REGSZ - 1)
        assert regs == self.regs
        e.write(regs, b"\0" * REGSZ); e.write(sd, c["sd"]); e.write(other, c["other"])
        self.dev = {"self": sd, "other": other}.get(c["self"], sd)
        selfw = {"self": sd, "other": other}.get(c["self"], c["self"])
        e.write(sd + 128, struct.pack("<I", CB if c["cb"] else 0)); e.write(sd + 144, struct.pack("<2I", *c["irqs"]))
        for o, x, sel in ((sd, 0, c["sel"]), (other, 0x40, c["sel2"])):     # the second object has its own register base and selector
            e.write(o + 232, struct.pack("<I", regs + x)); e.write(o + 588, struct.pack("<3I", *sel))
        e.write(sd + 268, struct.pack("<I", selfw))
        for b in range(3): e.write(regs + (b << 16) + 0x1e0, struct.pack("<4I", *c["st"][b]))
        e.write(self.cnt, c["cnt"]); self.wr = []
        r = e.call(FN, sd, c["irq"])
        objs = []
        for o in (sd, other):
            d = bytearray(e.read(o, VICSZ)); d[128:132] = d[232:236] = d[268:272] = b"\0" * 4; objs.append(bytes(d))
        return (r.stop, self.g(UC_MIPS_REG_V0) if r.stop is None else None, tuple(self.wr), tuple(self.log), tuple(objs),
                bytes(e.read(self.cnt, 4 * NCNT)))


def gen(rnd):
    ch = rnd.choice
    def word():
        k = ch("zsbbbrrf")
        return {"z": 0, "s": 1 << rnd.randrange(32), "b": rnd.randrange(1 << 32) & rnd.randrange(1 << 32), "r": rnd.randrange(1 << 32), "f": M}[k]
    def mask(): return ch([0, 0, 0, rnd.randrange(1 << 32), rnd.randrange(1 << 32) & rnd.randrange(1 << 32), M])
    irqs = [37, 38] if rnd.random() < 0.9 else [37, 37]
    return {"sd": rnd.randbytes(VICSZ), "other": rnd.randbytes(VICSZ), "irqs": irqs, "irq": ch(irqs + [39, 0]),
            "self": ch(["self"] * 6 + ["other"] * 5 + [0, 0xfffff001, 0xfffffff0]), "cb": rnd.random() < 0.7,
            "sel": [ch([0, 0, 1, 1, 2, 4, rnd.randrange(1 << 32)]) for _ in range(3)],
            "sel2": [ch([0, 0, 1, 1, 2, 4, rnd.randrange(1 << 32)]) for _ in range(3)],
            "st": [(word(), word() if rnd.random() < 0.5 else rnd.randrange(16), mask(), mask()) for _ in range(3)],
            "cnt": rnd.randbytes(4 * NCNT)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; ev = {}
    for n in range(a.n):
        c = gen(rnd); rv = V.run(copy.deepcopy(c)); ro = O.run(copy.deepcopy(c))
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        for x in rv[3]: ev[x[0]] = ev.get(x[0], 0) + 1
        if rv != ro:
            bad += 1
            if bad <= 4:
                x = {}
                for i in [i for i in range(len(rv)) if rv[i] != ro[i]]:
                    if isinstance(rv[i], tuple) and i in (2, 3):
                        k = next((k for k in range(min(len(rv[i]), len(ro[i]))) if rv[i][k] != ro[i][k]), min(len(rv[i]), len(ro[i])))
                        x[i] = "first diff at %d of %d/%d: vendor %s ours %s" % (k, len(rv[i]), len(ro[i]), str(rv[i][k:k + 2])[:200], str(ro[i][k:k + 2])[:200])
                    elif i in (0, 1): x[i] = "vendor %s ours %s" % (rv[i], ro[i])
                    elif i == 5: x[i] = "counter words %s" % [k for k in range(NCNT) if rv[5][4 * k:4 * k + 4] != ro[5][4 * k:4 * k + 4]][:8]
                    else: x[i] = "object bytes %s" % [(j, k) for j in (0, 1) for k in range(VICSZ) if rv[4][j][k] != ro[4][j][k]][:8]
                print("case %d irq %d (stored %s) self %s differs: %s" % (n, c["irq"], c["irqs"], c["self"], x))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t40_vic_isr: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; vendor events %s" % (a.n, bad, len(seen), size // 4,
          " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", " ".join("%s:%d" % kv for kv in sorted(ev.items()))))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
