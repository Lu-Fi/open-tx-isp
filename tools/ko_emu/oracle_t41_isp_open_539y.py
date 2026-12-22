#!/usr/bin/env python3
"""oracle_t41_isp_open_539y.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor tx_isp_open (tx-isp-t41.ko 0x12e70, open of /dev/tx-isp: runs the open callback of the 16 sub-device
slots) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: the file with its device block (open count 0..3, five state words, 16 slots: empty, a sub-device
with an open callback, one without internal ops, one without the callback), the answers of the callbacks
(0, -515, errors) and, for ours, the VIN device the platform data names.
Compared: return value, the ordered callback log, every byte of the data region except the open count.
Known and intended differences, handled by the harness (each checked on its own):
- open count (+0x114): the vendor only increments a non-zero count; ours also sets 1 after a successful first open
  (Review M2: the last close tears down, not every close).  Checked: vendor rule for a non-zero count, 1 / 0 after
  a first open that returned 0 / an error.
- VIN fallback (ours only): when the VIN device is in no slot and the slot loop passed, ours activates it once
  (tx_isp_vin_activate_subdev, trapped) and returns its error.  Checked: called exactly then, result honoured.
- ours takes its open mutex and writes notes; trapped, not compared.
- a NULL device block or NULL ops table of a sub-device: the vendor dereferences it; not generated.
Coverage: every vendor instruction of the function must have run.
--mutate K (1..5): OUR side gets one changed input the function must honour; every mutant must show mismatches
(a changed input byte that our side leaves untouched does not count).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "tx_isp_open"; KVA = 0x81000000; KSZ = 0x3000; CBVA = 0x82000000; M = 0xffffffff
FILE, MISC, SUB = 0, 0x200, 0x800
OWN = ("mutex_lock_interruptible", "mutex_unlock", "t41_note", "printk", "private_platform_get_drvdata", "tx_isp_vin_activate_subdev")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        e.stubname[CBVA] = "open_cb"; e.hle["open_cb"] = lambda e_: self.trap("open_cb")
        if not vendor:
            for n in OWN:
                if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
                e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, name):
        e = self.e; a0 = e.get_reg(UC_MIPS_REG_A0)
        if name == "open_cb": k = len(self.log); self.log.append((name, a0)); return self.c["rets"][k % len(self.c["rets"])]
        if name == "private_platform_get_drvdata": return self.c["vin"]
        if name == "tx_isp_vin_activate_subdev": self.act.append(a0); return self.c["vret"]
        return 0
    def run(self, c, mem=None, rets=None):
        e = self.e; self.c = dict(c, rets=rets or c["rets"]); self.log = []; self.act = []
        e.write(KVA, mem or c["mem"])
        r = e.call(FN, 0, KVA + FILE); out = bytearray(e.read(KVA, KSZ)); cnt = struct.unpack("<i", out[MISC + 0x114:MISC + 0x118])[0]
        out[MISC + 0x114:MISC + 0x118] = bytes(4)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), bytes(out)), cnt, tuple(self.act)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(FILE + 0x88, KVA + MISC); w(MISC + 0x114, ch([0, 0, 0, 0, 1, 2, 3])); subs = []
    for k in range(16):
        s0 = SUB + k * 0x200; kind = ch([0, 0, 1, 1, 1, 1, 2, 3])
        w(MISC + 0x30 + 4 * k, KVA + s0 if kind else 0)
        if kind: subs.append(KVA + s0)
        w(s0 + 0xfc, KVA + s0 + 0x100); w(s0 + 0x110, 0 if kind == 2 else KVA + s0 + 0x140); w(s0 + 0x140, 0 if kind == 3 else CBVA)
    bad = ch([-22 & M, -1 & M, -19 & M, 5]); rets = ch([[0], [0], [0], [-515 & M], [0, -515 & M], [0, 0, 0, bad], [0, 0, 0, 0, 0, 0, bad], [bad]])
    return {"mem": bytes(mem), "rets": rets, "vin": ch([ch(subs)] * 2 + [0, KVA + 0x2f00]) if subs else ch([0, KVA + 0x2f00]), "vret": ch([0, 0, -22 & M]),
            "subs": subs}


def mutated(c, k):
    """(mem, rets) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); r = c["rets"]; first = struct.unpack("<I", m[MISC + 0x114:MISC + 0x118])[0] == 0
    live = [s - KVA for s in c["subs"] if struct.unpack("<I", m[s - KVA + 0x110:s - KVA + 0x114])[0] and struct.unpack("<I", m[s - KVA + 0x140:s - KVA + 0x144])[0]]
    if k == 1 and first and live and r == [0]: r = [-22 & M]                    # a callback fails
    elif k == 2 and first and live: m[MISC + 0x114] = 1                         # not the first open
    elif k == 3 and first and live: m[live[0] + 0x140:live[0] + 0x144] = bytes(4)   # callback of the first live sub-device gone
    elif k == 4 and first and live:                                             # slot of the first live sub-device empty
        o = MISC + 0x30 + 4 * ((live[0] - SUB) // 0x200); m[o:o + 4] = bytes(4)
    elif k == 5 and not first and live: m[MISC + 0x114:MISC + 0x118] = bytes(4)   # a later open taken as the first
    else: return None
    return bytes(m), r


def unmutate(mem0, mem1, outv, outo):
    """Mutant runs: a changed input byte our side left as it was counts as equal (only what the function did with it may differ)."""
    o = bytearray(outo)
    for i in range(len(mem0)):
        if mem0[i] != mem1[i] and o[i] == mem1[i]: o[i] = outv[i]
    return bytes(o)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0; fb = 0
    for n in range(a.n):
        c = gen(rnd); mem = rets = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, rets = mu
        (rv, cv, _), (ro, co, act) = V.run(c), O.run(c, mem, rets); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        c0 = struct.unpack("<I", c["mem"][MISC + 0x114:MISC + 0x118])[0]
        fall = c0 == 0 and rv[1] == 0 and c["vin"] != 0 and c["vin"] not in c["subs"]; fb += fall
        want = rv[:1] + ((c["vret"] if fall and c["vret"] else rv[1]),) + rv[2:]
        wcnt = c0 + 1 if c0 else (1 if want[1] == 0 else 0)
        if a.mutate: ro = ro[:3] + (unmutate(c["mem"], mem, rv[3], ro[3]),)
        ok = want == ro and (a.mutate or (cv == (c0 + 1 if c0 else 0) and co == wcnt and act == ((c["vin"],) if fall else ())))
        if not ok:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if want[1] != ro[1]: d.append("return expected %#x ours %#x" % (want[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]: d.append("callbacks vendor %d ours %d" % (len(rv[2]), len(ro[2]))); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x" % (len(offs), offs[0]))
            if cv != (c0 + 1 if c0 else 0) or co != wcnt: d.append("count %d: vendor %d ours %d, expected %d" % (c0, cv, co, wcnt)); kinds["count"] = kinds.get("count", 0) + 1
            if act != ((c["vin"],) if fall else ()): d.append("VIN fallback calls %d, expected %d" % (len(act), fall)); kinds["vin"] = kinds.get("vin", 0) + 1
            if bad <= a.show and not a.mutate: print("case %d: %s" % (n, "; ".join(d)[:500]))
    if a.mutate:
        print("oracle_t41_isp_open_539y: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_isp_open_539y: %d cases (%d with the VIN fallback), %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, fb, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
