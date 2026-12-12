#!/usr/bin/env python3
"""t23_ae_hw_cases.py [N] [SEED]: deterministic states for the T23 tiziano_ae_set_hardware_param oracle (openimp #539,
worker Z5; tools/ko_emu/oracle_t23_ae_hw.py, tests/t23_ae_hw_check.sh).  One case per line: unit (a0: 0 / 1 / other),
skip (a2: 0 / set), the 38 parameter words (full 32-bit values and small register fields; word 35 on and around the
255 threshold)."""
import random, sys

def mkcase(rnd):
    ch = rnd.choice; r = rnd.randrange
    unit = ch([0, 0, 0, 1, 1, 1, 2, 0xffffffff, r(0, 1 << 32)])
    skip = ch([0, 0, 0, 1, r(0, 1 << 32)])
    p = [ch([r(0, 16), r(0, 256), r(0, 1 << 32)]) for _ in range(38)]
    p[35] = ch([r(0, 255), 0, 1, 2, 3, 254, 255, 256, r(255, 1 << 12), r(0, 1 << 32)])
    return [unit, skip] + p

def cases(n, seed):
    rnd = random.Random(seed)
    for _ in range(n): yield mkcase(rnd)

if __name__ == "__main__":
    a = sys.argv[1:]; n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed): print(" ".join(str(x) for x in c))
