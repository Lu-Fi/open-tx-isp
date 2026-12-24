#!/usr/bin/env python3
"""model_t41_dqbuf_lock_2147.py OUR_T41_NOINL_O [--n 200] [--seed 2147]

t41_frame_channel_dqbuf_clean takes the done list under the channel +0x2e0 spinlock, the lock frame_chan_event
appends under (openimp #2147 A-03, beyond vendor: stock DQBUF 0x11320 uses +0x230).  Our object in Unicorn: a
streaming channel with 1..3 done buffers; copy_from_user and the two spinlock calls are stubbed (logged), the run
stops at the next kernel call (or a fault on the random buffer words after the unlock).  Required: every lock / unlock argument is channel +0x2e0, the first done buffer is
unlinked (poisoned 0x100 / 0x200) between a lock and its unlock, and done_count drops by one.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x4000; CH, USER = 0x0, 0x3000


class Side:
    def __init__(self, path):
        self.log = []
        hle = {"private_copy_from_user": self.cfu, "__private_spin_lock_irqsave": self.lk, "private_spin_unlock_irqrestore": self.ul}
        self.e = e = KoEmu(path, hle=hle, max_insns=100_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    def cfu(self, e):
        d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return 0
    def lk(self, e): self.log.append(("lock", e.get_reg(UC_MIPS_REG_A0), self.first())); return 0
    def ul(self, e): self.log.append(("unlock", e.get_reg(UC_MIPS_REG_A0), self.first())); return 0
    def first(self): return struct.unpack("<II", self.e.read(self.b0 + 0x60, 8))
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); self.log = []; self.b0 = c["bufs"][0]
        r = e.call("t41_frame_channel_dqbuf_clean", KVA + CH, KVA + USER)
        return r.stop, list(self.log), struct.unpack("<I", e.read(KVA + CH + 0x234, 4))[0]


def gen(rnd):
    mem = bytearray(rnd.randbytes(KSZ)); w = lambda o, v: mem.__setitem__(slice(o, o + 4), struct.pack("<I", v & M))
    typ = rnd.choice([1, 2, 9]); w(CH + 0x2c, typ); mem[CH + 0x250] = 1 | (rnd.getrandbits(8) & 0xfe)
    for i in range(0, 0x100, 4): w(USER + i, typ)
    k = rnd.randint(1, 3); bufs = [KVA + 0x800 + 0x400 * i for i in range(k)]; head = KVA + CH + 0x228
    nodes = [b + 0x60 for b in bufs]; ring = [head] + nodes
    for i, n in enumerate(ring):
        w((n - KVA), ring[(i + 1) % len(ring)]); w((n - KVA) + 4, ring[i - 1])
    w(CH + 0x234, k + rnd.randint(0, 3))
    return {"mem": bytes(mem), "bufs": bufs, "cnt": struct.unpack_from("<I", mem, CH + 0x234)[0]}


def check(c, r):
    if r[0] is not None and r[0].startswith("unmapped") and not any(x[0] == "unlock" for x in r[1]):
        return "fault %s" % r[0]      # a fault after the unlock (random buffer words) is not part of this model
    locks = [x for x in r[1] if x[1] != KVA + CH + 0x2e0]
    if locks: return "lock %#x (want channel +0x2e0)" % locks[0][1]
    if not r[1] or r[1][0][0] != "lock": return "no lock before the unlink"
    ul = [x for x in r[1] if x[0] == "unlock"]
    if not ul or ul[0][2] != (0x100, 0x200): return "first buffer not unlinked inside the lock"
    if r[1][0][2] == (0x100, 0x200): return "unlinked before the lock"
    if r[2] != c["cnt"] - 1: return "done_count %d (want %d)" % (r[2], c["cnt"] - 1)
    return ""


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=200); ap.add_argument("--seed", type=int, default=2147); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); bad = 0
    for n in range(a.n):
        c = gen(rnd); r = O.run(c)
        if r[0] is not None and r[0].startswith("unmapped"): O = Side(a.ours)
        d = check(c, r)
        if d:
            bad += 1
            if bad <= a.show: print("case %d: %s (%s)" % (n, d, r[1]))
    print("model_t41_dqbuf_lock_2147: %d cases, %d mismatches" % (a.n, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
