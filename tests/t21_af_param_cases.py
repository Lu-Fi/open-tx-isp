#!/usr/bin/env python3
"""t21_ae_param_cases.py [N] [SEED]: deterministic states for the T21 tisp_af_param_array_get/_set oracle (openimp
#539, worker Z; tools/ko_emu/oracle_t21_af_param.py and tests/t21_af_param_check.sh).  BLK = the vendor AF blocks
by id 390..408.  Printed format, one case per line: op id len trig0 then the hex of buf (1024 bytes) and of the 19 blocks."""
import random, sys
BLK = [("stAFParam_Zone", 144), ("stAFParam_ThresEnable", 52), ("stAFParam_FIR0_V", 20), ("stAFParam_FIR0_Ldg", 32),
       ("stAFParam_FIR0_Coring", 16), ("stAFParam_FIR1_V", 20), ("stAFParam_FIR1_Ldg", 32), ("stAFParam_FIR1_Coring", 16),
       ("stAFParam_IIR0_H", 40), ("stAFParam_IIR0_Ldg", 32), ("stAFParam_IIR0_Coring", 16), ("stAFParam_IIR1_H", 40),
       ("stAFParam_IIR1_Ldg", 32), ("stAFParam_IIR1_Coring", 16), ("AFParam_PointPos", 8), ("AFParam_Tilt", 20),
       ("AFParam_FvWmean", 60), ("AFParam_Fv", 12), ("AFWeight_Param", 900)]

def mkcase(rnd, n):
    rb = lambda k: bytes(rnd.getrandbits(8) for _ in range(k))
    i = rnd.choice(list(range(385, 414)) + [rnd.getrandbits(32), 0, 0xffffffff])
    want = BLK[i - 390][1] if 390 <= i <= 408 else 0
    return dict(op=rnd.choice(["get", "set", "set"]), id=i, len=rnd.choice([want, want, want, want + 4, 0, rnd.getrandbits(32)]),
                trig0=rnd.choice([0, 0, 7]), buf=rb(1024), pre=[rb(l) for _, l in BLK])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(c["op"], c["id"], c["len"], c["trig0"], c["buf"].hex(), " ".join(p.hex() for p in c["pre"]))
