#!/usr/bin/env python3
"""oracle_t40_tunning_open_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 600] [--seed 539]

openimp #539: vendor isp_core_tunning_open vs ours (readable rewrite) in Unicorn.  file +0x88 -> +0x100 = core
device (1 KiB random, start words +0x2d0..+0x2d8 from {0, 10, other}), core +0x3e0 = tuning context (256 random
bytes, state word +0x78 from {2, other}).  tisp_enable_tuning is patched to 'jr ra; li v0,0' and counted.
Compared: core device and context bytes, the call count and the return value.  Beyond vendor (#1787): the stock open
returns -1 when the state is not 2 (second opener, not initialised); ours returns 0 like the old lift.
OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; RET = struct.pack("<II", 0x03e00008, 0x24020000)

def setup(path):
    e = KoEmu(path); ad = e.addr("tisp_enable_tuning"); e.write(ad, RET)
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: LOG.append("enable"), begin=ad, end=ad)
    return e

V = setup(a.vendor); O = setup(a.ours)
rnd = random.Random(a.seed); bad = 0; COV = set()
F = V.addr("isp_core_tunning_open"); FNL = V.elf.get_section_by_name(".symtab").get_symbol_by_name("isp_core_tunning_open")[0]["st_size"]
V.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FNL - 1)
for k in range(a.n):
    dev = bytearray(rnd.getrandbits(8) for _ in range(1024)); ctx = bytearray(rnd.getrandbits(8) for _ in range(256))
    struct.pack_into("<I", ctx, 0x78, rnd.choice((2, 2, 2, 3, 0, rnd.getrandbits(32))))
    for i in range(3): struct.pack_into("<I", dev, 0x2d0 + 4 * i, rnd.choice((0, 10, 10, 11, rnd.getrandbits(32))))
    out = []
    for e in (V, O):
        e.heap_reset(); pc = e.alloc(256, bytes(ctx)); d = bytearray(dev); struct.pack_into("<I", d, 0x3e0, pc)
        pd = e.alloc(1024, bytes(d)); fc = e.alloc(0x200, bytes(0x100) + struct.pack("<I", pd) + bytes(0xfc))
        f = e.alloc(0x100, bytes(0x88) + struct.pack("<I", fc) + bytes(0x74)); LOG.clear()
        r = e.call("isp_core_tunning_open", 0x1234, f)
        out.append((r.stop, list(LOG), e.read(pc, 256), e.read(pd, 1024), r.v0 if r.stop is None else None))
    if out[0][4] == 0xffffffff and struct.unpack_from("<I", ctx, 0x78)[0] != 2:
        out[0] = out[0][:4] + (0,)   # #1787: ours lets the open pass
    if out[0] != out[1]:
        bad += 1
        if bad <= 3: print("MISMATCH case %d state %#x" % (k, struct.unpack_from("<I", ctx, 0x78)[0]))
print("oracle_t40_tunning_open_539: %d cases, %d mismatches" % (a.n, bad))
print("vendor instructions executed: %d / %d" % (len(COV), FNL // 4))
bad += len(COV) != FNL // 4
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
