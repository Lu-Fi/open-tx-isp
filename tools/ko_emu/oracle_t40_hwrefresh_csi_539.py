#!/usr/bin/env python3
"""oracle_t40_hwrefresh_csi_539.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 2000] [--seed 1] [--prev OLD_NOINL_O]

openimp #539: two stock functions of tx-isp-t40.ko b311092b against ours (a -fno-inline build of
driver/t40/tx_isp_t40_recovered.c, tests/t40_recovered_o.sh --noinline) in Unicorn.

tisp_hardware_reg_refresh (0x202fc, 0x224 bytes): system_reg_read (TOP words 0x40 / 0x44 per case), the three
*_real_write_lut and the three *_get_wlut_times callees are trapped on both sides and logged with their arguments;
a getter stores the per case count into the slot it is given; every
callee entry also logs the six pending flags as it sees them (the clears before the getters overwrite them).  The six pending flags are element 0 / 1 of the stock
{lsc,gamma,clm}_wlut_flag arrays; ours names them *_wlut_flag_storage[0] and *_wlut_flag_b1.  Compared: flags, *pending, return value,
call log (slots by name).  Ours runs with isr_wlut_trace = 0 here.
With --prev (the object of the tree before the rewrite) the same cases also run old-ours against ours with random
isr_wlut_trace and trace counters (only in objects built with TX_ISP_T40_BRINGUP_PARAMS, else the trace is
compiled out): flags, counters, *pending, return value, call log must be equal.

csi_core_ops_init (0x856c, 0x15c bytes): the spin lock helpers and isp_printf are trapped and logged.  Inputs: the
subdev block (1024 bytes, pointers to two register blocks at +232 / +236, open count +636, interface count +640), the
request words.  Compared: subdev block, register blocks, low return word, call log.

Coverage: every stock instruction of both functions must execute.  Exit 0 = all equal + full cover.  Nothing of the
vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0)

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--prev")
a = ap.parse_args()

HW, CSI = ("tisp_hardware_reg_refresh", 0x202fc, 0x224), ("csi_core_ops_init", 0x856c, 0x15c)
DOM = ("lsc", "gamma", "clm")
TRACE = 56 * 4


def setup(path, ours):
    e = KoEmu(path, hle={}, max_insns=200000)
    e.log = []; e.case = None
    def slots():
        if ours: return {d + str(b): e.addr(d + "_wlut_flag" + ("_b1" if b else "_storage")) for d in DOM for b in (0, 1)}
        return {d + str(b): e.addr(d + "_wlut_flag") + 4 * b for d in DOM for b in (0, 1)}
    e.slot = slots(); e.slotname = {v: k for k, v in e.slot.items()}
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    snap = lambda: tuple(e.read(e.slot[d + str(b)], 4) for d in DOM for b in (0, 1))   # the six flags as the callee sees them
    def reg_read(e):
        r = A(0); e.log.append(("rd", r)); return e.case["top"].get(r, 0xdeadbeef)
    def writer(d):
        def f(e): e.log.append(("write", d, A(0), snap())); return e.case["wret"]
        return f
    def getter(d):
        def f(e):
            b, p = A(0), A(1); e.log.append(("times", d, b, e.slotname.get(p, p), snap()))
            e.write(p, struct.pack("<I", e.case["times"][d][b & 1])); return e.case["wret"]
        return f
    def lock(e):
        e.log.append(("lock", A(0) - e.sd)); e.write(A(1), struct.pack("<I", 0x1357)); return 0
    def unlock(e):
        e.log.append(("unlock", A(0) - e.sd, A(1))); return 0
    def printf(e):
        e.log.append(("printf", A(0), A(3))); return 0
    hooks = {"system_reg_read": reg_read, "__private_spin_lock_irqsave": lock, "private_spin_unlock_irqrestore": unlock, "isp_printf": printf}
    for d in DOM:
        hooks["tisp_%s_real_write_lut" % d] = writer(d); hooks["tisp_%s_get_wlut_times" % d] = getter(d)
    at = {}
    for name, fn in hooks.items():
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        elif name in e.stubs: e.hle[name] = fn
        else: sys.exit("%s: no symbol %s" % (path, name))
    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    e.out = e.alloc(16); e.sd = e.alloc(1024); e.r0 = e.alloc(64); e.r1 = e.alloc(64); e.req = e.alloc(16)
    e.ours = ours; e.has_trace = "regtrace_isr_wlut_trace" in e.symaddr and "regtrace_wlut_trace_regs" in e.symaddr
    return e


st, ou = setup(a.stock, False), setup(a.ours, True)
pv = setup(a.prev, True) if a.prev else None
covered = set()
for fn, fa, fsz in (HW, CSI):
    b = st.addr(fn)
    st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=b, end=b + fsz - 1)
rnd = random.Random(a.seed)
R8, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(32))
FL = lambda: rnd.choice([0, 0, 1, 1, 2, R32()])


def gen_hw():
    return {"top": {64: rnd.choice([0, 2, 1024, 0x10000, 0x10402, R32()]), 68: rnd.choice([0, 2, 1024, 0x10000, 0x10402, R32()])},
            "flags": {d + str(b): FL() for d in DOM for b in (0, 1)},
            "times": {d: [rnd.choice([0, 0, 0, 1, R8()]), rnd.choice([0, 0, 0, 1, R8()])] for d in DOM},
            "wret": R32(), "out": R32(), "trace": rnd.choice([0, 1, 1, R32()]),
            "regs": struct.pack("<56I", *(R32() for _ in range(56)))}


def run_hw(e, c, trace):
    e.case = c; e.log = []
    for k, v in c["flags"].items(): e.write(e.slot[k], struct.pack("<I", v))
    e.write(e.out, struct.pack("<I", c["out"]))
    if e.ours and e.has_trace:
        e.write(e.addr("regtrace_isr_wlut_trace"), struct.pack("<I", c["trace"] if trace else 0))
        e.write(e.addr("regtrace_wlut_trace_regs"), c["regs"])
    r = e.call(HW[0], e.out)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    res = [r.v0, e.read(e.out, 4), tuple(e.read(e.slot[d + str(b)], 4) for d in DOM for b in (0, 1)), list(e.log)]
    if trace and e.has_trace: res.append(e.read(e.addr("regtrace_wlut_trace_regs"), TRACE))
    return res


def gen_csi(k):
    sd = bytearray(R8() for _ in range(1024))
    struct.pack_into("<I", sd, 636, rnd.choice([0, 1, 1, 2, R32()])); struct.pack_into("<I", sd, 640, rnd.choice([1, 1, 2, 2, 0, 3, R32()]))
    return {"sd": bytes(sd), "r0": bytes(R8() for _ in range(64)), "r1": bytes(R8() for _ in range(64)),
            "req": (rnd.choice([0, 0, 1, R32()]), rnd.randrange(0, 8)), "bad": rnd.choice([0, 0xfffff001, 0xffffffff]) if k % 16 == 0 else None}


def run_csi(e, c):
    e.log = []
    sd = bytearray(c["sd"]); struct.pack_into("<II", sd, 232, e.r0, e.r1)
    e.write(e.sd, bytes(sd)); e.write(e.r0, c["r0"]); e.write(e.r1, c["r1"]); e.write(e.req, struct.pack("<II", *c["req"]))
    r = e.call(CSI[0], e.sd if c["bad"] is None else c["bad"], e.req)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    got = bytearray(e.read(e.sd, 1024)); struct.pack_into("<II", got, 232, 0, 0)
    return [r.v0, bytes(got), e.read(e.r0, 64), e.read(e.r1, 64), list(e.log)]


bad = {"hw": 0, "hw-prev": 0, "csi": 0}
def cmp(tag, k, x, y):
    if x == y: return
    bad[tag] += 1
    if bad[tag] <= 4:
        d = [i for i in range(min(len(x), len(y))) if x[i] != y[i]]
        print("MISMATCH %s case %d: fields %s: %s / %s" % (tag, k, d, [str(x[i])[:160] for i in d[:2]], [str(y[i])[:160] for i in d[:2]]))
for k in range(a.n):
    c = gen_hw()
    rs = run_hw(st, c, False)
    if rs[0] == "STOP": sys.exit("stock stopped: %s" % (rs,))
    cmp("hw", k, rs, run_hw(ou, c, False))
    if pv: cmp("hw-prev", k, run_hw(pv, c, True), run_hw(ou, c, True))
    c = gen_csi(k)
    rs = run_csi(st, c)
    if rs[0] == "STOP": sys.exit("stock csi stopped: %s" % (rs,))
    cmp("csi", k, rs, run_csi(ou, c))
want = set(); miss = []
for fn, fa, fsz in (HW, CSI):
    b = st.addr(fn); want |= set(range(b, b + fsz, 4))
    miss += ["%#x" % (m - b + fa) for m in sorted(set(range(b, b + fsz, 4)) - covered)]
print("oracle_t40_hwrefresh_csi_539: %d cases, mismatches hw %d%s csi %d, stock coverage %d/%d insns%s" % (
    a.n, bad["hw"], (" hw-prev %d" % bad["hw-prev"]) if pv else "", bad["csi"], len(covered & want), len(want),
    "" if not miss else " missing " + ",".join(miss[:16])))
sys.exit(1 if any(bad.values()) or miss else 0)
