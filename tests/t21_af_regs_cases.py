#!/usr/bin/env python3
"""t21_af_regs_cases.py [N] [SEED]: deterministic states for the T21 tiziano_af_set_regs oracle (openimp #539,
worker Z; tools/ko_emu/oracle_t21_af_regs.py and tests/t21_af_regs_check.sh).  BLK = the AF blocks read (words).
Zone counts 1..15 / 1..17 (the zone step divides by them and fills the block; zero or larger counts are undefined /
overrun in the vendor too).  One case per line: the words of all blocks in BLK order."""
import random, sys
BLK = [("IspAfStaticParam", 14), ("stAFParam_Zone", 36), ("stAFParam_ThresEnable", 13), ("stAFParam_FIR0_V", 5),
       ("stAFParam_FIR1_V", 5), ("stAFParam_IIR0_H", 10), ("stAFParam_IIR1_H", 10), ("stAFParam_FIR0_Ldg", 8),
       ("stAFParam_FIR1_Ldg", 8), ("stAFParam_IIR0_Ldg", 8), ("stAFParam_IIR1_Ldg", 8), ("stAFParam_FIR0_Coring", 4),
       ("stAFParam_FIR1_Coring", 4), ("stAFParam_IIR0_Coring", 4), ("stAFParam_IIR1_Coring", 4)]

def mkcase(rnd, n):
    w = lambda: rnd.choice([rnd.randrange(0, 16), rnd.randrange(0, 256), rnd.getrandbits(32)])
    st = {k: [w() for _ in range(l)] for k, l in BLK}
    z = st["stAFParam_Zone"]; s = st["IspAfStaticParam"]
    z[3] = rnd.choice([1, 2, 3, 14, 15, rnd.randrange(1, 16)])
    z[1] = rnd.choice([1, 2, 3, 16, 17, rnd.randrange(1, 18)])
    s[12] = rnd.choice([rnd.randrange(0, 4000), 15, 14, 0, rnd.getrandbits(32)])
    s[13] = rnd.choice([rnd.randrange(0, 4000), 3, 2, rnd.getrandbits(32)])
    return st

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 1000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for st in cases(n, seed):
        print(" ".join(str(x) for k, l in BLK for x in st[k]))
