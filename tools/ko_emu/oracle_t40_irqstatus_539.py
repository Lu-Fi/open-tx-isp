#!/usr/bin/env python3
"""oracle_t40_irqstatus_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 3000] [--seed 539]

openimp #539: vendor ispcore_irqstatus_func vs ours (readable rewrite) in Unicorn.  system_reg_write,
tisp_hv_flip_enable (and ours regtrace_fr_mark, regtrace_t40_tuning_event_call) are patched to 'jr ra; li v0,0' and
recorded by code hooks; queue_work_on is an HLE stub.  The vendor calls tuning->ops[+128](tuning, event, &zero): that
word points to a recording stub page.  Compared: the call sequence (tuning events as (event)), csc_switch after the
call, the core words +704..+720 and whether the run stopped (NULL tuning with a pending CSC / day-night request
faults on both sides).  OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline (the static helpers stay calls).
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; EVSTUB = 0x05000000
RET = struct.pack("<II", 0x03e00008, 0x24020000)            # jr ra; li v0,0

def hook(e, ad, fn):
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: fn(), begin=ad, end=ad)

def setup(path, vendor):
    e = KoEmu(path)
    e.hle["queue_work_on"] = lambda em: (LOG.append(("queue_work_on", em.get_reg(UC_MIPS_REG_A0))), 0)[1]
    e.uc.mem_map(EVSTUB, 0x1000); e.write(EVSTUB, RET)
    hook(e, EVSTUB, lambda: LOG.append(("event", e.get_reg(UC_MIPS_REG_A1))))
    names = [("system_reg_write", True), ("tisp_hv_flip_enable", True)]
    if not vendor:
        names += [("regtrace_fr_mark", False), ("regtrace_t40_tuning_event_call", None)]
    for n, keep in names:
        ad = e.addr(n); e.write(ad, RET)
        if keep is None:
            hook(e, ad, lambda: LOG.append(("event", e.get_reg(UC_MIPS_REG_A1))))
        elif keep:
            hook(e, ad, lambda n=n: LOG.append((n, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))))
    if vendor:   # csc_switch from 'lui s1,hi' (+8) and 'lw v1,lo(s1)' (+12)
        f = e.addr("ispcore_irqstatus_func"); w2, w3 = struct.unpack("<II", e.read(f + 8, 8))
        assert w2 >> 16 == 0x3c11 and w3 >> 16 == 0x8e23, "unexpected vendor prologue"
        lo = w3 & 0xffff; csc = ((w2 & 0xffff) << 16) + (lo - 0x10000 if lo & 0x8000 else lo)
    else:
        csc = e.addr("csc_switch_storage")
    return e, csc

V, VC = setup(a.vendor, True); O, OC = setup(a.ours, False)
rnd = random.Random(a.seed); bad = 0
for k in range(a.n):
    sw = rnd.choice((0, 1, 1, 2))
    mode = rnd.choice((0, 1, 1, 2, 3, 4, 0xffffffff))
    has_t = k % 10 != 0
    dn = rnd.choice((0, 1, 2))
    words = [rnd.choice((0, 1, 2, rnd.getrandbits(32))) for _ in range(4)]   # 704, 708, 712, 716
    core = bytearray(rnd.getrandbits(8) for _ in range(1024))
    struct.pack_into("<4I", core, 704, *words); struct.pack_into("<I", core, 720, mode)
    tun = bytearray(rnd.getrandbits(8) for _ in range(256))
    struct.pack_into("<I", tun, 32, dn); struct.pack_into("<I", tun, 128, EVSTUB)
    out = []
    for e, csc in ((V, VC), (O, OC)):
        e.heap_reset(); pt = e.alloc(256, bytes(tun)) if has_t else 0
        c = bytearray(core); struct.pack_into("<I", c, 992, pt); pc = e.alloc(1024, bytes(c))
        e.write(csc, struct.pack("<I", sw)); LOG.clear()
        r = e.call("ispcore_irqstatus_func", pc)
        out.append((r.stop is None, list(LOG), struct.unpack("<I", e.read(csc, 4))[0], e.read(pc + 704, 20)))
    if out[0] != out[1]:
        bad += 1
        if bad <= 6:
            print("case %d sw %d mode %#x tuning %d dn %d words %s:\n  vendor %s\n  ours   %s" % (k, sw, mode, has_t, dn, words, out[0][:3], out[1][:3]))
print("oracle_t40_irqstatus_539: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
