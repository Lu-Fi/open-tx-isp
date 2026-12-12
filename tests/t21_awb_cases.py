#!/usr/bin/env python3
"""t21_awb_cases.py [N] [SEED]: deterministic states for the T21 JZ_Isp_Awb oracle (openimp #539, worker Z;
tools/ko_emu/oracle_t21_awb.py and tests/t21_awb_check.sh).  Printed format, one case per line:
ev mode[3] par[45] ct ct_last srcnum pix low[2] flag frz ctd0[15] fpga0[10]."""
import random, sys

def mkcase(rnd, n):
    # data words never look like emulator object addresses (KoEmu maps module sections at 0x1xxxxxxx), or the
    # pointer symbolisation would name them (oracle harness fault 2026-12-12)
    w = lambda: (lambda x: x ^ 0x30000000 if x >> 28 == 1 else x)(rnd.getrandbits(32))
    mode = sorted(rnd.randrange(0, 4000) for _ in range(3)) if n % 4 else [w() >> 22, w() >> 22, w() >> 22]
    ev = rnd.choice([rnd.randrange(0, 4 << 20), (rnd.choice(mode) << 10), (rnd.choice(mode) << 10) - 1,
                     (rnd.choice(mode) << 10) + 1, w(), 0]) & 0xffffffff
    return dict(ev=ev, mode=mode, par=[w() for _ in range(45)], ct=w(), ct_last=w(), srcnum=w(), pix=w(), low=[w(), w()],
                flag=rnd.choice([0, 1, 0, 1, 2]), frz=rnd.choice([0, 0, 0, 1]), ctd0=[w() for _ in range(15)], fpga0=[w() for _ in range(10)])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        v = [c["ev"]] + c["mode"] + c["par"] + [c[k] for k in ("ct", "ct_last", "srcnum", "pix")] + c["low"] + [c["flag"], c["frz"]] + c["ctd0"] + c["fpga0"]
        print(" ".join(str(x & 0xffffffff) for x in v))
