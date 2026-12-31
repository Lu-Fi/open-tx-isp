#!/usr/bin/env python3
"""oracle_t32_flip_bayer_2680.py t32|t33 VENDOR_KO|- HOSTBIN [--n 600]

Bayer order after a live sensor flip (openimp #2680): stock ispcore_core_ops_ioctl(sd, 0x1000009) (T32 0xbbe7c, T33
0x1036fc) in Unicorn against our release of the VIC hold (HOSTBIN, tests/t32_flip_bayer_2680_host.c, the driver bodies).
Compared per case (register value, media bus code, mbus_change): the register, the flag, the messages, the list starts.
VENDOR_KO = "-": ours against the model alone; with the module the vendor run must match the model too.
"""
import os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

KVA = 0x81000000; SD, CORE = KVA, KVA + 0x1000; ORDER = (1, 3, 2, 0)
LAY = {"t32": (280, 1196, 372), "t33": (276, 1192, 368)}          # sd: core pointer; core: number of inputs, mbus_change of input 0


class Vendor:
    def __init__(self, soc, path):
        self.soc = soc; self.reg = self.msgs = self.trigs = 0; a = lambda r: self.e.get_reg(r)
        def rd(*want):
            def f(e):
                if tuple(a(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[:len(want)]) != want: sys.exit("oracle: the vendor reads another register")
                return self.reg
            return f
        def wr(r, *want):
            def f(e):
                if tuple(a(x) for x in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[:len(want)]) != want: sys.exit("oracle: the vendor writes another register")
                self.reg = a(r); return 0
            return f
        def pr(e): self.msgs += 1; return 0
        def tr(e): self.trigs += a(UC_MIPS_REG_A1) == 33; return 0
        hle = {"isp_printf": pr}
        hle.update({"tisp_reg_read": rd(0, 0x78), "tisp_reg_write": wr(UC_MIPS_REG_A2, 0, 0x78)} if soc == "t32" else
                   {"tisp_reg_read_t33": rd(0, 33, 8), "tisp_reg_write_t33": wr(UC_MIPS_REG_A3, 0, 33, 8), "tisp_rcfg_module_cfg_trig": tr})
        self.e = e = KoEmu(path, hle=hle, max_insns=50_000); e._regions = lambda: []; e.uc.mem_map(KVA & 0x1fffffff, 0x4000)
        for n in hle: e.stubname[e.symaddr[n]] = n
        if soc == "t33": e.write(e.symaddr["ipcCfgMode"], b"\1"); e.write(e.symaddr["stIspInitPar"] + 904, struct.pack("<I", 1))   # list mode, as at run time
        else: e.write(e.symaddr["cfgMode"], b"\0")
    def run(self, reg, code, change):
        pc, cnt, chg = LAY[self.soc]; w = lambda x, v: self.e.write(x, struct.pack("<I", v)); self.reg = reg; self.msgs = self.trigs = 0
        w(SD + pc, CORE); w(CORE + cnt, 1); w(CORE + chg, change); w(CORE + chg - 40, code); r = self.e.call("ispcore_core_ops_ioctl", SD, 0x1000009, 0)
        if r.stop is not None: sys.exit("oracle: the vendor stopped: %s" % r.stop)
        return self.reg, struct.unpack("<I", self.e.read(CORE + chg, 4))[0], self.msgs, self.trigs, 0


def model(soc, reg, code, change):
    if change != 1: return reg, change, 0, 0, 0
    i = (code - 0x5200) & 0xffffffff
    return (reg, 0, 1, 0, 0) if i >= 20 else (reg & ~0xff | ORDER[i & 3], 0, 0, int(soc == "t33"), 0)


def main():
    soc, ko, host = sys.argv[1:4]; n = int(sys.argv[5]) if len(sys.argv) > 5 else 600; rnd = random.Random(2680); V = None if ko == "-" else Vendor(soc, ko)
    cases = [(rnd.getrandbits(32), 0x5200 + (k % 20 if k < 60 else rnd.choice((rnd.randrange(20), -1, 20, 0x100, -0x5200))), rnd.choice((1,) * 8 + (0, 2, 0x101, 0xffffffff))) for k in range(n)]
    out = subprocess.run([host], input="".join("%x %x %x\n" % c for c in cases), capture_output=True, text=True).stdout.splitlines(); bad = 0
    if len(out) != n: sys.exit("oracle: the host program gave %d of %d lines" % (len(out), n))
    for c, o in zip(cases, out):
        want = model(soc, *c); got = tuple(int(x, 16) for x in o.split())
        if V:
            v = V.run(*c)
            if v != want: sys.exit("oracle: case %s: the vendor run is not the model: %s / %s" % (c, v, want))
        if got != want:
            bad += 1
            if bad <= 3: print("%s: reg %#x code %#x change %#x: ours %s, want %s" % ((soc,) + c + (got, want)))
    print("oracle_t32_flip_bayer_2680: %s %d cases, vendor %s, %d mismatches" % (soc, n, "run" if V else "not run", bad)); sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
