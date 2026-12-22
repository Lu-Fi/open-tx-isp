#!/usr/bin/env python3
"""oracle_t41_streamon_539y.py VENDOR_T41_KO OUR_T41_O [--n 500] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_frame_channel_streamon (tx-isp-t41.ko 0x70604) against the stock part of ours
(tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: a pad (state byte at +7), its channel (state +0x80, index +0x74, MSCA channel +0x78, buffer count
byte +0xd3) and direct_mode.
Trapped on both sides and logged with arguments: lock, unlock, tisp_channel_main_start, tisp_msca_addr_fifo_write.
Compared: return value, the ordered call log, every byte of the data region.
Known and intended differences, handled by the harness:
- ours goes on after the unlock with its own late capture start (t41_msca_finish_enable, then
  tx_isp_t41_capture_start_begin and what follows; no stock counterpart in this function).  Both are trapped; the
  capture start answers "nothing to do".  Checked: t41_msca_finish_enable(MSCA channel) exactly when the channel
  was started and its index is below 3; the capture start is asked exactly when the channel was started.
- a NULL pad / channel (the vendor dereferences them) and a negative channel index (signed test in the vendor,
  unsigned in ours; the index is 0..2 or larger) are not generated.
Coverage: every vendor instruction of the function must have run.
--mutate K (1..5): OUR side gets one changed input the function must honour; every mutant must show mismatches
(a changed input byte that our side leaves untouched does not count).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "ispcore_frame_channel_streamon"; KVA = 0x81000000; KSZ = 0x1000; M = 0xffffffff; PAD, CHAN = 0, 0x400
BOTH = ("__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "tisp_channel_main_start", "tisp_msca_addr_fifo_write")
OWN = ("t41_msca_finish_enable", "tx_isp_t41_capture_start_begin", "t41_heapwatch_mark", "t41_fr", "t41_note", "printk")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in BOTH + (() if vendor else OWN):
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, name):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]
        if name in OWN:
            if name in OWN[:2]: self.own.append((name, a[0]))
            return 0
        if name == "tisp_msca_addr_fifo_write": self.log.append((name, a[0], a[1], a[2]))
        elif name == "private_spin_unlock_irqrestore": self.log.append((name, a[0], a[1]))
        else: self.log.append((name, a[0]))
        return self.c["sret"] if name == "tisp_channel_main_start" else 0
    def run(self, c, mem=None, dm=None):
        e = self.e; self.c = c; self.log = []; self.own = []
        e.write(KVA, mem or c["mem"]); e.write(e.symaddr["direct_mode"], struct.pack("<I", c["dm"] if dm is None else dm))
        r = e.call(FN, KVA + PAD)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ)), tuple(self.own)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(PAD + 0x20, KVA + CHAN); mem[PAD + 7] = ch([3, 3, 3, 3, 4, 2, 0])
    w(CHAN + 0x80, ch([3, 3, 3, 4, 0])); w(CHAN + 0x74, ch([0, 0, 0, 1, 2, 3, 7])); w(CHAN + 0x78, ch([0, 1, 2, 0x101, rnd.getrandbits(31)]))
    mem[CHAN + 0xd3] = ch([0, 1, 2, 4, 9])
    return {"mem": bytes(mem), "dm": ch([0, 1, 1, 5]), "sret": ch([0, 0, -22 & M])}


def mutated(c, k):
    """(mem, direct_mode) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); dm = c["dm"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    go = m[PAD + 7] == 3 and rd(CHAN + 0x80) != 4; idx = rd(CHAN + 0x74)
    if k == 1 and go and idx == 0: dm = 0 if dm else 1                         # direct_mode
    elif k == 2 and go and idx == 0 and dm: m[CHAN + 0xd3] += 1                # one more FIFO entry
    elif k == 3 and go and idx < 3: m[CHAN + 0x78] ^= 1                        # MSCA channel
    elif k == 4 and go: m[CHAN + 0x80:CHAN + 0x84] = struct.pack("<I", 4)      # already started
    elif k == 5 and go and idx < 3: m[CHAN + 0x74] = 3                         # index without an MSCA channel
    else: return None
    return bytes(m), dm


def unmutate(mem0, mem1, outv, outo):
    """Mutant runs: a changed input byte our side left as it was counts as equal (only what the function did with it may differ)."""
    o = bytearray(outo)
    for i in range(len(mem0)):
        if mem0[i] != mem1[i] and o[i] == mem1[i]: o[i] = outv[i]
    return bytes(o)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=500); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd); mem = dm = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, dm = mu
        (rv, _), (ro, own) = V.run(c), O.run(c, mem, dm); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        rd = lambda off: struct.unpack("<I", c["mem"][off:off + 4])[0]
        go = c["mem"][PAD + 7] == 3 and rd(CHAN + 0x80) != 4
        want = ((("t41_msca_finish_enable", rd(CHAN + 0x78)),) if go and rd(CHAN + 0x74) < 3 else ()) + ((("tx_isp_t41_capture_start_begin", own[-1][1] if own else 0),) if go else ())
        if a.mutate: ro = ro[:3] + (unmutate(c["mem"], mem, rv[3], ro[3]),)
        if rv != ro or (own != want and not a.mutate):
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x" % (len(offs), offs[0]))
            if own != want: d.append("own calls %s, expected %s" % (own, want)); kinds["own"] = kinds.get("own", 0) + 1
            if bad <= a.show and not a.mutate: print("case %d: %s" % (n, "; ".join(d)[:500]))
    if a.mutate:
        print("oracle_t41_streamon_539y: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_streamon_539y: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
