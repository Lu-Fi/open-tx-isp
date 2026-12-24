#!/usr/bin/env python3
"""oracle_t41_ioctl_mask_2149.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1500] [--seed 21492]

tx_isp_core_ioctl_mask in the tuning control path (openimp #2149): vendor isp_core_tunning_default_ioctl.isra.80
(tx-isp-t41.ko 0xc64c: copy the 16-byte envelope, id = word 2; (id & 0xf7ffffff) < 0xc0 and bit (id & 0xf) of
mask[(id & 0xf7ffffff) >> 4] -> isp_printf(0, "ioctl off, cmd=0x%08x\\n", id), return 0) against our
isp_core_tunning_unlocked_ioctl(filp, 0xc0105435, arg) with tuning state 3, in Unicorn.
Per case: random mask (12 ushort in each side's .bss), random id (mostly < 0xc0, with / without bit 27), random
envelope.  Masked: both return 0, one isp_printf(0, that format, id), no other call.  Not masked: no isp_printf;
vendor reaches its set / get call (0xc718 / 0xc730), ours goes on (a kernel call or its own answer).
Coverage: every vendor instruction of 0xc64c..0xc730 except the copy-failure tail and the set call's return.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0

VFN = "isp_core_tunning_default_ioctl.isra.80"; OFN = "isp_core_tunning_unlocked_ioctl"
M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000
FILE, PRIV, CORE, TUN, ARG = 0, 0x200, 0x400, 0x800, 0x1000
FMT = b"ioctl off, cmd=0x%08x\n"
COVER = set(); VLEN = 0xe8          # vendor insns 0xc64c..0xc730 (+0xe4 = the get call's delay slot)


class Side:
    def __init__(self, path, vendor):
        self.vendor = vendor; self.log = []
        hle = {"private_copy_from_user": self.cfu, "isp_printf": self.pf}
        self.e = e = KoEmu(path, hle=hle, max_insns=400_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:                                    # defined in the module: catch it at its entry
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.va = e.symaddr[VFN if vendor else OFN]
        self.mask = e.symaddr["tx_isp_core_ioctl_mask" if vendor else "t41_core_ioctl_mask"]
        self.seen = set()
        if vendor: e.uc.hook_add(UC_HOOK_CODE, self.code, None, self.va, self.va + VLEN)
    def cfu(self, e):
        d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
        e.write(d, e.read(s, n)); self.log.append(("cfu", n)); return 0
    def pf(self, e):
        a0, a1, a2 = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
        self.log.append(("printf", a0, e.read(a1, len(FMT) + 1), a2)); return 0
    def code(self, uc, ad, sz, ud):
        self.seen.add(ad - self.va)
        if ad - self.va in (0xcc, 0xe4): self.log.append(("onward",)); uc.emu_stop()   # set / get call: not compared
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(self.mask, c["mask"]); self.log = []; self.seen.clear()
        r = e.call(self.va, KVA + TUN, KVA + ARG) if self.vendor else e.call(self.va, KVA + FILE, 0xc0105435, KVA + ARG)
        if self.vendor: COVER.update(self.seen)
        pf = [x for x in self.log if x[0] == "printf"]
        masked = r.stop is None and e.get_reg(UC_MIPS_REG_V0) == 0 and len(pf) == 1 and pf[0][1] == 0 and \
            pf[0][2] == FMT + b"\0" and pf[0][3] == c["id"] and e.read(KVA, KSZ) == c["mem"]
        if self.vendor: onward = not pf and ("onward",) in self.log
        else: onward = not pf and not (r.stop or "").startswith("unmapped")   # a kernel call or its own answer
        return masked, onward, r.stop


def gen(rnd):
    mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(FILE + 0x88, KVA + PRIV); w(PRIV + 0x100, KVA + CORE); w(CORE + 0x230, KVA + TUN); w(TUN + 0x94, 3)
    w(CORE + 468, 0)
    p = rnd.choice([0.0, 0.1, 0.5, 0.9, 1.0])
    mask = b"".join(struct.pack("<H", sum((rnd.random() < p) << b for b in range(16))) for _ in range(12))
    k = rnd.random()
    if k < 0.75: i = rnd.randrange(0xc0) | (0x08000000 if rnd.random() < 0.8 else 0)
    elif k < 0.85: i = rnd.randrange(0xc0, 0x200) | (0x08000000 if rnd.random() < 0.5 else 0)
    else: i = rnd.getrandbits(32)
    if rnd.random() < 0.1: i |= rnd.choice([0x80000000, 0x10000000, 0x00100000])
    w(ARG + 4, rnd.choice([0, 1, rnd.getrandbits(32)])); w(ARG + 8, i)
    return {"mem": bytes(mem), "mask": mask, "id": i}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=21492); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = nm = 0
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if ro[2] is not None and ro[2].startswith("unmapped"): O = Side(a.ours, False)   # #1825: fresh CPU state
        if rv[2] is not None and rv[2].startswith("unmapped"): V = Side(a.vendor, True)
        nm += rv[0]
        if not ((rv[0] and ro[0]) or (rv[1] and ro[1])):
            bad += 1
            if bad <= a.show: print("case %d id %#x: vendor masked=%s onward=%s (%s) ours masked=%s onward=%s (%s)" % (
                n, c["id"], rv[0], rv[1], rv[2], ro[0], ro[1], ro[2]))
    left = sorted(set(range(0, VLEN, 4)) - COVER - {0xd0, 0xd4, 0xd8})   # after the set call: not run here
    print("oracle_t41_ioctl_mask_2149: %d cases (%d masked), %d mismatches; vendor insns never run: %s" % (
        a.n, nm, bad, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
