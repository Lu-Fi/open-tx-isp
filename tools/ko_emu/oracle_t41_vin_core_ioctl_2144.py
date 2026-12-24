#!/usr/bin/env python3
"""oracle_t41_vin_core_ioctl_2144.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 2000] [--seed 2144]

The VIN core ioctl of the vendor tx-isp-t41.ko (0x5480: the second static vic_core_ops_ioctl, the one of the VIN
unit, stored in vin_subdev_core_ops +0x20 = .data 0x1194) against our vin_core_ops_ioctl in Unicorn (openimp #2144).
State per case: the VIN object (active sensor slots +0x11c..+0x124), a sensor with ops (+0xfc) -> core ops ->
init (+4, a trapped address answering 0 / -ENOIOCTLCMD / -EINVAL / 5), the command (0x1000000 and the other
tx_isp_notify events 0x1000004 / 5 / 6 / 7 / 0xc / 0xd, random words) and the argument block.
Compared: return value, the init calls (sensor, argument pointer) and every byte of the data region.
Part 2 (ours): after regtrace_patch_relocated_data (it fills the ops tables at init) vin_subdev_core_ops +0x20 is
vin_core_ops_ioctl (stock .data 0x1194 -> 0x5480) and vic_core_ops +0x20 stays vic_core_ops_ioctl (0x1048 -> 0x2fa4).
Not generated (beyond vendor, docs/BEYOND_VENDOR.md): an index >= 3 (stock reads the word behind the three slots) and
a sensor whose ops word is NULL (stock loads through it).  Coverage: every vendor instruction.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000; VIN, SEN, OPS, CORE, ARG, INIT = 0, 0x400, 0x600, 0x700, 0x800, 0x1f00
CMDS = [0x1000000] * 6 + [0x1000004, 0x1000005, 0x1000006, 0x1000007, 0x100000c, 0x100000d, 0x1000001, 0]


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=20_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        if vendor:   # nm: vic_core_ops_ioctl 0x5480 (VIN unit), vin_s_stream 0x54f4 right behind it
            self.va = e.symaddr["vin_s_stream"] - (0x54f4 - 0x5480); self.size = 0x54f4 - 0x5480
        else:
            self.va = e.symaddr["vin_core_ops_ioctl"]
            self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == "vin_core_ops_ioctl"][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        e.uc.hook_add(UC_HOOK_CODE, self.init, None, KVA + INIT, KVA + INIT + 3)
    def init(self, uc, ad, sz, ud):
        e = self.e; self.log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, self.c["iret"]); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def run(self, c):
        e = self.e; self.c = c; self.log = []
        e.write(KVA, c["mem"]); r = e.call(self.va, KVA + VIN, c["cmd"], KVA + ARG)
        return r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, KSZ)


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    for i in range(3): w(VIN + 0x11c + 4 * i, ch([0, KVA + SEN, KVA + SEN]))
    w(SEN + 0xfc, KVA + OPS); w(OPS, ch([0, KVA + CORE, KVA + CORE, KVA + CORE])); w(CORE + 4, ch([0, KVA + INIT, KVA + INIT, KVA + INIT]))
    w(ARG + 4, ch([0, 1, 2])); w(ARG, rnd.getrandbits(32))
    mem[INIT:INIT + 4] = b"\x00\x00\x00\x00"
    cmd = ch(CMDS) if rnd.random() < 0.9 else rnd.getrandbits(32)
    return {"mem": bytes(mem), "cmd": cmd, "iret": ch([0, 0, -515 & M, -22 & M, 5])}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=2144); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if ro[0] is not None: O = Side(a.ours, False)                   # ko_emu keeps CPU state after a fault (#1825)
        if rv != ro:
            bad += 1
            if bad <= a.show: print("case %d cmd %#x: vendor %s ours %s" % (n, c["cmd"], rv[:3], ro[:3]))
    e = O.e; e.call("regtrace_patch_relocated_data")               # stops at its first kernel call, the tables come first
    rd = lambda sym, off: struct.unpack("<I", e.read(e.symaddr[sym] + off, 4))[0]
    tab = rd("vin_subdev_core_ops", 0x20) == e.symaddr["vin_core_ops_ioctl"] and rd("vic_core_ops", 0x20) == e.symaddr["vic_core_ops_ioctl"]
    if not tab: bad += 1; print("ops tables: vin_subdev_core_ops+0x20 %#x (want vin_core_ops_ioctl %#x), vic_core_ops+0x20 %#x (want %#x)" % (
        rd("vin_subdev_core_ops", 0x20), e.symaddr["vin_core_ops_ioctl"], rd("vic_core_ops", 0x20), e.symaddr["vic_core_ops_ioctl"]))
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_vin_core_ioctl_2144: %d cases + ops tables, %d mismatches; vendor insns run %d/%d; never run: %s" % (
        a.n, bad, len(V.seen), V.size // 4, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
