#!/usr/bin/env python3
"""oracle_t40_irqstatus_sec_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 1000] [--seed 539]

openimp #539: vendor ispcore_irqstatusSec_func vs ours (readable rewrite) in Unicorn, twin of
oracle_t40_irqstatus_539.py.  system_reg_write and private_do_gettimeofday are patched to 'jr ra; li v0,0' and
recorded (the time stamp target relative to tv_frame_end); queue_work_on is an HLE stub (work item relative to
sec_fd_work).  The vendor calls tuning->ops[+128](tuning, event, &{?, 1}): that word points to a recording stub page
(event, word 1 of the block); ours calls regtrace_t40_tuning_event_call_ch(tuning, event, ch), patched and recorded
the same way.  Compared: call sequence, frame_vb_measure byte 1, csc_switch word 1, core word +724, return value and
whether the run stopped (NULL tuning with a pending CSC latch / request faults on both sides).
OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; EVSTUB = 0x05000000
RET = struct.pack("<II", 0x03e00008, 0x24020000)            # jr ra; li v0,0

def hook(e, ad, fn):
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: fn(), begin=ad, end=ad)

def setup(path, vendor):
    e = KoEmu(path)
    tv = e.addr("tv_frame_end" if vendor else "t40_tv_frame_end"); fd = e.addr("sec_fd_work")
    e.hle["queue_work_on"] = lambda em: (LOG.append(("queue_work_on", em.get_reg(UC_MIPS_REG_A0),
                                                     em.get_reg(UC_MIPS_REG_A2) - fd)), 0x55)[1]
    e.uc.mem_map(EVSTUB, 0x1000); e.write(EVSTUB, RET)
    hook(e, EVSTUB, lambda: LOG.append(("event", e.get_reg(UC_MIPS_REG_A1),
                                        struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_A2) + 4, 4))[0])))
    ad = e.addr("system_reg_write"); e.write(ad, RET)
    hook(e, ad, lambda: LOG.append(("reg", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))))
    ad = e.addr("private_do_gettimeofday"); e.write(ad, RET)
    hook(e, ad, lambda: LOG.append(("gtod", e.get_reg(UC_MIPS_REG_A0) - tv)))
    if not vendor:
        ad = e.addr("regtrace_t40_tuning_event_call_ch"); e.write(ad, RET)
        hook(e, ad, lambda: LOG.append(("event", e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))))
    return e, e.addr("frame_vb_measure"), e.addr("csc_switch" if vendor else "csc_switch_storage") + 4

V = setup(a.vendor, True); O = setup(a.ours, False)
F = V[0].addr("ispcore_irqstatusSec_func"); FN = 0x79c14 - 0x79a84; COV = set()   # stock 0x79a84..0x79c10
V[0].uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FN - 1)
rnd = random.Random(a.seed); bad = 0; seen = set()
for k in range(a.n):
    vb = rnd.choice((0, 1, 2, 2, 3, rnd.getrandbits(8)))
    sw = rnd.choice((0, 1, 1, 2, rnd.getrandbits(32)))
    req = rnd.choice((0, 1, 1, 2, 3, 4, 0xffffffff, rnd.getrandbits(32)))
    has_t = k % 10 != 0
    dn = rnd.choice((0, 1, 2, rnd.getrandbits(32)))
    core = bytearray(rnd.getrandbits(8) for _ in range(1024)); struct.pack_into("<I", core, 724, req)
    tun = bytearray(rnd.getrandbits(8) for _ in range(256))
    struct.pack_into("<I", tun, 64, dn); struct.pack_into("<I", tun, 128, EVSTUB)
    out = []
    for e, vba, csc in (V, O):
        e.heap_reset(); pt = e.alloc(256, bytes(tun)) if has_t else 0
        c = bytearray(core); struct.pack_into("<I", c, 992, pt); pc = e.alloc(1024, bytes(c))
        e.write(vba, bytes([0, vb, 0, 0])); e.write(csc, struct.pack("<I", sw)); LOG.clear()
        r = e.call("ispcore_irqstatusSec_func", pc)
        ok = r.stop is None
        out.append((ok, list(LOG), e.read(vba + 1, 1)[0], struct.unpack("<I", e.read(csc, 4))[0],
                    struct.unpack("<I", e.read(pc + 724, 4))[0], r.v0 if ok else None))
    seen.add((vb == 2, sw == 1, min(req, 4), has_t, dn if dn < 2 else 2, out[0][0]))
    if out[0] != out[1]:
        bad += 1
        if bad <= 6:
            print("MISMATCH case %d vb %d sw %#x req %#x tuning %d dn %#x:\n  vendor %s\n  ours   %s" % (k, vb, sw, req, has_t, dn, out[0], out[1]))
print("oracle_t40_irqstatus_sec_539: %d cases, %d mismatches, %d state classes" % (a.n, bad, len(seen)))
print("vendor instructions executed: %d / %d" % (len(COV), FN // 4))
bad += len(COV) != FN // 4
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
