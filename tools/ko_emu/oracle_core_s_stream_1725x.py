#!/usr/bin/env python3
"""oracle_core_s_stream_1725x.py SOC VENDOR_KO OUR_O [--n 800] [--seed 25] [--show K] [--mutate K]   (SOC: t21 t23 t31)

Cross-SoC check of openimp #1716 / #1725, findings #1742 / #1743 (T40 / T41 ispcore_video_s_stream: signed state compare, return code of
a not-ready core, ISP interrupt switch after a child error): the vendor ispcore_video_s_stream of tx-isp-<soc>.ko
against ours (the SoC's main unit built with the Kbuild flags plus -fno-inline) in Unicorn.
State per case: the core subdev with its child slots (empty, or a child whose video ops or stream callback are
missing), the core device (state word, the words the function clears, the output channel table, the T23 / T31
stop word) and the register block; argument enable.
Trapped on both sides, logged with their arguments and answered alike: the child stream callbacks (0, -515, other
errors), ispcore_frame_channel_streamoff, tx_isp_enable_irq, tx_isp_disable_irq, isp_printf; the spinlock pair is
trapped and not logged.
Compared: the return value, the ordered call log and every byte of the data region after the call.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..6): OUR side gets a changed input the function must honour; every mutant must show mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "ispcore_video_s_stream"; KVA = 0x81000000; KSZ = 0x4000; CBVA = 0x82000000; M = 0xffffffff
SD, CORE, CH, REGS, CHILD = 0, 0x400, 0x800, 0xc00, 0x1000
# per SoC (vendor offsets): core pointer, register block pointer, first child slot and slot count of the subdev; state word,
# channel table pointer, channel stride / state / pad offsets, stop word (None: no such test) of the core device
SOCS = {
    "t21": dict(core=212, regs=184, slot0=56, slots=17, state=232, chans=332, stride=160, chstate=80, chpad=84, stop=None),
    "t23": dict(core=212, regs=184, slot0=56, slots=16, state=232, chans=340, stride=196, chstate=116, chpad=120, stop=352),
    "t31": dict(core=212, regs=184, slot0=56, slots=16, state=232, chans=336, stride=196, chstate=116, chpad=120, stop=348),
}
CALLEES = ("ispcore_frame_channel_streamoff", "tx_isp_enable_irq", "tx_isp_disable_irq", "isp_printf")
QUIET = ("__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "printk", "arch_local_irq_save", "arch_local_irq_restore")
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


def gen(rnd, n, L):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(SD + L["core"], KVA + CORE); w(SD + L["regs"], KVA + REGS); w(CORE + L["chans"], KVA + CH)
    w(CORE + L["state"], ch([0, 1, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 0x80000000, 0xffffffff, 0x7fffffff, rnd.getrandbits(32)]))
    if L["stop"] is not None: w(CORE + L["stop"], ch([0, 0, 0, 1, 1, 2, rnd.getrandbits(32)]))
    for i in range(3):
        w(CH + i * L["stride"] + L["chstate"], ch([4, 4, 3, 5, 0, rnd.getrandbits(32)]))
    for k in range(L["slots"]):
        c0 = CHILD + k * 0x100; kind = ch([0, 0, 0, 1, 1, 2, 3])
        w(SD + L["slot0"] + 4 * k, KVA + c0 if kind else 0)
        w(c0 + 196, KVA + c0 + 0x20); w(c0 + 0x24, 0 if kind == 2 else KVA + c0 + 0x40); w(c0 + 0x40, 0 if kind == 3 else CBVA + 0x10 * k)
    bad = ch([-22 & M, -1 & M, -19 & M, 5])
    rets = ch([[0], [0], [0], [0, 0, ENOIOCTLCMD], [ENOIOCTLCMD], [0, 0, 0, bad], [bad], [0, ENOIOCTLCMD, 0, 0, bad], [0, bad]])
    return {"mem": bytes(mem), "rets": rets, "enable": ch([0, 0, 0, 1, 1, 1, 2, rnd.getrandbits(32)])}


def mutated(c, k, L):
    """(mem, rets, enable) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); r = c["rets"]; en = c["enable"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    st = CORE + L["state"]; s = rd(st); ok = s < 0x80000000 and s >= 3
    if k == 1 and ok and s in (3, 4): wr(st, 7 - s)                             # state 3 <-> 4
    elif k == 2 and ok: en = 0 if en else 1                                     # enable flipped
    elif k == 3 and ok and not en and s == 4: wr(CH + L["chstate"], 3 if rd(CH + L["chstate"]) == 4 else 4)   # channel 0 streaming or not
    elif k == 4 and ok and r == [0]: r = [-22 & M]                              # a child fails
    elif k == 5 and not ok: wr(st, 3)                                           # the core is ready after all
    elif k == 6 and ok and r in ([0], [ENOIOCTLCMD]):                           # the first child with a callback loses it
        has = lambda j: rd(SD + L["slot0"] + 4 * j) and rd(CHILD + j * 0x100 + 0x24) and rd(CHILD + j * 0x100 + 0x40)
        order = [j for j in range(L["slots"]) if has(j)]
        if len(order) < 2: return None
        first = order[-1] if L["slots"] == 17 else order[0]                     # T21 walks the slots downwards
        wr(CHILD + first * 0x100 + 0x40, 0); r = [-22 & M]
    else: return None
    return bytes(m), r, en


def delta(before, after): return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("soc"); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=25); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); L = SOCS[a.soc]; rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd, n, L); mem = rets = en = None
        if a.mutate:
            mu = mutated(c, a.mutate, L)
            if mu is None: continue
            mem, rets, en = mu
        rv = V.run(c); ro = O.run(c, mem, rets, en); ran += 1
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
                st = struct.unpack("<I", c["mem"][CORE + L["state"]:CORE + L["state"] + 4])[0]
                print("case %d enable %#x state %#x rets %s: %s" % (n, c["enable"], st, [hex(x) for x in c["rets"]], "; ".join(d)[:420]))
    if a.mutate:
        print("oracle_core_s_stream_1725x %s: mutant %d: %d of %d cases differ (%s)" % (a.soc, a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_core_s_stream_1725x %s: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.soc, a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
