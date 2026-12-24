#!/usr/bin/env python3
"""oracle_t41_bcsh_ct_update_2154.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1200] [--seed 2154]

tisp_bcsh_ct_update (vendor tx-isp-t41.ko 0x5df7c, event 11 via tisp_ct_update) against ours in Unicorn
(openimp #2154).  bcsh_info[ch] -> a context (manual byte +172, last CT +312, last EV +320); the interpolation
tisp_bcsh_interp_by_ct is replaced on both sides by a stub that logs its 5 arguments and returns r (0, 1, -1).
Compared: return value; manual (+172 == 1) -> 1 and no interpolation; else interp_by_ct(ch, x, ct, ct2, 0)
with the same arguments; r != 0 -> 0, nothing applied.  r == 0 on channel 0: vendor tisp_bcsh_aitp_to_hard(0) +
flag +335 = 1 (stubbed: logs "apply"), ours t41_bcsh_update(ctx +312, ctx +320, force 0) (stubbed: logs
"apply" with its arguments).  The stock rebuild (aitp_to_hard -> BCS_adjust) is not modelled: ours runs
t41_bcsh_update like the EV path (#1259) because our BCS_adjust was a branch-to-self (a hang, the old code
never returns here).  Channel 1 with r == 0: vendor applies to its context, ours has no channel-1 BCSH (0).
Coverage: every vendor instruction of the function.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0

FN = "tisp_bcsh_ct_update"; M = 0xffffffff; KVA = 0x81000000; KSZ = 0x1000; VLEN = 0x90
COVER = set()


class Side:
    def __init__(self, path, vendor):
        self.vendor = vendor; self.log = []; self.r = 0
        hle = {"tisp_bcsh_interp_by_ct": self.interp, ("tisp_bcsh_aitp_to_hard" if vendor else "t41_bcsh_update"): self.apply}
        self.e = e = KoEmu(path, hle=hle, max_insns=200_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle: e.stubname[e.symaddr[n]] = n
        self.va = e.symaddr[FN]; self.info = e.symaddr["bcsh_info"]; self.seen = set()
        if vendor: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad - self.va), None, self.va, self.va + VLEN)
    def args(self, n):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        return a + [struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 4))[0]] if n == 5 else a[:n]
    def interp(self, e): self.log.append(("interp",) + tuple(self.args(5))); return self.r
    def apply(self, e):
        if self.vendor: self.log.append(("apply", 0 if e.get_reg(UC_MIPS_REG_A0) == 0 else "ch?", None))
        else: self.log.append(("apply", tuple(self.args(3))))
        return 0
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(self.info, struct.pack("<II", KVA, KVA + 0x400)); self.log = []
        self.r = c["r"]; self.seen.clear()
        r = e.call(self.va, c["ch"], c["x"], c["ct"], c["ct2"])
        if self.vendor: COVER.update(self.seen)
        flag = e.read(KVA + (0x400 if c["ch"] else 0) + 335, 1)[0]
        return r.stop or ("insn cap (hang)" if r.insns >= e.max_insns else None), e.get_reg(UC_MIPS_REG_V0), list(self.log), flag


def gen(rnd):
    mem = bytearray(rnd.randbytes(KSZ)); ch = rnd.random() < 0.15
    base = 0x400 if ch else 0
    mem[base + 172] = rnd.choice([0, 1, 1, 2, 0xff, rnd.getrandbits(8)])
    mem[base + 335] = 0
    return {"mem": bytes(mem), "ch": int(ch), "x": rnd.choice([0, rnd.getrandbits(32)]), "ct": rnd.getrandbits(32),
            "ct2": rnd.getrandbits(32), "r": rnd.choice([0, 0, 1, M])}


def expect(c, vend, ours):
    """compare one case; returns '' when equal"""
    if vend[0] is not None: return "vendor stop %s" % vend[0]
    if ours[0] is not None: return "ours stop %s" % ours[0]
    if vend[1] != ours[1]: return "ret %#x vs %#x" % (vend[1], ours[1])
    vi = [x for x in vend[2] if x[0] == "interp"]; oi = [x for x in ours[2] if x[0] == "interp"]
    if vi != oi: return "interp %s vs %s" % (vi, oi)
    va = [x for x in vend[2] if x[0] == "apply"]; oa = [x for x in ours[2] if x[0] == "apply"]
    if c["ch"] == 0:
        info = c["mem"]; want = [("apply", (struct.unpack_from("<I", info, 312)[0], struct.unpack_from("<I", info, 320)[0], 0))]
        if bool(va) != bool(oa) or (oa and oa != want): return "apply %s vs %s (want %s)" % (va, oa, want)
        if va and vend[3] != 1: return "vendor flag %d" % vend[3]
    elif oa: return "ours applied channel 1"
    return ""


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1200); ap.add_argument("--seed", type=int, default=2154); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = applied = 0
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if ro[0] is not None: O = Side(a.ours, False)     # #1825: fresh CPU state after a fault / the cap
        if rv[0] is not None: V = Side(a.vendor, True)
        d = expect(c, rv, ro); applied += any(x[0] == "apply" for x in rv[2])
        if d:
            bad += 1
            if bad <= a.show: print("case %d ch %d manual %d r %#x: %s" % (n, c["ch"], c["mem"][0x400 * c["ch"] + 172], c["r"], d))
    left = sorted(set(range(0, VLEN, 4)) - COVER)
    print("oracle_t41_bcsh_ct_update_2154: %d cases (%d applied), %d mismatches; vendor insns never run: %s" % (
        a.n, applied, bad, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
