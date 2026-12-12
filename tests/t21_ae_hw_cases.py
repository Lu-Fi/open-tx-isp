#!/usr/bin/env python3
"""t21_ae_hw_cases.py [N] [SEED]: deterministic states for the T21 tiziano_ae_set_hardware_param oracle (openimp #539,
worker Z; tools/ko_emu/oracle_t21_ae_hw.py and tests/t21_ae_hw_check.sh).  One case per line: first par[38]."""
import random, sys

def mkcase(rnd, n):
    par = [rnd.choice([rnd.randrange(0, 256), rnd.randrange(0, 16), rnd.getrandbits(32)]) for _ in range(38)]
    par[35] = rnd.choice([254, 255, 256, 0, 1, 2, 3, rnd.randrange(0, 300), rnd.getrandbits(32), 0x80000001])
    return dict(first=rnd.choice([0, 0, 1, 7]), par=par)

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(" ".join(str(x) for x in [c["first"]] + c["par"]))
