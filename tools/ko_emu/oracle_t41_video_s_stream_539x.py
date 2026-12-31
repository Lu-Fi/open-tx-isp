#!/usr/bin/env python3
"""oracle_t41_video_s_stream_539x.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_video_s_stream (tx-isp-t41.ko, the ISP core's stream on/off with the fan-out to the 16 child
widgets) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn
(openimp #539).
State per case: the core subdev with 16 child slots (empty, or a child whose video ops or stream callback are
missing), the core with the per-input state words and six frame channels, and the argument {enable, vinum}.
The child stream callbacks and the callees (ispcore_frame_channel_streamoff, isp_interrupts_enable,
isp_interrupts_disable, tisp_ipc_triger, system_reg_read, system_reg_write) are trapped on both sides, logged with
their arguments and answered with the same values (0, -515, other errors; register 0x204 turns idle after 0..3
reads).
Compared: the return value, the ordered call log, and every byte of the data region after the call.
Known and intended differences, handled by the harness:
- ours has its own guards the vendor does not have (NULL / out-of-range arguments, vinum outside 0..2, NULL core,
  NULL channel array or channel, child or ops pointers outside kernel memory, a child slot that is the core
  itself): such states are not generated (the vendor dereferences them);
- ours stops the tone-mapping worker first, tells the capture layer about the stop and writes notes (register
  reads other than 0x200 / 0x204 are debug reads of those notes): not logged;
- ours bounds the idle wait on register 0x204 (100000 reads) where the vendor waits for ever: the harness answers
  idle after at most 3 reads;
- ours runs with its deferred-start switches off and no ISP started (t41_defer_sensor_start, t41_defer_isp_start,
  t41_isp_stream_started = 0, no sensor size in tisp_par_info), the state in which it does what the vendor does;
- ours pulses bit 2 of register 0x24 after the idle wait of a stop (openimp #2497, docs/BEYOND_VENDOR.md): exactly
  one read and the two writes, directly after the last idle read, are required (with_pulse), nothing else is allowed;
- the vendor takes the core spinlock around the state check (trapped, not logged).
Coverage: all vendor instructions of the function must have run.
--mutate K (1..6): OUR side gets a changed input or callee answer the function must honour; every mutant must show
mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "ispcore_video_s_stream"; KVA = 0x81000000; KSZ = 0x4000; CBVA = 0x82000000; M = 0xffffffff
SD, CORE, CH, ARG, CHILD = 0, 0x800, 0x1000, 0x1800, 0x2000
CALLEES = ("ispcore_frame_channel_streamoff", "isp_interrupts_enable", "isp_interrupts_disable", "tisp_ipc_triger",
           "system_reg_read", "system_reg_write")
QUIET_V = ("isp_printf", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore")
QUIET_O = ("printk", "t41_note", "t41_tmo_stream_stop", "tx_isp_t41_capture_stopped", "t41_heapwatch_mark")
OURS_ZERO = ("t41_defer_sensor_start", "t41_defer_isp_start", "t41_isp_stream_started")
ENOIOCTLCMD = -515 & M


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        keep = lambda fn: (lambda e_: (fn(), e_.get_reg(UC_MIPS_REG_V1)))    # the vendor keeps v1 across its own callees
        for k in range(16):
            e.stubname[CBVA + 0x10 * k] = "cb%d" % k; e.hle["cb%d" % k] = keep(lambda: self.trap("cb"))
        for n in CALLEES:
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
            e.stubname[e.symaddr[n]] = n; e.hle[n] = (lambda c: keep(lambda: self.trap(c)))(n)
        for n in QUIET_V if vendor else QUIET_O:
            e.hle[n] = keep(lambda: 0)
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.zero = [] if vendor else [e.symaddr[n] for n in OURS_ZERO if n in e.symaddr]   # a switch that is always 0 has no symbol
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def trap(self, name):
        e = self.e; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        if name == "system_reg_read":
            if a0 == 0x204: self.polls += 1; self.log.append(("read", a0)); return 1 if self.polls > self.c["idle"] else 0
            if a0 == 0x200: self.log.append(("read", a0)); return self.c["r200"]
            if a0 == 0x24: self.log.append(("read", a0)); return r24(self.c)
            return 0x5a5a0000 | a0 & 0xffff                      # debug reads of our notes
        if name == "cb":
            k = self.ncb; self.ncb += 1; self.log.append((name, a0, a1) + struct.unpack("<2I", e.read(a1, 8))); r = self.c["rets"]; return r[k % len(r)]
        if name == "system_reg_write": self.log.append((name, a0, a1))
        elif name == "isp_interrupts_disable": self.log.append((name, a0, a1))
        elif name == "tisp_ipc_triger": self.log.append((name,))
        else: self.log.append((name, a0))
        return 0
    def run(self, c, mem=None, rets=None):
        e = self.e; self.c = dict(c, rets=rets or c["rets"]); self.log = []; self.polls = self.ncb = 0
        for a in self.zero: e.write(a, bytes(4))
        e.write(KVA, mem or c["mem"])
        r = e.call(FN, KVA + SD, KVA + ARG)
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ))


def r24(c): return (c["r200"] * 0x9e3779b1 ^ 0x24) & M


def with_pulse(log, c):
    """The vendor log plus the #2497 pulse that ours must do after the last idle read of a stop."""
    k = max((i for i, x in enumerate(log) if x == ("read", 0x204)), default=None)
    if k is None: return log
    v = r24(c)
    return log[:k + 1] + (("read", 0x24), ("system_reg_write", 0x24, v | 4), ("system_reg_write", 0x24, v & ~4 & M)) + log[k + 1:]


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    vinum = rnd.randrange(3); w(ARG, ch([0, 0, 0, 1, 1, 1, 2, rnd.getrandbits(32)])); w(ARG + 4, vinum)
    w(SD + 0x10c, KVA + CORE); w(CORE + 0x1ac, KVA + CH)
    for i in range(3):
        w(CORE + 0x128 + 4 * i, ch([0, 1, 2, 3, 3, 3, 4, 4, 4, 5, 0x80000000, 0xffffffff, 0x7fffffff, rnd.getrandbits(32)]))
    for i in range(6):
        w(CH + i * 232 + 128, ch([4, 4, 3, 5, 0, rnd.getrandbits(32)])); w(CH + i * 232 + 132, KVA + CH + i * 232)
    for k in range(16):
        c0 = CHILD + k * 0x100; kind = ch([0, 0, 0, 1, 1, 2, 3])
        w(SD + 0x3c + 4 * k, KVA + c0 if kind else 0)
        w(c0 + 0xfc, KVA + c0 + 0x80); w(c0 + 0x84, 0 if kind == 2 else KVA + c0 + 0xa0); w(c0 + 0xa0, 0 if kind == 3 else CBVA + 0x10 * k)
    bad = ch([-22 & M, -1 & M, -19 & M, 5])
    rets = ch([[0], [0], [0], [0, 0, ENOIOCTLCMD], [ENOIOCTLCMD], [0, 0, 0, bad], [bad], [0, ENOIOCTLCMD, 0, 0, bad], [0, bad]])
    return {"mem": bytes(mem), "rets": rets, "idle": rnd.randrange(4), "r200": ch([0, 1, rnd.getrandbits(32)])}


def mutated(c, k):
    """(mem, rets) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); r = c["rets"]; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    wr = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    en, vinum = rd(ARG), rd(ARG + 4); st = CORE + 0x128 + 4 * vinum; s = rd(st); ok = s < 0x80000000 and s >= 3
    if k == 1 and ok and s in (3, 4): wr(st, 7 - s)                              # state 3 <-> 4
    elif k == 2 and ok: wr(ARG, 0 if en else 1)                                 # enable flipped
    elif k == 3 and ok and not en and s == 4: wr(CH + 128, 3 if rd(CH + 128) == 4 else 4)   # frame channel 0 streaming or not
    elif k == 4 and ok and r == [0]: r = [-22 & M]                              # a child fails
    elif k == 5 and not ok: wr(st, 3)                                           # the input is ready after all
    elif k == 6 and ok and r in ([0], [ENOIOCTLCMD]):                           # the first child with a callback loses it
        for i in range(16):
            c0 = CHILD + i * 0x100
            if rd(SD + 0x3c + 4 * i) and rd(c0 + 0x84) and rd(c0 + 0xa0): wr(c0 + 0xa0, 0); r = [-22 & M]; break
        else: return None
        if not any(rd(SD + 0x3c + 4 * j) and rd(CHILD + j * 0x100 + 0x84) and rd(CHILD + j * 0x100 + 0xa0) for j in range(i + 1, 16)): return None
    else: return None
    return bytes(m), r


def delta(before, after):
    """The bytes a call changed: a mutant is judged by what the function did, not by its changed input."""
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = rets = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, rets = mu
        rv = V.run(c); ro = O.run(c, mem, rets); ran += 1
        if ("read", 0x24) in rv[2]: sys.exit("oracle: the vendor reads 0x24 here, the #2497 row is wrong")
        rv = rv[:2] + (with_pulse(rv[2], c),) + rv[3:]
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
                en, vi = struct.unpack("<2I", c["mem"][ARG:ARG + 8]); st = struct.unpack("<I", c["mem"][CORE + 0x128 + 4 * vi:CORE + 0x12c + 4 * vi])[0]
                print("case %d enable %#x vinum %d state %#x rets %s: %s" % (n, en, vi, st, [hex(x) for x in c["rets"]], "; ".join(d)[:420]))
    if a.mutate:
        print("oracle_t41_video_s_stream_539x: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_video_s_stream_539x: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
