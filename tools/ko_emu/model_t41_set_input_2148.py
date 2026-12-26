#!/usr/bin/env python3
"""model_t41_set_input_2148.py OUR_T41_NOINL_O [--n 300] [--seed 2148]

subdev_sensor_ops_set_input (VIN sensor ioctl 0x2000004) of our T41 object in Unicorn with an unlocked VIN mutex in its
stock place (+0x120 = active[1], count 1), openimp #2148.  Input 1 and above: -EINVAL, VIN block unchanged (the old
code read the mutex count as a sensor pointer).  Input 0: no sensor -> -EINVAL after the list search, the active
sensor again -> 0, off -> events to VIN and sensor, slot cleared.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A1

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000; VIN, SEN, ARG, EV = 0, 0x800, 0x1000, 0x1100


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=2148)
    a = ap.parse_args(); rnd = random.Random(a.seed); bad = 0; log = []
    hle = {n: (lambda e: 0) for n in ("t41_note", "printk", "isp_printf", "private_mutex_lock", "private_mutex_unlock")}
    def side():
        e = KoEmu(a.ours, hle=hle, max_insns=100_000); e._regions = lambda: []; e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        return e
    e = side(); w = lambda m, o, v: struct.pack_into("<I", m, o, v & M)
    for _ in range(a.n):
        m = bytearray(KSZ); num = rnd.choice([0, 0, 1, 1, 2, 3, rnd.getrandbits(32) | 4]); en = rnd.randrange(2); act = rnd.randrange(2)
        w(m, VIN + 0x114, KVA + VIN + 0x114); w(m, VIN + 0x118, KVA + VIN + 0x114); w(m, VIN + 0x120, 1)   # empty list, free mutex
        w(m, EV, 0x03e00008); w(m, EV + 4, 0x00001025)   # jr ra; move v0,zero
        w(m, VIN + 0x80, KVA + EV); w(m, VIN + 0x11c, KVA + SEN if act else 0)
        m[SEN:SEN + 0x200] = b"\0" * 0x200; w(m, ARG, en); w(m, ARG + 4, num)
        for o in range(0x74, 0x98, 4): w(m, SEN + o, KVA + EV)
        e.write(KVA, bytes(m)); r = e.call("subdev_sensor_ops_set_input", KVA + VIN, KVA + ARG, 0); vin = e.read(KVA, 0x200)
        # struct t41_vin_input_cmd = {enable, vinum}; the sensor index field is 0
        want = -22 if num else 0 if not en or act else -22
        ok = r.stop is None and r.v0 & M == want & M and (vin == bytes(m[:0x200]) or (num == 0 and not en and act))
        if num == 0 and not en: ok = ok and vin[0x11c:0x120] == b"\0" * 4
        if not ok: bad += 1; e = side()
    print("model_t41_set_input_2148: %d cases, %d mismatches" % (a.n, bad)); sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
