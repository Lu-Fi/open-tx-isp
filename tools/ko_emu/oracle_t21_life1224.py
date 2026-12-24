#!/usr/bin/env python3
"""oracle_t21_life1224.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 1969]

T21 driver review 2026-12-24, two beyond-vendor lifecycle guards (openimp #1969, #1976); vendor tx-isp-t21.ko and
ours (tx_isp_t21_recovered.c, Kbuild flags plus -fno-inline ...) in Unicorn.

irq   tx_isp_enable_irq / tx_isp_disable_irq (vendor 0x32cdc / 0x32d48) on one subdevice, random sequences of
      stream on / off calls; the line hooks are trapped and model the kernel's disable depth (1 after the request).
      Alternating sequences (on, off, on, ...): vendor == ours, call for call.
      Any sequence: ours calls a hook only on a change, so the depth is 0 after an "on" and 1 after an "off" and
      never below 0; the disable hook runs after the lock is released.  The vendor's depth is printed for the same
      sequences (it calls the hook every time: a doubled "off" leaves the next stream without interrupts).
      tx_isp_free_irq forgets the line: the next "on" enables again.
event tisp_event_exit on a queue that tisp_event_init never set up (zeroed tevent_info, the state after a failed
      first core init): ours returns without touching the queue, the vendor faults on the NULL list node (shown).
      After tisp_event_init both sides queue the exit event the same way (queue bytes relative to its address,
      one completion).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP
from unicorn.mips_const import UC_MIPS_REG_A0

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1969)
a = ap.parse_args()
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), bytes(b))
LOG = []; W = {"lock": 0, "depth": 1, "locked_disable": 0}
EN, DIS = "tiziano_ae_init", "tiziano_awb_init"       # stand-ins: any two code addresses serve as the line hooks
def t_en(e): W["depth"] -= 1; LOG.append(("enable", e.get_reg(UC_MIPS_REG_A0) - W["sd"])); return 0
def t_dis(e):
    W["depth"] += 1; W["locked_disable"] += W["lock"] != 0; LOG.append(("disable", e.get_reg(UC_MIPS_REG_A0) - W["sd"])); return 0
def t_lock(e): W["lock"] += 1; return 0
def t_unlock(e): W["lock"] -= 1; return 0
def t_irqsave(e): W["lock"] += 1; return 0
def t_complete(e): LOG.append(("complete", e.get_reg(UC_MIPS_REG_A0) - W.get("q", 0))); return 0
TR = {EN: t_en, DIS: t_dis, "__private_spin_lock_irqsave": t_lock, "private_spin_unlock_irqrestore": t_unlock,
      "private_free_irq": lambda e: 0, "private_complete": t_complete, "private_init_completion": lambda e: 0,
      "arch_local_irq_save": t_irqsave, "arch_local_irq_restore": t_unlock}
def side(path, names):
    e = KoEmu(path, hle={})
    for n_ in list(e.stubs): e.hle.setdefault(n_, lambda e: 0)
    for name, f in TR.items():
        if name in e.stubs: e.hle[name] = f
        elif name in e.symaddr: e.stubname[e.symaddr[name]] = name; e.hle[name] = f
    e.fn = {}
    for k, cands in names.items():
        e.fn[k] = next((c for c in cands if c in e.symaddr), None)
        if e.fn[k] is None: sys.exit("%s: no symbol %s" % (path, cands))
    return e
A = side(a.a, {"on": ["tx_isp_enable_irq@32cdc"], "off": ["tx_isp_disable_irq@32d48"], "free": ["tx_isp_free_irq"]})
B = side(a.b, {"on": ["tx_isp_enable_irq"], "off": ["tx_isp_disable_irq"], "free": ["tx_isp_free_irq"]})
def seq(e, ops):
    e.heap_reset(); ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
    sd = e.alloc(0x90, bytes(0x90)); e.write(sd + 0x80, P([37, e.symaddr[EN], e.symaddr[DIS]]))
    W.update(lock=0, depth=1, locked_disable=0, sd=sd); LOG[:] = []; dep = []; stop = None
    for op in ops:
        if op == "free":
            r = e.call(e.fn["free"], sd + 0x80); W["depth"] = 1
            e.write(sd + 0x80, P([37, e.symaddr[EN], e.symaddr[DIS]]))       # requested again: hooks back, line disabled
        else: r = e.call(e.fn[op], sd)
        stop = stop or r.stop; dep.append(W["depth"])
    log = list(LOG); lockdis = W["locked_disable"]
    e.call(e.fn["free"], sd + 0x80)                 # every case starts without a held line
    return stop, log, dep, lockdis, W["lock"]
rnd = random.Random(a.seed); bad = 0; vdead = 0; vneg = 0; nalt = 0; nfree = 0
for k in range(a.n):
    kind = rnd.random()
    if kind < 0.3:
        ops = [("on", "off")[i % 2] for i in range(rnd.randrange(1, 9))]; alt = True
    else:
        ops = [rnd.choice(("on", "off", "off", "on")) for _ in range(rnd.randrange(1, 10))]; alt = False
        if rnd.random() < 0.25: ops.insert(rnd.randrange(len(ops) + 1), "free"); nfree += 1
    sa, la, da, _, _ = seq(A, ops); n_a = len(la)
    sb, lb, db, lockdis, lock = seq(B, ops)
    want = []; d = 1
    for op in ops:
        if op == "free": d = 1
        else: d = 0 if op == "on" else 1
        want.append(d)
    ok = sb is None and db == want and lockdis == 0 and lock == 0
    if alt:
        nalt += 1; ok = ok and sa is None and la[:len(ops)] == lb[:len(ops)] and da == db
    else:
        vdead += any(o == "on" and x > 0 for o, x in zip(ops, da)); vneg += any(x < 0 for x in da)
    if not ok:
        bad += 1
        if bad <= 3: print("irq case %d %s: ours depth %s (want %s) disable under lock %d, stop %s/%s, vendor depth %s" % (k, ops, db, want, lockdis, sa, sb, da))
print("oracle_t21_life1224 irq: %d mismatches in %d cases (%d alternating vendor == ours, %d with free_irq; vendor: %d sequences stream on with the line off, %d unbalanced enables)" % (bad, a.n, nalt, nfree, vdead, vneg))
rc = 1 if bad else 0
if not (nalt and nfree and vdead and vneg): print("oracle_t21_life1224 irq: cases missing"); rc = 2
# event queue
def ev(e, init):
    q = e.symaddr["tevent_info"]; e.write(q, bytes(0x3e0)); W.update(lock=0, q=q); LOG[:] = []
    e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)
    if init:
        r = e.call("tisp_event_init")
        if r.stop is not None: return ("init " + str(r.stop),)
    r = e.call("tisp_event_exit")
    words = tuple(w - q if q <= w < q + 0x3e0 else w for w in U(e.read(q, 0x3e0)))
    return (r.stop, r.v0 if r.stop is None else None, list(LOG), words, W["lock"])
bad = 0
va, vb = ev(A, True), ev(B, True)
# the vendor queues its stack frame's stale words 4..11 as arguments, ours zeroes them: not compared
keep = [i for i, w in enumerate(va[3])] if len(va) > 3 else []
keep = [i for i in keep if va[3][i] != 0xa5a5a5a5]
if len(keep) > 0x3e0 // 4 - 8 or len(va) < 4: bad += 1; print("event initialised queue: vendor queue not as expected")
elif va[0] is not None or va[:3] != vb[:3] or [va[3][i] for i in keep] != [vb[3][i] for i in keep]: bad += 1; print("event initialised queue: vendor %s / ours %s" % (str(va[:3])[:200], str(vb[:3])[:200]))
za, zb = ev(A, False), ev(B, False)
if not (zb[0] is None and zb[1] == 0 and zb[2] == [] and not any(zb[3]) and zb[4] == 0): bad += 1; print("event zeroed queue: ours %s" % (str(zb[:3])[:200],))
if za[0] is None: bad += 1; print("event zeroed queue: the vendor did not fault (%s): the case shows nothing" % (str(za[:3])[:200],))
print("oracle_t21_life1224 event: %d mismatches in 2 cases (zeroed queue: vendor stops with '%s', ours returns %s)" % (bad, za[0], zb[1]))
sys.exit(rc or (1 if bad else 0))
