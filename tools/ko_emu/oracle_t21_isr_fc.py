#!/usr/bin/env python3
"""oracle_t21_isr_fc.py VENDOR_T21_KO OUR_T21_O [--n 6000] [--seed 1967] [--only isr|fc] [--verbose]

T21 driver review 2026-12-24 (openimp #1967, #1968): two functions of the vendor tx-isp-t21.ko against ours
(OUR_T21_O = tx_isp_t21_recovered.c built with the Kbuild flags plus -fno-inline ...) in Unicorn.

isr  ispcore_interrupt_service_routine (vendor 0x42c1c): random status / mask / FIFO words, pending day-night,
     mirror, flip and CSC flags, first_into, 0..4 statistics callbacks.  Equal must be: the call log (frame events
     with their four words, the 0x1730 CSC word, tuning event, mirror / flip / top_sel, callbacks in order), the
     register block, the runtime block, first_into and the CSC flag after the call, and the return value.
     the eight error counters and the FIFO status words (#1985; counters preset at random, vic_frame_id too).
     Ours only, left out of the compare: the wake of the IRQ thread on status bit 16 (return 2 where the vendor
     returns 1); the pointer checks
     of ours are not exercised (pads and tables are always present).  The vendor writes 0x1730 itself; ours goes
     through t21_csc_isr_mode (CSC_ATTR clip), logged as the same word.
fc   frame_channel_unlocked_ioctl (vendor 0x18378), only the commands 0x404c56c4 (get format), 0x800456c5 and
     0xc04c56d6 (live crop / scaler): user pointer good / NULL / kernel-range, copies that fail, pad handler results
     0 / -515 / errors.  Equal: return value, call log (handler arguments, bytes copied to the user), the channel.
     The get-format handler always fills the record (the vendor hands it an uninitialised stack block, ours zeroes).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=6000); ap.add_argument("--seed", type=int, default=1967)
ap.add_argument("--only", choices=("isr", "fc")); ap.add_argument("--verbose", action="store_true")
a = ap.parse_args()
LOG = []; W = {}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), bytes(b))
def reg(e, *rs): return [e.get_reg(r) for r in rs]
def rb(rr, n): return bytes(rr.getrandbits(8) for _ in range(n))
CBS = ("tiziano_ae_init", "tiziano_awb_init", "tiziano_defog_init", "tiziano_adr_init")   # stand-ins: any code address
EVF = "tiziano_clm_init"
def nm(x): return W["names"].get(x, x)
def t_event(e):
    pad, ev, data = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)
    if W["fn"] == "isr":
        LOG.append(("event", nm(pad), ev, bytes(e.read(data + 8, 16)))); return 0
    n = 4 if ev == 0x3000008 else 0x4c
    LOG.append(("event", nm(pad), ev, b"" if ev == 0x3000001 else bytes(e.read(data, n))))
    if ev != 0x3000008: e.write(data, rb(W["rets"], 0x4c))
    return W["rets"].choice((0, 0, 0, 0xfffffdfd, 0xffffffea, 0xffffffff))
def t_regw(e): LOG.append(("regw",) + tuple(reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1))); return 0
def t_csc(e): LOG.append(("regw", 0x1730, 0xff008080 if e.get_reg(UC_MIPS_REG_A0) else 0xff00ff00)); return 0
def t_arg0(name):
    def f(e): LOG.append((name, e.get_reg(UC_MIPS_REG_A0))); return 0
    return f
def t_name(name, rets=None):
    def f(e): LOG.append((name,)); return W["rets"].choice(rets) if rets else 0
    return f
def t_tev(e): LOG.append(("tuning_event", nm(e.get_reg(UC_MIPS_REG_A0)), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))); return 0
def cfu(e):
    dst, src, n = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)
    fail = W["rets"].random() < 0.12; LOG.append(("cfu", src, n, fail))
    if not fail: e.write(dst, W["user"][:n])
    return n if fail else 0
def ctu(e):
    dst, src, n = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)
    fail = W["rets"].random() < 0.12; LOG.append(("ctu", dst, n, fail, bytes(e.read(src, n)))); return n if fail else 0
TR = {"tx_isp_send_event_to_remote": t_event, "tisp_mirror_enable": t_arg0("mirror"), "tisp_flip_enable": t_arg0("flip"),
      "tisp_top_sel": t_name("top_sel"), EVF: t_tev, "private_copy_from_user": cfu, "private_copy_to_user": ctu}
for i, c in enumerate(CBS): TR[c] = t_name("cb%d" % i, (1, 1, 1, 0, 2))
def side(path, ours):
    e = KoEmu(path, hle={})
    for n_ in list(e.stubs): e.hle.setdefault(n_, lambda e: 0)
    tr = dict(TR); tr["t21_csc_isr_mode" if ours else "system_reg_write"] = t_csc if ours else t_regw
    if ours: tr["t21_text_check"] = lambda e: 0; tr["t21_free_watch_check"] = lambda e: 0
    for name, f in tr.items():
        if name in e.stubs: e.hle[name] = f
        elif name in e.symaddr: e.stubname[e.symaddr[name]] = name; e.hle[name] = f
        else: sys.exit("%s: cannot trap %s" % (path, name))
    return e
A = side(a.a, False); B = side(a.b, True)
CNT = ("isp_err", "isp_err1", "isp_err21", "isp_err22", "isp_err23", "isp_overflow", "isp_overflow_fstfId", "isp_breakfrm")
def cnt(e): return [e.symaddr[c] for c in CNT] + [e.symaddr["fifostatus"] + 4 * i for i in range(3)]
FLAG = {A: "csc_switch", B: "csc_day_pending"}
def isr(e, seed):
    rr = random.Random(seed); e.heap_reset()
    ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
    regs = e.alloc(0x2800, rb(rr, 0x2800))
    k = rr.random()
    st = (rr.choice((1, 2, 4, 3, 5, 7, 0x10000, 0x10001, 0x200, 0x100, 0x301, 0x8, 0x1001, 0)) if k < 0.7 else rr.getrandbits(32) if k < 0.9 else rr.getrandbits(20))
    e.write(regs + 0x84, P([st])); e.write(regs + 0x14, P([rr.choice((1, 1, 0, 3))]))
    for c in range(3):
        if rr.random() < 0.7: e.write(regs + 0x247c + c * 0x100, P([rr.getrandbits(32) & ~1]))
    pads = [e.alloc(0x20, rb(rr, 0x20)) for _ in range(3)]
    chans = e.alloc(0x1e0, rb(rr, 0x1e0))
    for c in range(3): e.write(chans + 0x54 + c * 0xa0, P([pads[c]]))
    tun = e.alloc(0x40d0, rb(rr, 0x40d0)); e.write(tun + 0x40a4, P([rr.choice((0, 1, 1, 2))])); e.write(tun + 0x40cc, P([e.symaddr[EVF]]))
    run = e.alloc(0x1a0, rb(rr, 0x1a0)); e.write(run + 0x14c, P([chans]))
    e.write(run + 0x164, P([rr.choice((0, 1, 5)), rr.choice((0, 1, 1, 2)), rr.choice((0, 1, 5)), rr.choice((0, 1, 1, 2)), rr.choice((0, 1, 1, 2))]))
    e.write(run + 0x19c, P([tun]))
    core = e.alloc(0x1a0, rb(rr, 0x1a0)); e.write(core + 0xb8, P([regs])); e.write(core + 0xd4, P([run]))
    e.write(e.symaddr["first_into"], P([rr.choice((0, 1))])); e.write(e.symaddr[FLAG[e]], P([rr.choice((0, 1))]))
    cb = [0] * 32
    for i in range(len(CBS)):
        if rr.random() < 0.6: cb[rr.choice((0, 1, 2, 9, 12, 16, 19, 20, 31, rr.randrange(32)))] = e.symaddr[CBS[i]]
    e.write(e.symaddr["irq_func_cb"], P(cb))
    for x in cnt(e): e.write(x, P([rr.choice((0, 0, rr.getrandbits(32)))]))
    e.write(e.symaddr["vic_frame_id"], P([rr.getrandbits(32)]))
    W["names"] = {pads[0]: "pad0", pads[1]: "pad1", pads[2]: "pad2", tun: "tun"}; W["rets"] = random.Random(seed ^ 0x5a5a); LOG[:] = []
    e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)
    r = e.call("ispcore_interrupt_service_routine", core)
    W["st"] = st
    return (r.stop, r.v0, list(LOG), bytes(e.read(regs, 0x2800)), bytes(e.read(run, 0x1a0)), U(e.read(e.symaddr["first_into"], 4)), U(e.read(e.symaddr[FLAG[e]], 4)), tuple(U(e.read(x, 4))[0] for x in cnt(e)))
FCC = (0x404c56c4, 0x800456c5, 0xc04c56d6)
def fc(e, seed):
    rr = random.Random(seed); e.heap_reset()
    ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
    pad = e.alloc(0x20, rb(rr, 0x20)); ch = e.alloc(0x2bc, rb(rr, 0x2bc)); e.write(ch + 0x290, P([pad]))
    fil = e.alloc(0x100, rb(rr, 0x100)); e.write(fil + 0x70, P([ch]))
    usr = e.alloc(0x60, rb(rr, 0x60))
    cmd = rr.choice(FCC); arg = usr if rr.random() < 0.85 else rr.choice((0, 0xfffff001, 0xffffffff))
    w = list(U(rb(rr, 0x4c)))
    if rr.random() < 0.9: w[0] = 1
    if rr.random() < 0.9: w[4] = rr.choice((0, 4))
    if rr.random() < 0.9: w[7] = 8
    W["user"] = P(w); W["names"] = {pad: "pad"}; W["rets"] = random.Random(seed ^ 0x5a5a); LOG[:] = []
    e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)
    r = e.call("frame_channel_unlocked_ioctl", fil, cmd, arg)
    W["st"] = cmd
    return (r.stop, r.v0, [tuple("usr" if x == usr and i else x for i, x in enumerate(c)) for c in LOG], bytes(e.read(ch, 0x2bc)))
rc = 0; rnd = random.Random(a.seed)
for fn, run, sym, need in (("isr", isr, "ispcore_interrupt_service_routine", {"event", "regw", "tuning_event", "mirror", "flip", "top_sel", "cb0", "cb3"}),
                           ("fc", fc, "frame_channel_unlocked_ioctl", {"event", "cfu", "ctu"})):
    if a.only and a.only != fn: continue
    W["fn"] = fn; bad = 0; seen = set(); rets = set()
    for k in range(a.n):
        seed = rnd.getrandbits(32); ra = run(A, seed); st = W["st"]
        rb_ = run(B, seed)
        if fn == "isr" and (st & 0x10000) and ra[1] == 1 and rb_[1] == 2: rb_ = (rb_[0], 1) + rb_[2:]   # ours wakes the IRQ thread
        if fn == "isr" and st == 0 and ra[1] == 1: ra = (ra[0], 0) + ra[2:]   # no source: ours must say IRQ_NONE (openimp #2795, docs/BEYOND_VENDOR.md)
        seen |= {c[0] for c in ra[2]}; rets.add((st if fn == "fc" else 0, ra[1]))
        if ra[0] is not None or ra != rb_:
            bad += 1
            if bad <= 3 or a.verbose:
                what = [n_ for n_, x, y in zip(("stop", "v0", "calls", "block1", "block2", "first_into", "csc flag", "counters"), ra, rb_) if x != y]
                print("%s case %d (status/cmd %#x): differs in %s; stop %s/%s v0 %#x/%#x calls %s / %s" % (fn, k, st, what, ra[0], rb_[0], ra[1], rb_[1], str(ra[2])[:260], str(rb_[2])[:260]))
    if not need <= seen: print("oracle_t21_isr_fc %s: callees not reached: %s" % (sym, sorted(need - seen))); rc = 2
    if fn == "fc" and not {(c, 0) for c in FCC} | {(0x800456c5, 0xffffffea), (0xc04c56d6, 0xffffffea), (0x404c56c4, 0xfffffff4)} <= rets:
        print("oracle_t21_isr_fc %s: results not reached" % sym); rc = 2
    print("oracle_t21_isr_fc %s: %d mismatches in %d cases" % (sym, bad, a.n))
    if bad: rc = rc or 1
sys.exit(rc)
