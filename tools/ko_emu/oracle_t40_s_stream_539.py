#!/usr/bin/env python3
"""oracle_t40_s_stream_539.py VENDOR_T40_KO OUR_T40_O [--n 800] [--seed 539]

openimp #539: T40 ispcore_video_s_stream (vendor tx-isp-t40.ko 0x79d2c) vs ours (readable rewrite), all paths:
not-initialised exit (#1661), stream on (state 3 -> 4), stream off (6 x 216-byte frame channels, streamoff when +124
is 4, state -> 3), the submodule s_stream walk sd+60..+120 (NULL slot / NULL video ops / NULL s_stream / scripted
results 0, -ENOIOCTLCMD, errors), the VIC frame registers of vin 0/1 under the sd+132 lock and the irq enable /
disable / tisp_ipc_triger decisions (+744, +748, +296, +300 of the core and of ispcore_sd's core, signed and
unsigned values).  Callees are trapped at their entry (all symbols of that name) and logged.  Compared: return
value, call log, core, VIC window, request and channel array.  Exit 0 = all equal.  Nothing of the vendor module
is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A3, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args(); rnd = random.Random(a.seed)
FN = "ispcore_video_s_stream"; CSZ = 0x400; NSUB = 16
P = lambda *w: struct.pack("<%dI" % len(w), *[x & 0xffffffff for x in w])


def load(path):
    e = KoEmu(path, max_insns=400_000); e.log = []
    for s in (FN, "isp_printf", "ispcore_sd"):
        if s not in e.symaddr: sys.exit("%s: symbol %s missing" % (path, s))
    def trap_at(ad, fn):
        def h(uc, addr, size, ud):
            r = fn(uc.reg_read(UC_MIPS_REG_A0), uc.reg_read(UC_MIPS_REG_A1), uc.reg_read(UC_MIPS_REG_A3), addr)
            uc.reg_write(UC_MIPS_REG_V0, r & 0xffffffff); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
    def trap(name, fn):
        ads = sorted({ad for n, ad in e.syms if n == name and ad is not None})
        for ad in ads: trap_at(ad, fn)
        return len(ads)
    def rel(x): return x - e.base if e.base <= x < e.base + 0x100000 else ("abs", x)
    def lock(a0, a1, a3, _): e.log.append(("lock", rel(a0))); e.write(a1, P(e.irq)); return 0
    def unlock(a0, a1, a3, _): e.log.append(("unlock", rel(a0), a1)); return e.unl
    trap("__private_spin_lock_irqsave", lock); trap("private_spin_unlock_irqrestore", unlock)
    trap("isp_printf", lambda a0, a1, a3, _: e.log.append(("printf", a0, a3)) or 0x55)
    trap("regtrace_fr_mark.isra.0", lambda *x: 0); trap("regtrace_fr_mark", lambda *x: 0)
    need = {"tx_isp_enable_irq": lambda a0, a1, a3, _: e.log.append(("en_irq", rel(a0), a1)) or 0x11,
            "tx_isp_disable_irq": lambda a0, a1, a3, _: e.log.append(("dis_irq", rel(a0), a1)) or 0x12,
            "tisp_ipc_triger": lambda a0, a1, a3, _: e.log.append(("ipc",)) or 0x13,
            "ispcore_frame_channel_streamoff": lambda a0, a1, a3, _: e.log.append(("streamoff", a0)) or 0x14}
    for n, f in need.items():
        if not trap(n, f): sys.exit("%s: callee %s missing" % (path, n))
    # objects (fixed addresses, rewritten per case); e.base = start of the object area for relative logging
    e.base = e.alloc(0x8000)
    e.sd = e.base; e.core = e.base + 0x400; e.isp = e.base + 0x800; e.req = e.base + 0xc00
    e.vic = e.base + 0xd00; e.chans = e.base + 0x1000; e.subs = e.base + 0x1800
    e.stub = e.alloc(16 * NSUB, P(*([0x03e00008, 0] * (NSUB * 2))))
    for i in range(NSUB):
        trap_at(e.stub + 16 * i, lambda a0, a1, a3, addr, i=i: e.log.append(("s_stream", i, rel(a0), rel(a1))) or e.script[i])
    return e


V = load(a.vendor); O = load(a.ours); bad = 0
from elftools.elf.elffile import ELFFile
with open(a.vendor, "rb") as fh:
    VSZ = next(x["st_size"] for x in ELFFile(fh).get_section_by_name(".symtab").iter_symbols() if x.name == FN)
COV = set(); VA = V.addr(FN)
V.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=VA, end=VA + VSZ - 1)
pick = lambda *xs: rnd.choice(xs)
for k in range(a.n):
    early = k % 10 == 0
    coreb = bytearray(rnd.randbytes(CSZ)); ispb = bytearray(rnd.randbytes(CSZ))
    vinum = pick(0, 1, 0, 1, 2, 3); en = pick(0, 1, 0, 1, rnd.getrandbits(32))
    for b in (coreb, ispb):
        for off in (296, 300, 304, 308):
            b[off:off + 4] = P(pick(3, 4, 4, 0, 2, 5, 0xffffffff, 0x80000000, rnd.getrandbits(32)) if not (early and b is coreb) else pick(0, 1, 2, 0xffffffff, 0x80000004))
        b[744:748] = P(pick(0, 1, 1, 2, 0xffffffff)); b[748:752] = P(pick(0, 0, 1, rnd.getrandbits(32)))
    if not early and rnd.random() < 0.5:   # make the selected channel valid (>= 3) most of the time
        coreb[(vinum + 74) * 4:(vinum + 74) * 4 + 4] = P(pick(3, 4))
    chans = bytearray(rnd.randbytes(6 * 216))
    for i in range(6): chans[i * 216 + 124:i * 216 + 128] = P(pick(4, 4, 3, 0, 5, 0xffffffff))
    subslots = []; script = []; subdesc = []
    for i in range(NSUB):
        kind = pick("null", "noops", "novideo", "nofn", "fn", "fn", "fn")
        subslots.append(kind); script.append(pick(0, 0, -515, -515, -22, -1, 1, rnd.getrandbits(32)))
    isp_present = rnd.random() < 0.85
    irq = rnd.getrandbits(32); unl = rnd.getrandbits(32)
    res = []
    for e in (V, O):
        e.write(e.base, bytes(0x2000)); e.write(e.subs, bytes(0x1000))
        sd = bytearray(random.Random(k).randbytes(0x200))
        sd[268:272] = P(e.core); sd[232:236] = P(e.vic - 0x40000)
        for i, kind in enumerate(subslots):
            sub = e.subs + 0x100 * i   # sub: +252 ops; ops at sub+0x10: +4 video; video at sub+0x20: [0] fn
            if kind == "null": sd[60 + 4 * i:64 + 4 * i] = P(0); continue
            sd[60 + 4 * i:64 + 4 * i] = P(sub)
            if kind == "noops": e.write(sub + 252, P(sub + 0x40)); e.write(sub + 0x44, P(0)); continue   # ops with video NULL
            e.write(sub + 252, P(sub + 0x10))
            if kind == "novideo": e.write(sub + 0x14, P(0)); continue
            e.write(sub + 0x14, P(sub + 0x20))
            e.write(sub + 0x20, P(0 if kind == "nofn" else e.stub + 16 * i))
        e.write(e.sd, sd); coreb[628:632] = P(e.chans)
        e.write(e.core, coreb); e.write(e.isp, ispb); e.write(e.chans, chans)
        e.write(e.vic, random.Random(k + 1).randbytes(0x100))
        ispsd = e.base + 0x1c00; e.write(ispsd + 268, P(e.isp if isp_present else 0))
        e.write(e.addr("ispcore_sd"), P(ispsd))
        e.write(e.req, P(en, vinum, 0x5a5a5a5a, 0xa5a5a5a5))
        del e.log[:]; e.irq = irq; e.unl = unl; e.script = script
        r = e.call(FN, e.sd, e.req)
        if r.stop: sys.exit("%s stopped: %s (case %d)" % (e.f.name if hasattr(e, "f") else "?", r.stop, k))
        res.append((r.v0 & 0xffffffff, tuple(e.log), e.read(e.core, CSZ), e.read(e.vic, 0x100), e.read(e.req, 16), e.read(e.chans, 6 * 216)))
    if res[0] != res[1]:
        bad += 1
        if bad <= 4:
            print("case %d en %#x vinum %d: v0 %#x / %#x" % (k, en, vinum, res[0][0], res[1][0]))
            print("  vendor %s\n  ours   %s\n  core %s vic %s req %s chans %s" % (res[0][1], res[1][1], res[0][2] == res[1][2], res[0][3] == res[1][3], res[0][4] == res[1][4], res[0][5] == res[1][5]))
print("oracle_t40_s_stream_539: %d cases, %d mismatches, vendor coverage %d/%d instructions" % (a.n, bad, len(COV), VSZ // 4))
sys.exit(1 if bad else 0)
