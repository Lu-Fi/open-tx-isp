#!/usr/bin/env python3
"""oracle_video_s_stream_1725x.py VENDOR_KO OUR_O [--n 800] [--seed 25] [--show K] [--mutate K]

Cross-SoC check of openimp #1716 / #1725 (findings #1742 / #1743) for the graph-level stream switch: the vendor tx_isp_video_s_stream of
tx-isp-t21 / t23 / t30.ko (one layout: 16 subdev slots at +56, ops pointer at subdev +196, video ops at ops +4,
s_stream at +0) against ours (the SoC's main unit built with the Kbuild flags plus -fno-inline) in Unicorn.
State per case: 16 slots (empty, or a subdev whose video ops or stream callback are missing), enable, and the
answers of the stream callbacks (0, -515, other errors).
Compared: the return value, the ordered callback log (subdev, enable) including the calls after a failed subdev,
and every byte of the data region after the call.
--unwind started: the known difference of the T21 / T30 functions.  After a failed subdev the vendor calls the slots
from the failed one down to slot 1 with the inverted switch (the failed subdev again, slot 0 never); ours calls the
subdevs it had started before the failure, each once.  In this mode the calls up to the failure, the return value and
the memory are compared with the vendor, and our calls after the failure must be exactly the started subdevs with the
vendor's inverted switch value.  Default (--unwind vendor): the whole call log must be equal.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..4): OUR side gets a changed input the function must honour; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "tx_isp_video_s_stream"; KVA = 0x81000000; KSZ = 0x2000; CBVA = 0x82000000; M = 0xffffffff
SD, CHILD = 0, 0x400
L = dict(slot0=56, slots=16)
CALLEES = ()
QUIET = ("printk",)
ENOIOCTLCMD = -515 & M


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        keep = lambda fn: (lambda e_: (fn(), e_.get_reg(UC_MIPS_REG_V1)))    # the vendor keeps v1 across its own callees
        for k in range(17):
            e.stubname[CBVA + 0x10 * k] = "cb%d" % k; e.hle["cb%d" % k] = keep(lambda: self.trap("cb"))
        def every(n):                                                        # a global and a static of one name (T21 tx_isp_enable_irq), GCC clones (name.constprop.N)
            return [e.secbase[s["st_shndx"]] + s["st_value"] for s in e.elf.get_section_by_name(".symtab").iter_symbols()
                    if (s.name == n or s.name.startswith(n + ".")) and isinstance(s["st_shndx"], int) and s["st_shndx"] in e.secbase and s["st_info"]["type"] == "STT_FUNC"]
        for n in CALLEES:
            if not every(n): sys.exit("%s: no symbol %s" % (path, n))
            e.hle[n] = (lambda c: keep(lambda: self.trap(c)))(n)
            for ad in every(n): e.stubname[ad] = n
        for n in QUIET:
            e.hle[n] = keep(lambda: 0)
            for ad in every(n): e.stubname[ad] = n
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def trap(self, name):
        e = self.e; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        if name == "cb":
            k = self.ncb; self.ncb += 1; self.log.append((name, a0, a1)); return self.rets[k % len(self.rets)]
        self.log.append((name, a0)); return 0
    def run(self, c, mem=None, rets=None, enable=None):
        e = self.e; self.rets = rets or c["rets"]; self.log = []; self.ncb = 0
        e.write(KVA, mem or c["mem"])
        r = e.call(FN, KVA + SD, c["enable"] if enable is None else enable)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    for k in range(16):
        c0 = CHILD + k * 0x100; kind = ch([0, 0, 1, 1, 1, 2, 3])
        w(SD + 56 + 4 * k, KVA + c0 if kind else 0)
        w(c0 + 196, KVA + c0 + 0x20); w(c0 + 0x24, 0 if kind == 2 else KVA + c0 + 0x40); w(c0 + 0x40, 0 if kind == 3 else CBVA + 0x10 * k)
    bad = ch([-22 & M, -1 & M, -19 & M, 5])
    rets = ch([[0], [0], [0, 0, ENOIOCTLCMD], [ENOIOCTLCMD], [0, 0, 0, bad, 0], [bad], [0, ENOIOCTLCMD, 0, 0, bad, 7], [0, bad, ENOIOCTLCMD], [0, 0, 0, 0, 0, 0, 0, 0, 0, bad]])
    return {"mem": bytes(mem), "rets": rets, "enable": ch([0, 0, 0, 1, 1, 1, 2, rnd.getrandbits(32)])}


def mutated(c, k, L):
    """(mem, rets, enable) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); r = c["rets"]; en = c["enable"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    has = lambda j: rd(SD + 56 + 4 * j) and rd(CHILD + j * 0x100 + 0x24) and rd(CHILD + j * 0x100 + 0x40)
    order = [j for j in range(16) if has(j)]
    if len(order) < 3: return None
    if k == 1: en = 0 if en else 1                                               # enable flipped
    elif k == 2 and r == [0]: r = [0, -22 & M]                                   # the second subdev fails
    elif k == 3: wr(SD + 56 + 4 * order[0], 0)                                   # the first subdev is gone
    elif k == 4 and r == [0]: wr(CHILD + order[1] * 0x100 + 0x40, 0)             # the second subdev loses its callback
    else: return None
    return bytes(m), r, en


def delta(before, after): return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=25); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0); ap.add_argument("--unwind", choices=("vendor", "started"), default="vendor")
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = rets = en = None
        if a.mutate:
            mu = mutated(c, a.mutate, L)
            if mu is None: continue
            mem, rets, en = mu
        rv = V.run(c); ro = O.run(c, mem, rets, en); ran += 1
        if a.unwind == "started":
            bads = [k for k in range(len(rv[2])) if c["rets"][k % len(c["rets"])] not in (0, ENOIOCTLCMD)]
            if bads:
                f = bads[0]; inv = rv[2][f + 1][2] if len(rv[2]) > f + 1 else None
                want = sorted((x[0], x[1], inv) for x in rv[2][:f]); rv = rv[:2] + (rv[2][:f + 1] + tuple(want),) + rv[3:]
                ro = ro[:2] + (ro[2][:f + 1] + tuple(sorted(ro[2][f + 1:])),) + ro[3:]
        if a.mutate: rv = rv[:-1] + (delta(c["mem"], rv[-1]),); ro = ro[:-1] + (delta(mem or c["mem"], ro[-1]),)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3] and not a.mutate:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x: vendor %#x ours %#x" % (len(offs), offs[0], struct.unpack("<I", rv[3][offs[0]:offs[0] + 4])[0],
                                                                              struct.unpack("<I", ro[3][offs[0]:offs[0] + 4])[0]))
            if bad <= a.show and not a.mutate:
                print("case %d enable %#x rets %s: %s" % (n, c["enable"], [hex(x) for x in c["rets"]], "; ".join(d)[:420]))
    if a.mutate:
        print("oracle_video_s_stream_1725x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_video_s_stream_1725x: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
