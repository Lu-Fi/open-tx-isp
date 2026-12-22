#!/usr/bin/env python3
"""oracle_t41_frame_chan_event_539y.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor frame_chan_event (tx-isp-t41.ko 0x109f0, buffer-done handler of a frame channel) against ours
(tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: a pad, its frame source with three 820-byte channels (random bytes), 0..5 queued buffers (key, state,
reserved block, linked at +0x58), an empty or one-entry done list, the event block (key of one queued buffer or an
unknown one, sequence, two 16-bit words), direct_mode, lastaddr[], isp_err3 and the raw monotonic time.
Kernel helpers (lock, unlock, wake_up, complete, getrawmonotonic, isp_printf, dump_msca_regs) are trapped on both
sides and logged with their arguments (isp_printf: format text + arguments).
Compared: return value, ordered call log, all channels, every buffer and reserved block, the done-list entry,
lastaddr[], isp_err3.
Known and intended differences, handled by the harness:
- ours signals the channel-0 frame-done waiters after the unlock (t41_fs_frame_done_signal, own code, openimp #1139
  history); the call is trapped and checked on its own: exactly when channel id 0 completed at least one buffer.
- pointers outside kernel memory (pad, frame source, event block, buffers, reserved block): the vendor dereferences
  them, ours returns -EINVAL / stops; only a NULL or error-value pad and a NULL event block are generated.
Coverage: every vendor instruction of the function must have run.
--mutate K (1..8): OUR side gets one changed input the function must honour; every mutant must show mismatches
(a changed input byte that our side leaves untouched does not count).
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, BASE
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "frame_chan_event"; KVA = 0x81000000; KSZ = 0x4000; M = 0xffffffff; CHSZ = 820; VB = 0x80
PAD, FS, DESC, CHANS, BUFS, RSV, DONE = 0, 0x100, 0x400, 0x800, 0x1800, 0x2000, 0x2100
TRAPS = ("isp_printf", "dump_msca_regs", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "private_getrawmonotonic",
         "private_wake_up", "private_complete", "t41_fs_frame_done_signal")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in TRAPS:
            if n in e.symaddr:      # defined in the object: trap its first instruction
                e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def cstr(self, p):
        try: b = self.e.read(p, 96)
        except Exception: return None
        s = b.split(b"\0")[0]
        return s.decode("latin1") if len(s) > 3 and all(32 <= c < 127 or c == 10 for c in s) else None
    def trap(self, name):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "isp_printf":
            fmt = self.cstr(a[1]) or "?"; n = len(re.findall(r"%[^%]", fmt)); sp = e.get_reg(UC_MIPS_REG_SP)
            av = a[2:] + [struct.unpack("<I", e.read(sp + 16 + 4 * k, 4))[0] for k in range(4)]
            self.log.append((name, a[0], fmt) + tuple(self.cstr(v) or v for v in av[:n]))
        elif name == "private_getrawmonotonic": e.write(a[0], struct.pack("<2I", *self.c["ts"])); self.log.append((name,))
        elif name == "__private_spin_lock_irqsave": self.log.append((name, a[0], struct.unpack("<I", e.read(a[1], 4))[0]))
        elif name == "private_spin_unlock_irqrestore": self.log.append((name, a[0], a[1]))
        elif name == "t41_fs_frame_done_signal": self.signal += 1
        elif name == "dump_msca_regs": self.log.append((name,))
        else: self.log.append((name, a[0]))
        return 0
    def sym(self, n):
        if n not in self.e.symaddr: sys.exit("%s: no symbol %s" % ("vendor" if self.vendor else "ours", n))
        return self.e.symaddr[n]
    def run(self, c, mem=None, glob=None):
        e = self.e; self.c = c; self.log = []; self.signal = 0; g = glob or c["glob"]
        e.write(KVA, mem or c["mem"])
        e.write(self.sym("direct_mode"), struct.pack("<I", g[0])); e.write(self.sym("isp_err3"), struct.pack("<I", g[1]))
        e.write(self.sym("lastaddr"), g[2])
        r = e.call(FN, c["pad"], c["evt"], c["desc"])
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ), e.read(self.sym("lastaddr"), 24),
                e.read(self.sym("isp_err3"), 4)), self.signal


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    idx = rnd.randrange(3); c0 = CHANS + idx * CHSZ; n = ch([0, 1, 1, 2, 2, 3, 4, 5]); head = KVA + c0 + 0x21c
    w(PAD, KVA + FS); mem[PAD + 4] = idx; w(FS + 0x114, KVA + CHANS); w(FS + 0x118, 3)
    nodes = [KVA + BUFS + k * VB + 0x58 for k in range(n)]; chain = [head] + nodes + [head]
    for k in range(n):
        b = BUFS + k * VB; w(b + 0x34, 0x10000 + 0x1000 * k); w(b + 0x48, ch([3] * 9 + [2, 4])); w(b + 0x3c, KVA + RSV + 8 * k)
        w(b + 0x58, chain[k + 2]); w(b + 0x5c, chain[k])
    w(c0 + 0x21c, chain[1]); w(c0 + 0x220, chain[-2]); w(c0 + 0x224, n)
    if rnd.random() < 0.7: w(c0 + 0x228, KVA + c0 + 0x228); w(c0 + 0x22c, KVA + c0 + 0x228)
    else: w(c0 + 0x228, KVA + DONE); w(c0 + 0x22c, KVA + DONE); w(DONE, KVA + c0 + 0x228); w(DONE + 4, KVA + c0 + 0x228)
    w(c0 + 0x2dc, ch([0, 0, 0, 1, 2, 5])); w(c0 + 0x2f4, ch([4, 4, 3, 0]))
    key = ch([0x10000 + 0x1000 * k for k in range(n)] * 4 + [0x7777000])
    w(DESC + 8, key); w(DESC + 0x1c, ch([0, 1, 7, 0x12345, M, rnd.getrandbits(32)]))
    r = rnd.random(); pad, desc, evt = KVA + PAD, KVA + DESC, 0x3000006
    if r < 0.03: desc = 0
    elif r < 0.05: pad = ch([0, 0xfffff001, M])
    elif r < 0.08: evt = ch([0x3000005, 0x3000007, 0])
    ts = (rnd.getrandbits(32), ch([0, 999, 1000, 999999999, 123456789, rnd.randrange(10 ** 9), rnd.getrandbits(32)]))
    return {"mem": bytes(mem), "pad": pad, "desc": desc, "evt": evt, "ts": ts, "c0": c0, "n": n, "key": key,
            "glob": (ch([0, 0, 1]), rnd.getrandbits(32), rnd.randbytes(24))}


def mutated(c, k):
    """(mem, glob) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); g = c["glob"]; c0 = c["c0"]; live = c["pad"] == KVA + PAD and c["desc"] and c["evt"] == 0x3000006
    hit = c["key"] != 0x7777000; rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]
    if not live: return None
    if k == 1 and c["n"]: m[DESC + 8] ^= 0x40                             # event key
    elif k == 2 and hit: m[DESC + 0x1c] ^= 0x5a                           # sequence
    elif k == 3 and hit: m[BUFS + 0x48] ^= 7                              # state of the first queued buffer
    elif k == 4 and hit and rd(c0 + 0x2dc) == 0: g = (g[0] ^ 1, g[1], g[2])   # direct_mode
    elif k == 5 and hit: m[DESC + 0x1a] ^= 0x5a                           # 16-bit word for the reserved block
    elif k == 6 and c["n"] == 0: m[c0 + 0x2f4] ^= 4                       # empty-queue note only in state 4
    elif k == 7 and c["n"] and not hit:                                   # lastaddr word of this channel (named in the note)
        la = bytearray(g[2]); la[4 * rd(c0 + 0x2dc)] ^= 0x5a; g = (g[0], g[1], bytes(la))
    elif k == 8 and c["n"]: m[c0 + 0x2dc] = (m[c0 + 0x2dc] + 1) % 6       # channel id (lastaddr slot, notes, signal)
    else: return None
    return bytes(m), g


def unmutate(mem0, mem1, outv, outo):
    """Mutant runs: a changed input byte our side left as it was counts as equal (only what the function did with it may differ)."""
    o = bytearray(outo)
    for i in range(len(mem0)):
        if mem0[i] != mem1[i] and o[i] == mem1[i]: o[i] = outv[i]
    return bytes(o)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd); mem = glob = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, glob = mu
        (rv, _), (ro, sig) = V.run(c), O.run(c, mem, glob); ran += 1
        if a.mutate: ro = ro[:3] + (unmutate(c["mem"], mem, rv[3], ro[3]),) + ro[4:]
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        done = sum(1 for x in rv[2] if x[0] == "private_complete")
        want = 1 if done and struct.unpack("<I", c["mem"][c["c0"] + 0x2dc:c["c0"] + 0x2e0])[0] == 0 else 0
        if rv != ro or (sig != want and not a.mutate):
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x (channel +%#x): vendor %#x ours %#x" % (len(offs), offs[0], (offs[0] - c["c0"]) & M,
                         struct.unpack("<I", rv[3][offs[0]:offs[0] + 4])[0], struct.unpack("<I", ro[3][offs[0]:offs[0] + 4])[0]))
            if rv[4] != ro[4]: d.append("lastaddr differs"); kinds["lastaddr"] = kinds.get("lastaddr", 0) + 1
            if rv[5] != ro[5]: d.append("isp_err3 vendor %s ours %s" % (rv[5].hex(), ro[5].hex())); kinds["err3"] = kinds.get("err3", 0) + 1
            if sig != want: d.append("frame-done signal %d, expected %d" % (sig, want)); kinds["signal"] = kinds.get("signal", 0) + 1
            if bad <= a.show and not a.mutate: print("case %d n %d key %#x: %s" % (n, c["n"], c["key"], "; ".join(d)[:600]))
    if a.mutate:
        print("oracle_t41_frame_chan_event_539y: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_frame_chan_event_539y: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
