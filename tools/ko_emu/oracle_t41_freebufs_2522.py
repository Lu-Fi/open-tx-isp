#!/usr/bin/env python3
"""oracle_t41_freebufs_2522.py VENDOR_T41_KO|- OUR_T41_NOINL_O [--n 600] [--seed 2522]

ispcore_frame_channel_freebufs (stock tx-isp-t41.ko 0x70578) in Unicorn, register writes logged.  Required of ours:
the vendor's writes without the two done FIFO clears (0xf01a4 / 0xf01a8 + index * 0x100, openimp #2522, beyond
vendor), in the vendor's order, between lock and unlock of channel +0xa8, and the same return value.
VENDOR = "-": the expected list is computed from the case.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

KVA = 0x81000000; KSZ = 0x2000; PAD, CH = KVA + 0x100, KVA + 0x800; FN = "ispcore_frame_channel_freebufs"


class Side:
    def __init__(self, path):
        self.log = []
        hle = {"system_reg_write": self.wr, "__private_spin_lock_irqsave": self.lk, "private_spin_unlock_irqrestore": self.ul,
               "t41_heapwatch_mark": lambda e: 0}
        self.e = e = KoEmu(path, hle=hle, max_insns=20_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    def wr(self, e): self.log.append(("w", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return 0
    def lk(self, e): self.log.append(("lock", e.get_reg(UC_MIPS_REG_A0))); return 0
    def ul(self, e): self.log.append(("unlock", e.get_reg(UC_MIPS_REG_A0))); return 0
    def run(self, mem):
        self.e.write(KVA, mem); self.log = []; r = self.e.call(FN, PAD)
        return r.stop, r.v0, list(self.log)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=2522)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); V = None if a.vendor == "-" else Side(a.vendor)
    bad = cleared = 0
    for n in range(a.n):
        mem = bytearray(rnd.randbytes(KSZ)); w = lambda o, v: struct.pack_into("<I", mem, o - KVA, v & 0xffffffff)
        flag = rnd.getrandbits(32) & ~0x20 | rnd.choice([0, 0, 0, 0x20]); ch = rnd.choice([CH, CH, CH, 0])
        out = rnd.choice([0, 1, 2, 3, 4, -1]); idx = rnd.choice([0, 1, 2])
        w(PAD + 20, flag); w(PAD + 32, ch); w(CH + 116, out); w(CH + 120, idx)
        exp = []
        if not flag & 0x20 and ch:
            exp = [("lock", CH + 0xa8)] + ([("w", 0xf019c + (idx << 8), 1), ("w", 0xf01a0 + (idx << 8), 1)] if out < 3 else []) + [("unlock", CH + 0xa8)]
        want = (None, 0, exp)
        if V:
            v = V.run(bytes(mem)); keep = [x for x in v[2] if x[0] != "w" or x[1] & 0xff not in (0xa4, 0xa8)]
            if (v[0], v[1], keep) != want: sys.exit("case %d: the vendor run is not the model: %s / %s" % (n, v, want))
        r = O.run(bytes(mem)); cleared += len(exp) == 4
        if r != want:
            bad += 1
            if bad <= 3: print("case %d: ours %s, want %s" % (n, r, want))
    print("oracle_t41_freebufs_2522: %d cases (%d clear), vendor %s, %d mismatches" % (a.n, cleared, "run" if V else "not run", bad))
    sys.exit(1 if bad or not cleared else 0)


if __name__ == "__main__":
    main()
