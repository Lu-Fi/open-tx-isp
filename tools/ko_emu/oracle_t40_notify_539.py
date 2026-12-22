#!/usr/bin/env python3
"""oracle_t40_notify_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 1000] [--seed 539]

openimp #539: vendor tx_isp_notify vs ours (readable rewrite) in Unicorn.  The device context is structured:
16 subdev slots (+0x3c..+0x78), each NULL or a subdev whose ops (+0xfc) point to a table with the core ops (+0x00,
ioctl at +0x20) and the sensor ops (+0x0c, ioctl at +0x08); every pointer level may be NULL.  The vendor reads the
context from globe_ispdev (a pointer), ours has it in regtrace_tx_isp_context (an array): both get the same slots.
The ioctl pointers go to recording stubs (slot, kind, a1, a2) that return a per-case value from {0, -515, other}.
Compared: the call sequence and the return value.  Event 0x01000001 (SYNC_SENSOR_ATTR) is our own guarded short cut
(#147) and not sent.  OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; RV = {}; FN = 0x05000000; CTX = 0x05100000
JR = struct.pack("<II", 0x03e00008, 0x00000000)              # jr ra; nop

def setup(path, vendor):
    e = KoEmu(path)
    e.uc.mem_map(FN, 0x1000); e.uc.mem_map(CTX, 0x1000)
    for i in range(16):
        for kind in (0, 1):
            ad = FN + 0x40 * i + 0x10 * kind; e.write(ad, JR)
            def f(uc, addr, size, ud, i=i, kind=kind):
                LOG.append((i, kind, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2)))
                e.set_reg(UC_MIPS_REG_V0, RV[(i, kind)])
            e.uc.hook_add(UC_HOOK_CODE, f, begin=ad, end=ad)
    if vendor:
        e.write(e.addr("globe_ispdev"), struct.pack("<I", CTX)); slots = CTX + 0x3c
    else:
        slots = e.addr("regtrace_tx_isp_context") + 0x3c
    return e, slots

V = setup(a.vendor, True); O = setup(a.ours, False)
F = V[0].addr("tx_isp_notify"); FNL = 0x110c4 - 0x10fc0; COV = set()   # stock 0x10fc0..0x110c0
V[0].uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FNL - 1)
rnd = random.Random(a.seed); bad = 0; rets = set()
for k in range(a.n):
    ev = rnd.choice((0x1000000, 0x1000002, 0x10000ff, 0x2000000, 0x2000005, 0x3000000, 0, 0xff000000)) | rnd.choice((0, 0, rnd.getrandbits(16)))
    if ev == 0x1000001: ev = 0x1000003
    data = rnd.getrandbits(32); src = rnd.getrandbits(32)
    dens = rnd.choice((0.0, 0.1, 0.5, 0.9))
    slots = []
    for i in range(16):
        if rnd.random() >= dens: slots.append(None); continue
        lv = tuple(rnd.random() < 0.85 for _ in range(4))          # ops, core ops, core ioctl, sensor ops, (sensor ioctl)
        slots.append(lv + (rnd.random() < 0.85,))
        for kind in (0, 1):
            RV[(i, kind)] = rnd.choice((0, 0, 0xfffffdfd, 0xfffffdfd, rnd.choice((1, 0xffffffea, rnd.getrandbits(32)))))
    out = []
    for e, sl in (V, O):
        e.heap_reset(); words = []
        for i, d in enumerate(slots):
            if d is None: words.append(0); continue
            ops_ok, core_ok, cio_ok, sen_ok, sio_ok = d
            core = e.alloc(64, bytes(32) + struct.pack("<I", FN + 0x40 * i if cio_ok else 0) + bytes(28))
            sen = e.alloc(64, bytes(8) + struct.pack("<I", FN + 0x40 * i + 0x10 if sio_ok else 0) + bytes(52))
            ops = e.alloc(64, struct.pack("<4I", core if core_ok else 0, 0, 0, sen if sen_ok else 0) + bytes(48))
            sd = e.alloc(512, bytes(252) + struct.pack("<I", ops if ops_ok else 0x40) + bytes(256))
            words.append(sd)
        e.write(sl, struct.pack("<16I", *words)); LOG.clear()
        r = e.call("tx_isp_notify", src, ev, data)
        # subdev pointers differ between the emulators only by heap layout, which is identical: compare raw
        out.append((r.stop, list(LOG), r.v0 if r.stop is None else None))
    rets.add(out[0][2])
    if out[0] != out[1]:
        bad += 1
        if bad <= 6:
            print("MISMATCH case %d ev %#x slots %s:\n  vendor %s\n  ours   %s" % (k, ev, slots, out[0], out[1]))
print("oracle_t40_notify_539: %d cases, %d mismatches, %d distinct returns" % (a.n, bad, len(rets)))
print("vendor instructions executed: %d / %d" % (len(COV), FNL // 4))
bad += len(COV) != FNL // 4
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
