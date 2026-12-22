#!/usr/bin/env python3
"""oracle_t40_sensor_ioctl_1712.py VENDOR_T40_KO OUR_T40_O [--n 1000] [--seed 1712]

openimp #1712 / #539: T40 subdev_sensor_ops_ioctl (VIN sensor ioctl, vendor tx-isp-t40.ko 0x7840) vs ours in Unicorn.
All 28 jump-table events 0x2000000..0x200001b plus out-of-range commands (forwarded to the active sensor): register
(i2c / SBUS / unknown cbus, adapter and client failures, ident failure, notify result), release (list walk by name,
active sensor, cbus 1/2/other), get/set/enum input, s/g_register, 0x200000c / 0x2000013 / default forwards, 0x2000017
copy, frame sync start (0x200001b).  Callees are trapped and logged (stub tables for the sensor / notify callbacks).
Compared: stop / return value, call log, all objects (VIN, argument, sensors, list entries).  Exit 0 = all equal.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0)

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=1712)
a = ap.parse_args(); rnd = random.Random(a.seed)
FN = "subdev_sensor_ops_ioctl"; P = lambda *w: struct.pack("<%dI" % len(w), *[x & 0xffffffff for x in w])
AREA = 0x8000; NSTUB = 12


def load(path):
    e = KoEmu(path, max_insns=400_000); e.log = []; e.script = {}
    def rd(x): return struct.unpack("<I", e.read(x, 4))[0]
    e.rd = rd
    def rel(x): return x - e.base if e.base <= x < e.base + AREA else x
    def regs(): return [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
    def trap(name, fn):
        ads = sorted({ad for n, ad in e.syms if n == name and ad is not None})
        if ads:
            for ad in ads:
                def h(uc, addr, size, ud, fn=fn):
                    uc.reg_write(UC_MIPS_REG_V0, fn(*regs()) & 0xffffffff); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
                e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
        else:
            e.hle[name] = lambda em, fn=fn: (lambda v: (em.set_reg(UC_MIPS_REG_V0, v & 0xffffffff), v)[1])(fn(*regs()))
    def sc(name, dflt=0): return e.script.get(name, dflt)
    trap("isp_printf", lambda a0, a1, a2, a3: e.log.append(("printf", a0, a3)) or 0x33)
    for n in ("private_mutex_lock", "private_mutex_unlock", "private_i2c_put_adapter", "private_i2c_unregister_device",
              "tx_isp_subdev_deinit"):
        trap(n, lambda a0, a1, a2, a3, n=n: e.log.append((n, rel(a0))) or 0)
    trap("private_i2c_get_adapter", lambda a0, a1, a2, a3: e.log.append(("get_adapter", a0)) or sc("adapter"))
    trap("isp_i2c_new_subdev_board", lambda a0, a1, a2, a3: e.log.append(("new_board", rel(a0), e.read(a1, 44), a2)) or sc("sub"))
    trap("subdev_sensor_ops_enum_input", lambda a0, a1, a2, a3: e.log.append(("enum", rel(a0), rel(a1))) or sc("enum"))
    trap("subdev_sensor_ops_set_input", lambda a0, a1, a2, a3: e.log.append(("set_input", rel(a0), rel(a1))) or sc("set"))
    trap("private_jzgpio_set_func", lambda a0, a1, a2, a3: e.log.append(("gpio", a0, a1, a2)) or sc("gpio"))
    e.ctx = e.uc.context_save()
    e.base = e.alloc(AREA)
    e.stub = e.alloc(16 * NSTUB, P(*([0x03e00008, 0] * (NSTUB * 2))))
    for i in range(NSTUB):
        ad = e.stub + 16 * i
        def h(uc, addr, size, ud, i=i):
            a0, a1, a2, a3 = regs()
            e.log.append(("cb", i, rel(a0), a1 if i != 1 else rel(a1), rd(a2) if i == 0 else rel(a2)))
            uc.reg_write(UC_MIPS_REG_V0, e.script.get("cb%d" % i, 0) & 0xffffffff); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
    return e


V = load(a.vendor); O = load(a.ours); bad = 0   # cb0 = notify (chan_flag value logged)
from elftools.elf.elffile import ELFFile
with open(a.vendor, "rb") as fh:
    VSZ = next(x["st_size"] for x in ELFFile(fh).get_section_by_name(".symtab").iter_symbols() if x.name == FN)
COV = set(); VA = V.addr(FN)
def cov(e): e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=VA, end=VA + VSZ - 1)
cov(V)
EM = [V, O]

CMDS = [0x2000000 + i for i in range(28)]
pick = rnd.choice
for k in range(a.n):
    r = random.Random(k * 7919 + a.seed)
    cmd = {1: 0x2000001, 2: 0x200001b, 3: 0x2000000}.get(k % 10) if k % 10 in (1, 2, 3) and k % 20 < 10 else None
    cmd = cmd if cmd is not None else pick(CMDS + [0x2000000, 0x2000000, 0x2000000, 0x2000001, 0x2000001, 0x2000001, 0x200001b, 0x200001b,
                       0x2000011, 0x2000012, 0x200000c, 0x2000013, 0x200001c, 0x2000020, 0x1000002, 0])
    # layout (offsets in the object area): sd 0, arg 0x400, sensors 0x800 + 0x400 * i (i < 3), ops tables 0x2000,
    # register subdev 0x2800, client 0x2c00, list entries 0x3000 + 0x400 * j (j < 3), attr blocks 0x4800 + 0x40 * i
    blob = bytearray(r.randbytes(AREA))
    def w(off, *v): blob[off:off + 4 * len(v)] = P(*v)
    nsen = r.choice((0, 1, 2, 3)); sd_null = r.random() < 0.02; arg_null = r.random() < 0.02
    ent = []
    for which in ("V", "O"):
        pass
    mode = {}
    res = []
    for side in (0, 1):
        e = EM[side]; b = e.base; bb = bytearray(blob)
        def W(off, *v): bb[off:off + 4 * len(v)] = P(*v)
        rr = random.Random(k)   # same choices for both
        # ops tables: core ops at 0x2000 (+0 ident, +16 g_reg, +28 s_reg), sensor ops at 0x2100 (+8 ioctl)
        for t, base_off in (("core", 0x2000), ("sens", 0x2100)):
            for off in range(0, 32, 4): W(base_off + off, 0)
        W(0x2000, e.stub + 16 * 1 if rr.random() < 0.8 else 0); W(0x2010, e.stub + 16 * 2 if rr.random() < 0.85 else 0)
        W(0x201c, e.stub + 16 * 3 if rr.random() < 0.85 else 0); W(0x2108, e.stub + 16 * 4 if rr.random() < 0.85 else 0)
        W(0x2200, 0x0, 0x0, 0x0, 0x0)   # ops variant without tables
        W(0x2200, b + 0x2000 if rr.random() < 0.85 else 0, 0, 0, b + 0x2100 if rr.random() < 0.85 else 0)
        for i in range(3):   # sensor subdevs: +252 ops, +280 index, +772 attr, +812 enable
            so = 0x800 + 0x400 * i
            W(so + 252, b + 0x2200 if rr.random() < 0.9 else b + 0x2300); W(0x2300, 0, 0, 0, 0)
            W(so + 772, b + 0x4800 + 0x40 * i); W(0x4800 + 0x40 * i + 316, rr.choice((1, 1, 0, 2)))
            W(0x4800 + 0x40 * i, b + 0x4a00 + 0x10 * i)
            W(so + 812, rr.choice((1, 1, 0)))
        # VIN: active sensors sd + 284 + 4 * vinum (vinum 0..2), open state sd + 312 + 4 * id, list at 276
        for v in range(3):
            W(284 + 4 * v, (b + 0x800 + 0x400 * v) if v < nsen and rr.random() < 0.9 else rr.choice((0, 0, 0xfffffff4)) if v >= nsen else 0)
        for i in range(4): W(312 + 4 * i, rr.choice((0, 0, 1, 2)))
        W(128, e.stub if rr.random() < 0.85 else 0); W(328, rr.choice((1, 2, 3, 0)))
        # sensor list: 0..3 entries (node at entry + 288, name at entry + 296, cbus entry + 328, client entry + 268)
        nl = rr.choice((0, 1, 2, 3)); nodes = [b + 0x3000 + 0x400 * j + 288 for j in range(nl)]
        chain = [b + 276] + nodes + [b + 276]
        for j in range(len(chain) - 1):
            W(chain[j] - b, chain[j + 1]); W(chain[j + 1] - b + 4, chain[j])
        names = [b"gc2053\0", b"sc830ai\0", b"os04c10\0", b"x\0"]
        for j in range(nl):
            eo = 0x3000 + 0x400 * j
            bb[eo + 296:eo + 296 + 8] = names[j].ljust(8, b"\0")
            W(eo + 328, rr.choice((1, 1, 2, 0))); W(eo + 268, b + 0x2c00)
        if nl and rr.random() < 0.4:   # the active sensor of the vin in the argument is a list entry
            W(284 + 4 * rr.choice((0, 1)), b + 0x3000)
        # argument block: +0 vinum / name, +4 vin, +32 cbus / sensor id, +36 i2c type, +56 addr, +60 adapter, +84 id
        ao = 0x400
        if cmd in (0x2000001,) and rr.random() < 0.7 and nl:
            bb[ao:ao + 8] = names[rr.randrange(nl)].ljust(8, b"\0")
        else:
            W(ao, rr.choice((0, 1, 2, 0, 1, rr.getrandbits(3))))
        if cmd != 0x2000001:
            W(ao + 4, rr.choice((0, 1, 2, 0, 1)))
        W(ao + 32, rr.choice((1, 1, 1, 2, 0, 3)) if cmd in (0x2000000, 0x2000001) else rr.choice((0, 1, 2, 0)))
        bb[ao + 36:ao + 56] = b"sensor-i2c\0".ljust(20, b"\0"); W(ao + 56, rr.getrandbits(16)); W(ao + 60, rr.choice((0, 1, 2)))
        bb[ao + 84:ao + 86] = struct.pack("<H", rr.choice((0, 1, 2, 3, 0, 1)))
        # register subdev (+272 sensor, +252 ops, +268 client, +124), client (+24 adapter)
        W(0x2800 + 272, b + 0x800 + 0x400 * rr.choice((0, 1, 2))); W(0x2800 + 252, b + 0x2200)
        W(0x2800 + 268, b + 0x2c00); W(0x2c00 + 24, rr.choice((0, 0x5000)))
        grp = k % 10   # forced groups for the rare vendor paths
        if grp == 1 and cmd == 0x2000001 and nl:      # release: name of a list entry
            j = rr.randrange(nl); bb[ao:ao + 8] = names[j].ljust(8, b"\0")
            vid = rr.choice((0, 1, 2)); bb[ao + 84:ao + 86] = struct.pack("<H", vid); W(312 + 4 * vid, 0)
            if rr.random() < 0.5:   # the named entry is the active sensor of that vin (or of another one)
                W(284 + 4 * rr.choice((vid, vid, 0, 1)), b + 0x3000 + 0x400 * j)
        if grp == 2 and cmd == 0x200001b:             # frame sync: vin matches sd + 328, attr 316 = 1
            vn = rr.choice((0, 1)); W(ao, vn); W(328, vn + 1)
            for v in range(3):
                W(284 + 4 * v, b + 0x800 + 0x400 * v if rr.random() < 0.8 else 0)
                W(0x4800 + 0x40 * v + 316, rr.choice((1, 1, 1, 0))); W(0x800 + 0x400 * v + 812, rr.choice((1, 1, 0)))
            W(284 + 4 * vn, b + 0x800 + 0x400 * vn); W(0x4800 + 0x40 * vn + 316, 1)
        if grp == 3 and cmd == 0x2000000:             # register over i2c with an adapter
            W(ao + 32, 1); bb[ao + 84:ao + 86] = struct.pack("<H", 0); W(312, 0)
        e.write(b, bb)
        e.script = {"adapter": rr.choice((0x7000, 0x7000, 0)), "sub": rr.choice((b + 0x2800,) * 4 + (0, 0xfffffff0)),
                    "enum": rr.choice((0, -515, -22)), "set": rr.choice((0, -515, -22)), "gpio": rr.choice((0, -515, -5)),
                    "cb0": rr.choice((0, 0, -1)), "cb1": rr.choice((0, 0, -19)), "cb2": rr.choice((0, -515, 3)),
                    "cb3": rr.choice((0, -515, -5)), "cb4": rr.choice((0, -515, -22, 7))}
        del e.log[:]
        sd = 0 if sd_null else b; arg = 0 if arg_null else b + 0x400
        rv = e.call(FN, sd, cmd, arg)
        res.append((rv.stop is None, rv.v0 & 0xffffffff if rv.stop is None else None, tuple(e.log), e.read(b, 0x5000)))
        if rv.stop:   # a stop inside a branch delay slot leaves Unicorn's pending branch: the next call would start
            e.uc.context_restore(e.ctx)   # in it (2026-12-22, false mismatches); restore the clean CPU state
    if res[0] != res[1]:
        bad += 1
        if bad <= 4:
            print("case %d cmd %#x: ok %s/%s v0 %s / %s" % (k, cmd, res[0][0], res[1][0], res[0][1], res[1][1]))
            print("  vendor %s\n  ours   %s\n  mem %s" % (res[0][2], res[1][2], res[0][3] == res[1][3]))
            if res[0][3] != res[1][3]:
                d = [i for i in range(0, 0x5000, 4) if res[0][3][i:i + 4] != res[1][3][i:i + 4]][:6]
                print("  differing words at", [hex(x) for x in d])
if os.environ.get("COVDUMP"): print("uncovered", sorted(hex(x - VA) for x in set(range(VA, VA + VSZ, 4)) - COV))
print("oracle_t40_sensor_ioctl_1712: %d cases, %d mismatches, vendor coverage %d/%d instructions" % (a.n, bad, len(COV), VSZ // 4))
sys.exit(1 if bad else 0)
