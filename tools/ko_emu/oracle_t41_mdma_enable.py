#!/usr/bin/env python3
"""oracle_t41_mdma_enable.py VENDOR_T41_KO OUR_T41_O [--n 2000] [--seed 539] [--mutate K]

openimp #539: T41 vic_mdma_enable (VIC MDMA raw capture setup, used by the isp-w02 snapraw path), the vendor
instructions (tx-isp-t41.ko 0x3748) against our object (tx_isp_t41_recovered.o, Kbuild flags) in Unicorn.
State per case: a random VIC object (input slot width/height at +0x114/+0x118 + index*96, register base at +0xe8),
index, wdr flag, and the three stack arguments buffer count / buffer address / format.  Compared after the call:
every byte of the VIC register window 0x300..0x354 and the five vic_mdma_* state words.  The return value is not
compared (the vendor returns a scratch register, the caller ignores it).
--mutate K perturbs OUR inputs (K=1 count, 2 address, 3 format, 4 wdr flag): the run must then fail.
Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--mutate", type=int, default=0)
a = ap.parse_args(); rnd = random.Random(a.seed)
V = KoEmu(a.vendor); O = KoEmu(a.ours)
GL = ("vic_mdma_ch0_set_buff_index", "vic_mdma_ch1_set_buff_index", "vic_mdma_bypass_onoff",
      "vic_mdma_ch0_sub_get_num", "vic_mdma_ch1_sub_get_num")
for e in (V, O):
    for n in GL + ("vic_mdma_enable",):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, n))
    e.vic = e.alloc(0x400); e.regs = e.alloc(0x400)


def run(e, vicb, regb, gl, args, st):
    e.write(e.vic, vicb); e.write(e.vic + 0xe8, struct.pack("<I", e.regs)); e.write(e.regs, regb)
    for n, v in zip(GL, gl): e.write(e.addr(n), struct.pack("<I", v))
    r = e.call("vic_mdma_enable", e.vic, *args, stack_args=st)
    if r.stop: sys.exit("%s stopped: %s" % (e.f.name, r.stop))
    return e.read(e.regs, 0x400), tuple(struct.unpack("<I", e.read(e.addr(n), 4))[0] for n in GL)


pick = rnd.choice; bad = 0; seen = set()
for k in range(a.n):
    vicb = bytes(rnd.getrandbits(8) for _ in range(0x400)); regb = bytes(rnd.getrandbits(8) for _ in range(0x400))
    gl = [rnd.getrandbits(32) for _ in GL]
    idx = pick((0, 0, 1, 2)); wdr = pick((0, 1, rnd.getrandbits(32)))
    num = pick((0, 1, 2, 4, 7, 8, 9, rnd.getrandbits(32))); pa = rnd.getrandbits(32)
    fmt = pick((0, 7, 7, 0x107, rnd.getrandbits(8), rnd.getrandbits(32)))
    seen.add(((fmt & 255) == 7, bool(wdr), num < 8))
    x = run(V, vicb, regb, gl, (idx, rnd.getrandbits(32), wdr), (num, pa, fmt))
    if a.mutate == 1: num ^= 1
    if a.mutate == 2: pa ^= 0x1000
    if a.mutate == 3: fmt ^= 7
    if a.mutate == 4: wdr = 0 if wdr else 1
    y = run(O, vicb, regb, gl, (idx, rnd.getrandbits(32), wdr), (num, pa, fmt))
    if x != y:
        bad += 1
        if bad <= 4:
            d = [("%#x" % o, x[0][o:o + 4].hex(), y[0][o:o + 4].hex()) for o in range(0, 0x400, 4) if x[0][o:o + 4] != y[0][o:o + 4]]
            print("case %d idx %d wdr %#x num %#x pa %#x fmt %#x: regs(vendor, ours) %s state %s / %s" % (k, idx, wdr, num, pa, fmt, d[:6], x[1], y[1]))
print("oracle_t41_mdma_enable: %d cases, %d branch classes of 8, %d mismatches" % (a.n, len(seen), bad))
sys.exit(1 if bad or len(seen) < 8 else 0)
