#!/usr/bin/env python3
"""oracle_t41_tuning_gate_2149.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 600] [--seed 2149]

The tuning-state gate at the top of isp_core_tunning_unlocked_ioctl (vendor tx-isp-t41.ko 0xc7c4..0xc7dc:
file->private_data +0x100 -> core, core +0x230 -> tuning, tuning +0x94 != 3 -> return -1) against ours in Unicorn
(openimp #2149).  State per case: file, private data, core, tuning (state word 0..4, mostly 3 or 2), command
(the controls 0xc0085433 / 0xc0085434 / 0xc0105435 / random) and argument.
Gate closed (state != 3): both sides must return -1 without any call and without writing memory.
Gate open (state 3): both sides must go on (vendor: reaches 0xc7e0; ours: makes its first kernel call, which stops
the run, or returns something else than -1); what they do behind the gate is not compared here (other oracles).
Coverage: every vendor instruction of the gate.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0

FN = "isp_core_tunning_unlocked_ioctl"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000
FILE, PRIV, CORE, TUN, ARG = 0, 0x200, 0x400, 0x800, 0x1000
COVER = set()   # vendor gate instructions run over all cases
CMDS = [0xc0085433, 0xc0085434, 0xc0105435, 0xc0105435, 0x800456d0]


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); self.va = e.symaddr[FN]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, self.code, None, self.va, self.va + 0x20)
    def code(self, uc, ad, sz, ud):
        self.seen.add(ad - self.va)
        if self.vendor and ad - self.va == 0x1c: uc.emu_stop()          # past the gate: the rest is not compared here
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); self.seen.clear()
        r = e.call(FN, KVA + FILE, c["cmd"], KVA + ARG); COVER.update(self.seen) if self.vendor else None
        v0 = e.get_reg(UC_MIPS_REG_V0)
        went_on = (0x1c in self.seen) if self.vendor else (r.stop is not None or v0 != M)
        closed = r.stop is None and v0 == M and e.read(KVA, KSZ) == c["mem"] and not (self.vendor and 0x1c in self.seen)
        return went_on, closed, r.stop


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(FILE + 0x88, KVA + PRIV); w(PRIV + 0x100, KVA + CORE); w(CORE + 0x230, KVA + TUN)
    st = ch([3, 3, 3, 2, 2, 1, 0, 4, 0x103, rnd.getrandbits(32)]); w(TUN + 0x94, st)
    w(CORE + 468, 0)   # keep ours off the 0x0a (WDR) arm in later code
    return {"mem": bytes(mem), "cmd": ch(CMDS) if rnd.random() < 0.9 else rnd.getrandbits(32), "st": st}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=2149); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; open_n = closed_n = 0
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if ro[2] is not None and ro[2].startswith("unmapped"): O = Side(a.ours, False)   # #1825: fresh CPU state after a fault
        if rv[2] is not None and rv[2].startswith("unmapped"): V = Side(a.vendor, True)
        if c["st"] == 3:
            open_n += 1; ok = rv[0] and ro[0] and not rv[1] and not ro[1]
        else:
            closed_n += 1; ok = rv[1] and ro[1] and not rv[0]
        if not ok:
            bad += 1
            if bad <= a.show: print("case %d state %#x cmd %#x: vendor went_on=%s closed=%s ours went_on=%s closed=%s (stop %s)" % (
                n, c["st"], c["cmd"], rv[0], rv[1], ro[0], ro[1], ro[2]))
    left = sorted(set(range(0, 0x20, 4)) - COVER)
    print("oracle_t41_tuning_gate_2149: %d cases (%d gate open, %d closed), %d mismatches; vendor gate insns never run: %s" % (
        a.n, open_n, closed_n, bad, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
