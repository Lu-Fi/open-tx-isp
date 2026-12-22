#!/usr/bin/env python3
"""oracle_core_ops_ioctl_1706x.py VENDOR_KO OUR_O [--n 800] [--seed 6] [--show K] [--mutate K]

Cross-SoC check of openimp #1706 (T40 command decode off by one; finding #1743) for T21 / T23 / T30: the vendor
ispcore_core_ops_ioctl (tx-isp-<soc>.ko) against ours (the SoC's main unit built with the Kbuild flags plus
-fno-inline) in Unicorn.  The three vendor functions share one layout: 16 child slots at subdev +56, the ops
table pointer at +196, core ops at table +0 (init at +4, called with *arg), sensor ops at table +12
(sync_sensor_attr at +4, called with arg); commands 0x1000000 (init) and 0x1000001 (sync), own stage first.
State per case: the subdev and 16 children, each with a missing table, a missing function or a callback that
answers 0, -515 or an error; command 0x1000000 / 0x1000001 / neighbours / random; NULL subdev for the two
handled commands.  The callbacks and isp_printf are trapped on both sides and logged.
Compared: the return value, the ordered call log (callbacks with both arguments, the error print) and every byte
of the data region after the call.
Not generated (the vendor dereferences them, ours has guards): a NULL subdev with an unhandled command, a NULL
ops pointer.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..5): OUR side gets a changed input the function must honour; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "ispcore_core_ops_ioctl"; KVA = 0x81000000; KSZ = 0x2000; CBVA = 0x82000000; M = 0xffffffff
SD, ARG, CHILD = 0, 0x400, 0x800           # node k (0 = the subdev, 1..16 = children): ops +0x20, core +0x40, sensor +0x60 of its block
ENOIOCTLCMD = -515 & M
QUIET_O = ("printk",)


def node(k): return SD if k == 0 else CHILD + (k - 1) * 0x100
def tabs(k): return (SD + 0x180, SD + 0x1a0, SD + 0x1c0) if k == 0 else (node(k) + 0x20, node(k) + 0x40, node(k) + 0x60)


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        keep = lambda fn: (lambda e_: (fn(), e_.get_reg(UC_MIPS_REG_V1)))    # the vendor keeps v1 across its own callees
        for k in range(34):
            e.stubname[CBVA + 0x10 * k] = "cb%d" % k; e.hle["cb%d" % k] = (lambda kk: keep(lambda: self.cb(kk)))(k)
        e.hle["isp_printf"] = keep(lambda: (self.log.append(("isp_printf", e.get_reg(UC_MIPS_REG_A0))), 0)[1])
        if "isp_printf" in e.symaddr: e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
        if not vendor:
            for n in QUIET_O:
                e.hle[n] = keep(lambda: 0)
                if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def cb(self, k):
        e = self.e; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        self.log.append(("cb", k >> 1, k & 1, a0, a1)); r = self.rets[self.ncb % len(self.rets)]; self.ncb += 1; return r
    def run(self, c, mem=None, cmd=None):
        e = self.e; self.log = []; self.ncb = 0; self.rets = c["rets"]
        e.write(KVA, mem or c["mem"])
        r = e.call(FN, KVA + SD if c["sd"] else 0, c["cmd"] if cmd is None else cmd, KVA + ARG)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    cmd = ch([0x1000000] * 5 + [0x1000001] * 5 + [0x1000002, 0x1000003, 0x1000004, 0x1000005, 0xffffff, 0, rnd.getrandbits(32)])
    sd = 0 if cmd in (0x1000000, 0x1000001) and rnd.randrange(12) == 0 else 1
    sparse = rnd.randrange(4) == 0
    for k in range(17):
        ops, core, sens = tabs(k)
        if k: w(SD + 56 + 4 * (k - 1), 0 if rnd.randrange(4 if not sparse else 1) == 0 and not (sparse and rnd.randrange(8) == 0) else KVA + node(k))
        w(node(k) + 196, KVA + ops)
        w(ops, 0 if rnd.randrange(5) == 0 else KVA + core); w(ops + 12, 0 if rnd.randrange(5) == 0 else KVA + sens)
        w(core + 4, 0 if rnd.randrange(5) == 0 else CBVA + 0x10 * (2 * k)); w(sens + 4, 0 if rnd.randrange(5) == 0 else CBVA + 0x10 * (2 * k + 1))
    bad = ch([-22 & M, -1 & M, -19 & M, 5, 0x7fffffff])
    rets = ch([[0], [0], [0], [ENOIOCTLCMD], [0, ENOIOCTLCMD], [bad], [0, bad], [0, 0, 0, bad], [ENOIOCTLCMD, 0, bad], [0, 0, ENOIOCTLCMD, 0, 0, 0, 0, bad]])
    return {"mem": bytes(mem), "cmd": cmd, "sd": sd, "rets": rets}


def mutated(c, k):
    """(mem, cmd) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); cmd = c["cmd"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    if not c["sd"] or cmd not in (0x1000000, 0x1000001): return None
    if k == 1: cmd ^= 1                                                         # init <-> sync
    elif k == 2: cmd += 2                                                       # a command the function does not handle
    elif k == 3: wr(ARG, rd(ARG) ^ 0x10)                                        # the init argument word
    elif k == 4:                                                                # the own stage loses its function
        ops, core, sens = tabs(0); t = core if cmd == 0x1000000 else sens
        if not rd(ops + (0 if cmd == 0x1000000 else 12)) or not rd(t + 4): return None
        wr(t + 4, 0)
    elif k == 5:                                                                # the last used child slot is emptied
        used = [i for i in range(16) if rd(SD + 56 + 4 * i)]
        if not used: return None
        wr(SD + 56 + 4 * used[-1], 0)
    else: return None
    return bytes(m), cmd


def delta(before, after): return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=6); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = cmd = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, cmd = mu
        rv = V.run(c); ro = O.run(c, mem, cmd); ran += 1
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3] and not a.mutate: kinds["mem"] = kinds.get("mem", 0) + 1; d.append("memory differs")
            if bad <= a.show and not a.mutate:
                print("case %d cmd %#x sd %d rets %s: %s" % (n, c["cmd"], c["sd"], [hex(x) for x in c["rets"]], "; ".join(d)[:420]))
    if a.mutate:
        print("oracle_core_ops_ioctl_1706x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_core_ops_ioctl_1706x: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
