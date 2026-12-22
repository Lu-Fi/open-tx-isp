#!/usr/bin/env python3
"""oracle_t23_sensor_ioctl_dispatch.py VENDOR_T23_KO OUR_T23_O [--show N]

openimp #539 / #1712 (T40: the lifted subdev_sensor_ops_ioctl lost its jump table): the event dispatch of the T23
subdev_sensor_ops_ioctl (vendor tx-isp-t23.ko 0x4a78, jump table of 19 entries) against ours (OUR_T23_O =
tx_isp_t23_core.o built with -fno-inline, so subdev_sensor_ops_set_input is a symbol) in Unicorn.
Every command 0x1fffffe..0x2000015 and a few far ones runs in every state variant:
  the VIN device closed (word 0xf4 = 1: REGISTER / RELEASE stop at their first check), arg present or NULL,
  no active sensor / an active sensor whose core and sensor ops are present or NULL, and the three handler results
  0, -515 (-ENOIOCTLCMD, mapped to 0) and 7.
enum_input, set_input, isp_printf and the sensor's core->g_register (ops word 0x18), core->g_chip_ident (0xc) and
sensor->ioctl (0x8) handlers are logged stand-ins.  enum_input is a function of the module that returns 0 or -22
only: its stand-in gives -22 instead of -515 (our compiler knows the range and drops the -515 test behind the call).  Compared: the call log (which handler, its arguments), v0 and
the argument buffer.  The REGISTER / RELEASE bodies behind the closed-device check are not part of this proof.
"""
import argparse, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_PC, UC_MIPS_REG_RA,
                                UC_MIPS_REG_V0)
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--show", type=int, default=8)
a = ap.parse_args()
V = KoEmu(a.vendor); O = KoEmu(a.ours)
VADDR, VSIZE, TABLE_END = 0x4a78, 0x4c0c - 0x4a78, 0x4be4     # dispatch + the cases outside REGISTER / RELEASE / get_input
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr["subdev_sensor_ops_ioctl"]}
if V.symaddr.get("subdev_sensor_ops_ioctl") != FN[id(V)]: sys.exit("vendor subdev_sensor_ops_ioctl not at %#x" % VADDR)
LOG = {id(V): [], id(O): []}; OBJ = {id(V): {}, id(O): {}}; RET = [0]
def norm(e, w):
    for n, (b, sz) in OBJ[id(e)].items():
        if b <= w < b + sz: return "%s+%x" % (n, w - b)
    return "%x" % w
def cstr(e, p):
    s = b""
    while len(s) < 120:
        c = e.read(p + len(s), 1)
        if c == b"\0": break
        s += c
    return s.decode("latin1").strip()
def hook(e, ad, fn, real=False):
    def h(uc, addr, sz, ud):
        g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]
        v = -22 if real and RET[0] == -515 else RET[0]
        LOG[id(e)].append(fn(e, g)); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
HND = {}
for e in (V, O):
    hook(e, e.symaddr["isp_printf"], lambda e, g: "printf(%x,%s,%s)" % (g[0], cstr(e, g[1]), norm(e, g[2])))
    hook(e, e.symaddr["subdev_sensor_ops_enum_input"], lambda e, g: "enum_input(%s,%s)" % (norm(e, g[0]), norm(e, g[1])), real=True)
    hook(e, e.symaddr["subdev_sensor_ops_set_input"], lambda e, g: "set_input(%s,%s)" % (norm(e, g[0]), norm(e, g[1])))
    code = e.alloc(64, struct.pack("<16I", *([0x03e00008, 0] * 8)))       # jr ra; nop: the sensor's handlers
    HND[id(e)] = code
    hook(e, code, lambda e, g: "g_register(%s,%s,%x)" % (norm(e, g[0]), norm(e, g[1]), g[2]))
    hook(e, code + 8, lambda e, g: "g_chip_ident(%s,%s,%x)" % (norm(e, g[0]), norm(e, g[1]), g[2]))
    hook(e, code + 16, lambda e, g: "sensor_ioctl(%s,%x,%s)" % (norm(e, g[0]), g[1], norm(e, g[2])))
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
CMDS = list(range(0x1fffffe, 0x2000016)) + [0, 0x2000100, 0x3000000, 0xffffffff, 0x805056c1]
bad = n = 0
for cmd in CMDS:
    for sens in range(5):       # 0: none; 1: all ops; 2: no core ops; 3: no sensor ops; 4: ops tables with NULL handlers
        for has_arg in (1, 0):
            for ret in (0, -515, 7):
                res = []
                for e in (V, O):
                    e.heap_ptr = HEAP0[id(e)]; LOG[id(e)] = []; RET[0] = ret
                    vin = e.alloc(0x200, bytes(0x200)); arg = e.alloc(0x80, bytes(range(0x80)))
                    sd = e.alloc(0x200, bytes(0x200)); ops = e.alloc(0x40, bytes(0x40)); core = e.alloc(0x40, bytes(0x40)); sops = e.alloc(0x40, bytes(0x40))
                    OBJ[id(e)] = {"vin": (vin, 0x200), "arg": (arg, 0x80), "sd": (sd, 0x200)}
                    h = HND[id(e)]
                    e.write(vin + 0xf4, struct.pack("<I", 1))
                    if sens:
                        e.write(vin + 0xe4, struct.pack("<I", sd)); e.write(sd + 0xc4, struct.pack("<I", ops)); e.write(sd + 0xdc, struct.pack("<I", 0x1234))
                        if sens != 2: e.write(ops, struct.pack("<I", core))
                        if sens != 3: e.write(ops + 12, struct.pack("<I", sops))
                        if sens != 4:
                            e.write(core + 0x18, struct.pack("<I", h)); e.write(core + 0xc, struct.pack("<I", h + 8)); e.write(sops + 8, struct.pack("<I", h + 16))
                    r = e.call(FN[id(e)], vin, cmd, arg if has_arg else 0)
                    res.append((r.stop, list(LOG[id(e)]), r.v0, e.read(arg, 0x80)))
                n += 1
                if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
                    bad += 1
                    if bad <= a.show:
                        print("cmd %#x sens %d arg %d ret %d: stop %s/%s v0 %x/%x log %s | %s%s" % (cmd, sens, has_arg, ret, res[0][0], res[1][0],
                              res[0][2], res[1][2], res[0][1], res[1][1], "" if res[0][3] == res[1][3] else " arg buffer differs"))
miss = sorted(x for x in set(range(FN[id(V)], FN[id(V)] + TABLE_END - VADDR, 4)) - SEEN)
print("oracle_t23_sensor_ioctl_dispatch: %d commands, %d cases, %d mismatches; vendor insns %#x..%#x never run: %s" % (
      len(CMDS), n, bad, VADDR, TABLE_END, " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss) or "-"))
sys.exit(1 if bad else 0)
