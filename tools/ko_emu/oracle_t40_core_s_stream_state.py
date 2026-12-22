#!/usr/bin/env python3
"""oracle_t40_core_s_stream_state.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 539]

openimp #1661: T40 ispcore_video_s_stream on a core channel that is not initialised (state word
core[(vinum + 74) * 4] < 3, signed): the vendor (tx-isp-t40.ko 0x79d2c) prints "... not init" style line 2353,
unlocks and returns -1 (0x79de0 li s5,-1; 0x79de8 move v0,s5).  Vendor instructions against our object in Unicorn:
return value, call log (lock, printf line, unlock with the saved flags) and the core object must be equal.
Only this early-exit path is driven (states < 3 incl. negative ones); the streaming paths call subdev ops.
Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A3, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args(); rnd = random.Random(a.seed)
FN = "ispcore_video_s_stream"; CSZ = 0x400
P = lambda *w: struct.pack("<%dI" % len(w), *[x & 0xffffffff for x in w])


def load(path):
    hle = {"_raw_spin_lock_irqsave": lambda e: e.log.append(("lock", e.get_reg(UC_MIPS_REG_A0) - e.core)) or e.irq,
           "_raw_spin_unlock_irqrestore": lambda e: e.log.append(("unlock", e.get_reg(UC_MIPS_REG_A0) - e.core, e.get_reg(UC_MIPS_REG_A1))) or e.unl}
    e = KoEmu(path, hle=hle, max_insns=200_000); e.log = []
    if FN not in e.symaddr or "isp_printf" not in e.symaddr: sys.exit("%s: symbols missing" % path)
    def trap(name, fn):
        if name not in e.symaddr: return
        def h(uc, addr, size, ud):
            r = fn(uc.reg_read(UC_MIPS_REG_A0), uc.reg_read(UC_MIPS_REG_A1), uc.reg_read(UC_MIPS_REG_A3))
            uc.reg_write(UC_MIPS_REG_V0, r); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        ad = e.addr(name); e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
    def lock(a0, a1, a3): e.log.append(("lock", a0 - e.core)); e.write(a1, P(e.irq)); return 0
    def unlock(a0, a1, a3): e.log.append(("unlock", a0 - e.core, a1)); return e.unl
    trap("__private_spin_lock_irqsave", lock); trap("private_spin_unlock_irqrestore", unlock)
    trap("isp_printf", lambda a0, a1, a3: e.log.append(("printf", a0, a3)) or 0x55)
    trap("regtrace_fr_mark.isra.0", lambda a0, a1, a3: 0); trap("regtrace_fr_mark", lambda a0, a1, a3: 0)
    e.sd = e.alloc(0x200); e.core = e.alloc(CSZ); e.arg = e.alloc(16)
    return e


V = load(a.vendor); O = load(a.ours); bad = 0
for k in range(a.n):
    coreb = bytearray(rnd.randbytes(CSZ)); vinum = rnd.randrange(2); en = rnd.choice((0, 1, rnd.getrandbits(32)))
    state = rnd.choice((0, 1, 2, 2, 0xffffffff, 0x80000000, rnd.getrandbits(31) | 0x80000000))
    coreb[(vinum + 74) * 4:(vinum + 74) * 4 + 4] = P(state); irq = rnd.getrandbits(32); unl = rnd.getrandbits(32)
    res = []
    for e in (V, O):
        e.write(e.core, coreb); e.write(e.sd, bytes(0x200)); e.write(e.sd + 268, P(e.core)); e.write(e.arg, P(en, vinum))
        del e.log[:]; e.irq = irq; e.unl = unl
        r = e.call(FN, e.sd, e.arg)
        if r.stop: sys.exit("%s stopped: %s (state %#x)" % (e.f.name, r.stop, state))
        res.append((r.v0 & 0xffffffff, tuple(e.log), e.read(e.core, CSZ)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 4: print("case %d state %#x: v0 %#x / %#x calls %s / %s core %s" % (k, state, res[0][0], res[1][0], res[0][1], res[1][1], res[0][2] == res[1][2]))
print("oracle_t40_core_s_stream_state: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
