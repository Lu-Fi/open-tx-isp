#!/usr/bin/env python3
"""oracle_t40_vic_s_stream.py VENDOR_T40_KO OUR_T40_O [--n 1500] [--seed 539] [--mutate K]

openimp #539: T40 ispvic_frame_channel_s_stream (VIC MDMA channel stream on / off), the vendor instructions
(tx-isp-t40.ko 0x10f8) against our object (tx_isp_t40_recovered.o, Kbuild flags) in Unicorn.
State per case: subdev -> VIC object (random bytes; register base at +0xe8, nine channel slots at +0x32c, per-input
geometry at +0x114 + input*96, per-channel stream state at +0x7a8 + chn*36), channel objects (input +40, format
+44, route flag +24, output index +32), channel number, on / off.  tx_isp_vic_index_cal, the spin lock pair and
isp_printf are trapped on both sides and logged (name, arguments relative to the VIC object); our panic-trace
ring mark (regtrace_fr_mark) is skipped.
Compared: return value (v0), the call log (with the flags word given back to unlock), all VIC register windows, the VIC object and the
channel objects.  NULL / ERR_PTR subdev and VIC pointers are part of the set.
--mutate K perturbs OUR inputs (1 format, 2 on/off, 3 route flag, 4 output index, 5 window): the run must fail.
Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--mutate", type=int, default=0)
a = ap.parse_args(); rnd = random.Random(a.seed)
FN = "ispvic_frame_channel_s_stream"; NCH = 9; VSZ = 0x900; RSZ = 0x30000
P = lambda *w: struct.pack("<%dI" % len(w), *[x & 0xffffffff for x in w])


def load(path):
    # the vendor calls its __private_spin_lock_irqsave(lock, &flags) wrapper; our object has the wrapper inlined and
    # calls the kernel's _raw_spin_lock_irqsave(lock) -> flags.  Both are logged as ("lock", offset in the VIC object).
    hle = {"_raw_spin_lock_irqsave": lambda e: e.log.append(("lock", e.get_reg(UC_MIPS_REG_A0) - e.vic)) or e.irq,
           "_raw_spin_unlock_irqrestore": lambda e: e.log.append(("unlock", e.get_reg(UC_MIPS_REG_A0) - e.vic, e.get_reg(UC_MIPS_REG_A1))) or 0}
    e = KoEmu(path, hle=hle, max_insns=200_000); e.log = []; e.win = 0
    for n in (FN, "tx_isp_vic_index_cal", "isp_printf"):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    def trap(name, fn):
        if name not in e.symaddr: return
        def h(uc, addr, size, ud):
            r = fn(uc.reg_read(UC_MIPS_REG_A0), uc.reg_read(UC_MIPS_REG_A1))
            uc.reg_write(UC_MIPS_REG_V0, r); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        ad = e.addr(name); e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
    def cal(a0, a1): e.log.append(("cal", a0 - e.vic, a1)); return e.win
    def lock(a0, a1): e.log.append(("lock", a0 - e.vic)); e.write(a1, P(e.irq)); return 0
    def unlock(a0, a1): e.log.append(("unlock", a0 - e.vic, a1)); return 0
    def prn(a0, a1): e.log.append(("printf", a0)); return 0
    trap("tx_isp_vic_index_cal", cal); trap("__private_spin_lock_irqsave", lock)
    trap("private_spin_unlock_irqrestore", unlock); trap("isp_printf", prn)
    trap("regtrace_fr_mark.isra.0", lambda a0, a1: 0); trap("regtrace_fr_mark", lambda a0, a1: 0)   # our panic-trace ring mark
    e.sd = e.alloc(0x200); e.vic = e.alloc(VSZ); e.regs = e.alloc(RSZ); e.ch = [e.alloc(64) for _ in range(NCH)]
    return e


V = load(a.vendor); O = load(a.ours)
if (V.sd, V.vic, V.regs, V.ch) != (O.sd, O.vic, O.regs, O.ch): sys.exit("heap layouts differ")


def run(e, c):
    vicb = bytearray(c["vic"]); vicb[0xe8:0xec] = P(e.regs)
    for i, on in enumerate(c["slots"]): vicb[812 + 4 * i:816 + 4 * i] = P(e.ch[i] if on else 0)
    vicb[1988 + 36 * c["chn"]:1992 + 36 * c["chn"]] = P(c["cur"])
    e.write(e.vic, vicb); e.write(e.regs, c["regs"])
    for i in range(NCH):
        b = bytearray(c["chb"][i]); b[24:28] = P(c["route"][i]); b[32:36] = P(c["out"][i]); b[40:44] = P(c["input"][i]); b[44:48] = P(c["fmt"][i])
        e.write(e.ch[i], b)
    e.write(e.sd, bytes(0x200)); e.write(e.sd + 268, P(c["vicp"] if c["vicp"] is not None else e.vic))
    del e.log[:]; e.win = c["win"]; e.irq = c["irq"]
    r = e.call(FN, c["sdp"] if c["sdp"] is not None else e.sd, c["chn"], c["on"])
    if r.stop: sys.exit("%s stopped: %s (case %s)" % (e.f.name, r.stop, {k: v for k, v in c.items() if k not in ("vic", "regs", "chb")}))
    return (r.v0 & 0xffffffff, tuple(e.log), e.read(e.regs, RSZ), e.read(e.vic, VSZ), tuple(e.read(p, 64) for p in e.ch))


pick = rnd.choice; bad = 0; seen = set()
for k in range(a.n):
    c = {"vic": bytes(rnd.getrandbits(8) for _ in range(VSZ)), "regs": rnd.randbytes(0x400) * (RSZ // 0x400),
         "chb": [rnd.randbytes(64) for _ in range(NCH)], "slots": [rnd.random() < .6 for _ in range(NCH)],
         "route": [pick((0, 0, 1, rnd.getrandbits(32))) for _ in range(NCH)], "out": [rnd.randrange(4) for _ in range(NCH)],
         "input": [rnd.randrange(3) for _ in range(NCH)], "fmt": [pick((0, 1, 6, 7, 7, 0, 2, 5, 8, rnd.getrandbits(32))) for _ in range(NCH)],
         "chn": rnd.randrange(3), "on": pick((0, 1, 1, 1, 2, rnd.getrandbits(32))), "win": rnd.randrange(3), "irq": rnd.getrandbits(32),
         "sdp": None, "vicp": None}
    c["cur"] = pick((0, 1, c["on"], rnd.getrandbits(32))); c["slots"][c["chn"]] = True
    if k % 97 == 5: c["sdp"] = pick((0, 0xfffff001, 0xffffffea))
    if k % 89 == 7: c["vicp"] = pick((0, 0xfffff001, 0xffffffff))
    f = c["fmt"][c["chn"]]
    seen.add("bad" if c["sdp"] is not None or c["vicp"] is not None else "fmt?" if f not in (0, 1, 6, 7) else "same" if c["cur"] == c["on"]
             else "off" if not c["on"] else "on%d%d" % (f, bool(c["route"][c["chn"]])))
    x = run(V, c); m = dict(c); ch = c["chn"]
    if a.mutate == 1: m["fmt"] = list(c["fmt"]); m["fmt"][ch] = {0: 1, 1: 6, 6: 7, 7: 0}.get(f, 0)
    if a.mutate == 2: m["on"] = 0 if c["on"] else 1
    if a.mutate == 3: m["route"] = [0 if v else 1 for v in c["route"]]
    if a.mutate == 4: m["out"] = [(v + 1) & 3 for v in c["out"]]
    if a.mutate == 5: m["win"] = (c["win"] + 1) % 3
    y = run(O, m)
    if x != y:
        bad += 1
        if bad <= 4:
            what = [n for n, p, q in zip(("v0", "calls", "regs", "vic", "chan"), x, y) if p != q]
            d = [("%#x" % o, x[2][o:o + 4].hex(), y[2][o:o + 4].hex()) for o in range(0, RSZ, 4) if x[2][o:o + 4] != y[2][o:o + 4]][:5]
            print("case %d chn %d on %#x fmt %#x win %d: differ in %s; v0 %#x / %#x; calls %s / %s; regs %s" % (k, ch, c["on"], f, c["win"], what, x[0], y[0], x[1], y[1], d))
print("oracle_t40_vic_s_stream: %d cases, %d path classes of 12, %d mismatches" % (a.n, len(seen), bad))
sys.exit(1 if bad or len(seen) < 12 else 0)
