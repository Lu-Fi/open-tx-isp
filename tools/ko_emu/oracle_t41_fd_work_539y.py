#!/usr/bin/env python3
"""oracle_t41_fd_work_539y.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_irq_main_fd_work (tx-isp-t41.ko 0x6f3c0, frame-done work of the ISP core: MSCA shadow step, the
0x02000015 sensor event and the ten pending sensor requests at core +476) against ours (tx_isp_t41_recovered.o built
with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: ispcore_sd with its ops tables, the core (or none) with ten {pending, value} pairs, the flip value at
+520, the stream block with its busy word at +296, and the answer of tisp_msca_state.
Trapped on both sides and logged with arguments: tisp_msca_state, the shadow step, ispcore_sensor_ops_ioctl
(sub-device, command, the argument words the command owns).
Compared: the ordered call log and every byte of the data region after the call.
Known and intended differences, handled by the harness:
- shadow step: the vendor calls tisp_msca_Shd_ctrl(0); the default build of ours calls its own
  t41_msca_commit_frame_shadow() at the same place and under the same condition (both logged as "shadow").
- 0x02000015: the vendor calls through the sub-device's sensor ops table (trapped there), ours calls
  ispcore_sensor_ops_ioctl directly; the tables always hold that function, only such states are generated.
- a NULL ispcore_sd or stream block: the vendor dereferences them, ours returns / skips; not generated.
- ours notes the flip result (printk) and marks the heap watch; both trapped, not compared.
Coverage: every vendor instruction of the function must have run.
--mutate K (1..6): OUR side gets one changed input the function must honour; every mutant must show mismatches
(a changed input byte that our side leaves untouched does not count).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "ispcore_irq_main_fd_work"; KVA = 0x81000000; KSZ = 0x2000; CBVA = 0x82000000; M = 0xffffffff
SD, OPS, SOPS, CORE, STREAM = 0, 0x200, 0x280, 0x400, 0x1000
NAMES = {"tisp_msca_state": "state", "tisp_msca_Shd_ctrl": "shadow", "t41_msca_commit_frame_shadow": "shadow", "ispcore_sensor_ops_ioctl": "sensor",
         "printk": None, "t41_heapwatch_mark": None, "t41_note": None}


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        e.stubname[CBVA] = "sensor_cb"; e.hle["sensor_cb"] = lambda e_: self.trap("sensor")
        for n, tag in NAMES.items():
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(tag), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(tag)
        for n in (FN, "ispcore_sd", "tisp_msca_state", "ispcore_sensor_ops_ioctl"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, tag):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]
        if tag == "state": self.log.append((tag,)); return self.c["state"]
        if tag == "shadow": self.log.append((tag,)); return 0
        if tag == "sensor":
            w = struct.unpack("<2I", e.read(a[2], 8)); k = len(self.log)
            self.log.append((tag, a[0], a[1]) + (w[:1] if a[1] == 0x02000015 else w)); return self.c["rets"][k % len(self.c["rets"])]
        return 0
    def run(self, c, mem=None, state=None):
        e = self.e; self.c = dict(c, state=c["state"] if state is None else state); self.log = []
        e.write(KVA, mem or c["mem"]); e.write(e.symaddr["ispcore_sd"], struct.pack("<I", KVA + SD))
        r = e.call(FN, 0)
        return (r.stop, tuple(self.log), e.read(KVA, KSZ))


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(SD + 252, KVA + OPS); w(OPS + 12, KVA + SOPS); w(SOPS + 8, CBVA)
    w(SD + 268, ch([KVA + CORE] * 12 + [0])); w(CORE + 360, KVA + STREAM); w(STREAM + 296, ch([0, 0, 0, 1, rnd.getrandbits(32)]))
    for k in range(10): w(CORE + 476 + 8 * k, ch([0, 0, 1, rnd.getrandbits(32)]))
    return {"mem": bytes(mem), "state": ch([0, 0, 1, 5]), "rets": ch([[0], [0, -22 & M], [-515 & M], [1, 0, 0]])}


def mutated(c, k):
    """(mem, state) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); st = c["state"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    core = rd(SD + 268) != 0; idle = rd(STREAM + 296) == 0
    if k == 1: st = 0 if st else 1                                              # tisp_msca_state answer
    elif k == 2 and core and idle and rd(CORE + 476 + 8): m[CORE + 476 + 12] ^= 0x5a   # value of request 1
    elif k == 3 and core and rd(CORE + 516): m[CORE + 520] ^= 0x5a                   # flip value
    elif k == 4 and core and rd(CORE + 476 + 72): m[STREAM + 296:STREAM + 300] = struct.pack("<I", 0 if not idle else 1)   # busy word
    elif k == 5 and core and idle and not rd(CORE + 476 + 48): m[CORE + 476 + 48] = 1    # request 6 raised
    elif k == 6 and core and idle and rd(CORE + 476 + 24): m[CORE + 476 + 24:CORE + 476 + 28] = bytes(4)   # request 3 dropped
    else: return None
    return bytes(m), st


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
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd); mem = st = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, st = mu
        rv = V.run(c); ro = O.run(c, mem, st); ran += 1
        if a.mutate: ro = ro[:2] + (unmutate(c["mem"], mem, rv[2], ro[2]),)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]:
                k = next((k for k in range(min(len(rv[1]), len(ro[1]))) if rv[1][k] != ro[1][k]), min(len(rv[1]), len(ro[1])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[1]), len(ro[1]), rv[1][k:k + 1], ro[1][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[2] != ro[2]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[2][i] != ro[2][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x: vendor %#x ours %#x" % (len(offs), offs[0], struct.unpack("<I", rv[2][offs[0]:offs[0] + 4])[0], struct.unpack("<I", ro[2][offs[0]:offs[0] + 4])[0]))
            if bad <= a.show and not a.mutate: print("case %d: %s" % (n, "; ".join(d)[:500]))
    if a.mutate:
        print("oracle_t41_fd_work_539y: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_fd_work_539y: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
