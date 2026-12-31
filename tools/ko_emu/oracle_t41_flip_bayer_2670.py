#!/usr/bin/env python3
"""oracle_t41_flip_bayer_2670.py VENDOR_T41_KO|- OUR_T41_NOINL_O [--n 1500] [--seed 2670]

Bayer order after a live sensor flip (openimp #2670): the core interrupt handler, stock tx-isp-t41.ko 0x744d4, against
ours in Unicorn, called with no status bit set.  Stock 0x7489c: with video.shvflip (core+396) and video.mbus_change
(core+356) both 1 it writes the order of video.mbus.code (core+316) into register 0x88 bits 0..4 and clears mbus_change.
Compared per case: accesses of 0x88, the number of error messages and the whole core object.
VENDOR = "-": ours against the model alone; with the vendor module the vendor run must match the model too.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V1

KVA = 0x81000000; KSZ = 0x60000; SD, CORE, REGS = KVA + 0x1000, KVA + 0x4000, KVA + 0x10000; CSZ = 0x400
FN = "ispcore_interrupt_service_routine"; ORDER = (1, 3, 2, 0)


class Side:
    def __init__(self, path):
        self.log = []; self.msgs = 0; self.r88 = 0
        hle = {"system_reg_read": self.rd, "system_reg_write": self.wr, "isp_printf": self.pr, "t41_heapwatch_mark": lambda e: 0}
        self.e = e = KoEmu(path, hle=hle, max_insns=50_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    def rd(self, e): r = e.get_reg(UC_MIPS_REG_A0); self.log.append(("r", r)); return self.r88 if r == 0x88 else 0, e.get_reg(UC_MIPS_REG_V1)   # stock keeps the code in v1
    def wr(self, e): self.log.append(("w", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return 0
    def pr(self, e): self.msgs += 1; return 0
    def run(self, core, r88):
        sd = bytearray(0x200); struct.pack_into("<I", sd, 232, REGS); struct.pack_into("<I", sd, 268, CORE)
        self.e.write(SD, sd); self.e.write(CORE, core); self.e.write(REGS + 0x40000, bytes(0x200))
        self.log = []; self.msgs = 0; self.r88 = r88; r = self.e.call(FN, SD)
        return r.stop, [x for x in self.log if x[1] == 0x88], self.msgs, self.e.read(CORE, CSZ)


def model(core, r88):
    code, change, shv = (struct.unpack_from("<I", core, o)[0] for o in (316, 356, 396)); out = bytearray(core); log = []; msgs = 0
    if shv == 1 and change == 1:
        log = [("r", 0x88)]; i = (code - 0x5200) & 0xffffffff
        if i < 20: log.append(("w", 0x88, r88 & ~0x1f | ORDER[i & 3]))
        else: msgs = 1
        struct.pack_into("<I", out, 356, 0)
    return None, log, msgs, bytes(out)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=2670)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); V = None if a.vendor == "-" else Side(a.vendor); bad = wrote = 0
    for n in range(a.n):
        core = bytearray(CSZ); r88 = rnd.getrandbits(32)
        for i in range(24): struct.pack_into("<I", core, 308 + 4 * i, rnd.getrandbits(32))
        code = 0x5200 + (n % 20 if n < 200 else rnd.choice([rnd.randrange(20), rnd.randrange(20), -1, 20, 0x100, -0x5200]))
        one = lambda: rnd.choice([1] * 12 + [0, 2, 0x101, 0xffffffff])
        struct.pack_into("<I", core, 316, code); struct.pack_into("<I", core, 356, one()); struct.pack_into("<I", core, 396, one())
        want = model(core, r88); wrote += len(want[1]) == 2
        if V:
            v = V.run(bytes(core), r88)
            if v != want: sys.exit("case %d: the vendor run is not the model: %s / %s" % (n, v[:3], want[:3]))
        r = O.run(bytes(core), r88)
        if r != want:
            bad += 1
            if bad <= 3: print("case %d code %#x: ours %s, want %s, core %s" % (n, code, r[:3], want[:3], "same" if r[3] == want[3] else "differs"))
    print("oracle_t41_flip_bayer_2670: %d cases (%d write), vendor %s, %d mismatches" % (a.n, wrote, "run" if V else "not run", bad))
    sys.exit(1 if bad or not wrote else 0)


if __name__ == "__main__":
    main()
