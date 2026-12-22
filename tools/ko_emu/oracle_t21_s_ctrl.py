#!/usr/bin/env python3
"""oracle_t21_s_ctrl.py VENDOR_T21_KO OUR_T21_O [--n 40] [--seed 539] [--only ID] [--verbose] [--old] [--garbage]

openimp #539: the vendor apical_isp_core_ops_s_ctrl (tx-isp-t21.ko) against our readable
L_apical_isp_core_ops_s_ctrl (OUR_T21_O = tx_isp_t21_recovered.c built with the Kbuild flags plus the no-inline /
no-IPA flags of tests/t21_g_ctrl_oracle.sh, so every callee is a call) in Unicorn: every control id of the stock
decision tree, its neighbours and some unknown ids, --n cases per id.  World: tuning state (word 0 = core device,
core + 0xd4 = its own address, core + 0x120 = sensor attributes, core + 0x7c = event handler or 0), control block,
user buffer, random with the interesting values (YUV code, equal old values, small enums) drawn often.  Every callee
is trapped and logged with its arguments (ours: the lifted L_<name> twins count as <name>): records the stock
passes by value are logged as words wherever they travel (registers + stack words; ours: registers + the frame the
lifted twin reads, or the record's address for tisp_s_af_attr); private_copy_from_user copies or fails;
private_kmalloc allocates or fails; the event handler may change the fps word.  Equal must be: return value, call
log, every heap byte.
Stack: the vendor side runs on a zeroed stack, ours on 0xa5.  The stock passes words it never wrote (exposure
record words 1-11 / 13 / 14, AF record words 0 / 1 and two bytes of word 5, white-balance words 3-6); ours passes
zeros there.  --garbage runs the vendor a second time on a 0xa5 stack and lists which logged words changed.
--old: OUR_T21_O still has the machine-lifted body (heap frame); its frame kmalloc / kfree are dropped from the log
and only the world part of the heap is compared; isp_printf calls are left out on both sides (openimp #1677).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ, STACK_TOP, BASE, STUB, pg
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP
from elftools.elf.elffile import ELFFile

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=40); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--verbose", action="store_true"); ap.add_argument("--only", type=lambda x: int(x, 0))
ap.add_argument("--old", action="store_true"); ap.add_argument("--garbage", action="store_true")
a = ap.parse_args()
KNOWN = [0x980900, 0x980901, 0x980902, 0x980914, 0x980915, 0x980918, 0x98091b, 0x98091f, 0x9a0914, 0x9a091a, 0x8000001,
         0x8000002, 0x8000004, 0x8000006, 0x8000008, 0x8000022, 0x8000023, 0x8000024, 0x8000025, 0x8000028, 0x8000029,
         0x800002a, 0x800002b, 0x800002c, 0x800002d, 0x800002e, 0x800002f, 0x8000042, 0x8000044, 0x8000060, 0x8000061,
         0x8000080, 0x8000081, 0x8000083, 0x8000085, 0x80000a0, 0x80000a1, 0x80000a2, 0x80000c0, 0x80000c2, 0x80000e0,
         0x80000e1, 0x80000e2, 0x80000e3, 0x8000120, 0x8000140, 0x8000161, 0x8000163, 0x8000169]
IDS = sorted(set(KNOWN) | {i + d for i in KNOWN for d in (-1, 1)} | {0, 0x7ffffff, 0x980000, 0x9a0000, 0x8000010, 0x8000038,
                                                                     0x8000050, 0x8000070, 0x8000090, 0x80000b0, 0x80000d0, 0x8000100,
                                                                     0x8000130, 0x8000150, 0x8000166, 0x18000025, 0xffffffff})
USERIDS = {0x8000004, 0x8000025, 0x800002e, 0x800002f, 0x8000042, 0x8000080, 0x80000e2}
if a.only is not None: IDS = [a.only]
LOG = []; W = {}
A0123 = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), b)
def norm(e, v):
    v &= 0xffffffff
    if STACK_TOP - 0x2000 <= v < STACK_TOP: return "stk"
    if W.get("frame") and W["frame"] <= v < W["frame"] + 1184: return "stk"          # --old: the lift's heap frame
    if HEAP <= v < HEAP + 0x100000: return ("heap", v - HEAP)
    if BASE <= v < e.end:
        try:
            s = e.read(v, 80); s = s[:s.index(b"\0")] if b"\0" in s else s
            if s and all(32 <= c < 127 or c in (9, 10) for c in s): return ("str", s)
        except Exception: pass
        return ("mod", e.where(v).split("+")[0])
    return v
def okrange(p, n): return (HEAP <= p and p + n <= HEAP + HEAP_SZ) or (STACK_TOP - 0x2000 <= p and p + n <= STACK_TOP)
def regs(e): return [e.get_reg(r) for r in A0123]
def stackwords(e, n):
    """n by-value words after the four register words: vendor at sp + 16, ours in the frame the lifted twin gets"""
    sp = e.get_reg(UC_MIPS_REG_SP)
    if W["ours"]: sp = U(e.read(sp + 16, 4))[0]
    return U(e.read(sp + 16, 4 * n)) if okrange(sp + 16, 4 * n) else ("badframe", sp)
def rec(name, nargs=1, mask=None):
    def f(e):
        args = regs(e)
        if name == "isp_printf":
            fmt = norm(e, args[1]); n = 2 + (fmt[1].count(b"%") if isinstance(fmt, tuple) and fmt[0] == "str" else 0)
            if n > 4: args += list(U(e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 4 * (n - 4))))
        else: n = nargs
        if mask is not None: args[0] &= mask
        LOG.append((name,) + tuple(norm(e, x) for x in args[:n]))
        return W["ret"](name)
    return f
def byvalue(name, words):
    def f(e):
        LOG.append((name,) + tuple(regs(e)) + tuple(stackwords(e, words - 4))); return W["ret"](name)
    return f
def af_attr(e):
    r = regs(e)
    if W["ours"]: LOG.append(("tisp_s_af_attr",) + (tuple(U(e.read(r[0], 24))) if okrange(r[0], 24) else ("badptr", r[0])))
    else: LOG.append(("tisp_s_af_attr",) + tuple(r) + tuple(U(e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 8))))
    return W["ret"]("tisp_s_af_attr")
def cfu(e):
    dst, src, n = (e.get_reg(r) for r in A0123[:3])
    fail = W["fail"] or not (okrange(src, n) and okrange(dst, n))
    data = b"" if fail else e.read(src, n)
    if not fail: e.write(dst, data)
    LOG.append(("cfu", norm(e, dst), norm(e, src), n, fail, data)); return n if fail else 0
def kmalloc(e):
    n, fl = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1); LOG.append(("kmalloc", n, fl))
    if a.old and W["ours"] and n == 1184: W["frame"] = e.alloc(n, b"\x5a" * n); return W["frame"]
    return 0 if W["nomem"] or not 0 < n < 0x10000 else e.alloc(n, bytes(W["rnd"].getrandbits(8) for _ in range(n)))
def kfree(e): LOG.append(("kfree", norm(e, e.get_reg(UC_MIPS_REG_A0)))); return 0
def memset(e):
    d, c, n = (e.get_reg(r) for r in A0123[:3]); e.write(d, bytes([c & 0xff]) * n); return d
def memcpy(e):
    d, s, n = (e.get_reg(r) for r in A0123[:3]); e.write(d, e.read(s, n)); return d
def fps_handler(e):
    dev, cmd, p = regs(e)[:3]; old = U(e.read(p, 4))[0]
    LOG.append(("fps_handler", norm(e, dev), cmd, norm(e, p), old))
    if W["rnd"].random() < 0.8: e.write(p, struct.pack("<I", W["rnd"].getrandbits(32)))
    return W["ret"]("fps_handler")
SPECIAL = {"private_copy_from_user": cfu, "private_kmalloc": kmalloc, "private_kfree": kfree, "memset": memset, "memcpy": memcpy,
           "tisp_s_af_attr": af_attr, "tisp_s_ae_attr": byvalue("tisp_s_ae_attr", 15), "tisp_s_ae_hist": byvalue("tisp_s_ae_hist", 267),
           "tisp_s_wb_attr": rec("tisp_s_wb_attr", 4), "tisp_s_ae_min": rec("tisp_s_ae_min", 2),
           "tisp_s_module_control": rec("tisp_s_module_control", 1, 0xffff)}   # the callee uses 16 bits; ours is int16_t
CALLEES = {n.replace(".", "_") for n in """tisp_set_brightness tisp_set_contrast tisp_set_saturation tisp_set_sharpness
 tisp_s_antiflick apical_isp_ae_s_roi.isra.45 tisp_s_max_again tisp_s_max_isp_dgain tisp_s_Hilightdepress
 apical_isp_gamma_s_attr.isra.44 apical_isp_ae_zone_weight_s_attr.isra.50 apical_isp_af_weight_s_attr.isra.54
 tisp_s_3dns_ratio tisp_s_drc_strength tisp_set_fps tisp_s_ev_start isp_printf""".split()}
COV = set()
def mods(path, fn, cover=False):
    e = KoEmu(path, hle=dict(SPECIAL)); hle = e.hle; nmap = len(e.stubs)
    for nm in list(e.stubs): hle.setdefault(nm, rec(nm))
    hle["isp_printf"] = rec("isp_printf")
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (path, fn))
    for name, addr in list(e.symaddr.items()):
        if "@" in name or addr == e.symaddr[fn]: continue
        n2 = name.replace(".", "_"); n2 = n2[2:] if n2.startswith("L_") else n2
        if (n2 in CALLEES or n2 in SPECIAL) and addr not in e.stubname:
            e.stubname[addr] = n2; hle[n2] = SPECIAL.get(n2) or rec(n2)
    h = STUB + 0x10 * (nmap + 1)                    # one more slot in the mapped stub page: the core device's event handler
    assert h + 0x10 <= STUB + pg(0x10 * (nmap + 2)) and h not in e.stubname
    e.stubname[h] = "fps_handler"; hle["fps_handler"] = fps_handler; e.fps_handler = h
    size = 0
    if cover:
        with open(path, "rb") as f:
            for s in ELFFile(f).get_section_by_name(".symtab").iter_symbols():
                if s.name == fn: size = s["st_size"]
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, sz, ud: COV.add(addr), begin=e.symaddr[fn], end=e.symaddr[fn] + size - 1)
    return e, fn, size
A = mods(a.a, "apical_isp_core_ops_s_ctrl", True); B = mods(a.b, "L_apical_isp_core_ops_s_ctrl")
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
def run(e, fn, ours, cid, seed, fill, k):
    rr = random.Random(seed); e.heap_reset()
    ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
    core = e.alloc(0x200, bytes(rr.getrandbits(8) for _ in range(0x200))); e.write(core + 0xd4, P([core]))
    sens = e.alloc(0x100, bytes(rr.getrandbits(8) for _ in range(0x100))); e.write(core + 0x120, P([sens]))
    tun = e.alloc(0x40d0, bytes(rr.getrandbits(8) for _ in range(0x40d0))); e.write(tun, P([core]))
    usr = e.alloc(0x800, bytes(rr.getrandbits(8) for _ in range(0x800)))
    if rr.random() < 0.3: e.write(core + 0xf4, P([0x2011]))
    if rr.random() < 0.3: e.write(sens + 0x80, b"\0\0")
    e.write(core + 0x7c, P([0 if rr.random() < 0.15 else e.fps_handler]))
    # user records: small enums where the stock tests them
    # user records: the enums and limits the stock tests, edges first (by case number)
    if cid == 0x8000004: e.write(usr, P([(9, 10, 11, 0, 5, 1, 2, 3, 4, 6, 7, 8)[k % 12]]))
    elif cid == 0x8000025 and rr.random() < 0.9: e.write(usr, P([rr.randrange(3), rr.randrange(3)]))
    elif cid == 0x8000042 and rr.random() < 0.9:
        e.write(usr + 18, bytes((k % 3, (2, 3, 4, 0)[k % 4]) + ((5, 5), (15, 15), (4, 10), (16, 10), (10, 4), (10, 16), (5, 15), (15, 5),
                                                                 (9, 9), (3, 3))[k % 10]))
    if cid in USERIDS and rr.random() < 0.85: val = usr
    else: val = rr.choice((usr, rr.randrange(5), rr.randrange(0x200), rr.getrandbits(32), 0, 0x7ffffff0, 0x80000000))
    if cid == 0x8000085: val = (0xff, 0x100, 0x101)[k // 3 % 3] if k % 3 == 0 else rr.randrange(0x100) if rr.random() < 0.9 else val
    if cid == 0x800002f and k % 5 == 3: val = k % 2
    if rr.random() < 0.3:                           # old value == new value
        for off in (0x164, 0x16c, 300): e.write(core + off, P([val]))
        e.write(tun + 4 * 0x1029, P([val]))
    ctl = e.alloc(16, P([cid, val, rr.getrandbits(32), rr.getrandbits(32)]))
    cs = e.alloc(64, bytes(64)); world = e.heap_ptr
    W["frame"] = 0; W["fail"] = rr.random() < 0.12; W["nomem"] = rr.random() < 0.15; W["ours"] = ours
    rets = random.Random(seed ^ 0x5a5a)
    first = [(0, 1, 0xffffffff, 0)[k % 4]]             # the first callee's return value goes round by case number
    W["ret"] = lambda name, rets=rets: first.pop() if first else rets.choice((0, 0, 0, 0, 1, 0xffffffff)); W["rnd"] = rets
    e.write(STACK_TOP - 0x2000, bytes([fill]) * 0x2000)
    LOG[:] = []
    try:
        r = e.call(fn, tun, ctl, 0, 0, stack_args=(cs,)) if ours else e.call(fn, tun, ctl); stop, v0 = r.stop, r.v0
    except Exception as ex:                         # a wild pointer inside a trap handler (mutants)
        stop, v0 = "exception %s" % ex, 0
    log = list(LOG); end = e.heap_ptr
    if a.old and ours:
        log = [c for c in log if c[:2] != ("kmalloc", 1184)]
        fr = [i for i, c in enumerate(log) if c[0] == "kfree"]
        if fr: del log[fr[-1]]
        end = world
    if a.old: log = [c for c in log if c[0] != "isp_printf"]              # openimp #1677: the lift dropped them all
    e.write(core + 0x7c, P([0]))                    # the handler slot differs per module image
    return stop, v0, log, e.read(HEAP, (world if a.old else end) - HEAP)
bad = 0; total = 0; per = {}; seen = set(); garb = {}; gflow = 0
rnd = random.Random(a.seed)
for cid in IDS:
    for k in range(a.n):
        seed = rnd.getrandbits(32)
        sa, va, la, ha = run(A[0], A[1], False, cid, seed, 0, k)
        sb, vb, lb, hb = run(B[0], B[1], True, cid, seed, 0xa5, k)
        total += 1; seen |= {c[0] for c in la}
        if a.garbage:
            s2, v2, l2, h2 = run(A[0], A[1], False, cid, seed, 0xa5, k)
            if (s2, v2, h2) != (sa, va, ha) or [c[0] for c in l2] != [c[0] for c in la]: gflow += 1
            else:
                for x, y in zip(la, l2):
                    for i, (p, q) in enumerate(zip(x[1:], y[1:])):
                        if p != q: garb.setdefault(x[0], set()).add(i)
        if a.verbose: print("id %#x case %d v0 %#x calls %s" % (cid, k, va, [c[0] for c in la]))
        if not (sa is None and sb is None and va == vb and la == lb and ha == hb):
            bad += 1; per[cid] = per.get(cid, 0) + 1
            if a.verbose or per[cid] <= 1:
                diff = [i for i in range(0, min(len(ha), len(hb)), 4) if ha[i:i + 4] != hb[i:i + 4]]
                fd = next(((x, y) for x, y in zip(la, lb) if x != y), (la[len(lb):len(lb) + 1], lb[len(la):len(la) + 1]))
                print("id %#x case %d: stop %s/%s v0 %#x/%#x calls %d/%d first diff %s heap words differ %d %s" % (
                    cid, k, sa, sb, va, vb, len(la), len(lb), str(fd)[:400], len(diff), [hex(x) for x in diff[:3]]))
if a.garbage:
    print("vendor stack garbage: flow / result changed in %d cases (failed user copies); argument words that changed: %s" % (
        gflow, "; ".join("%s %s" % (n, sorted(w)) for n, w in sorted(garb.items())) or "none"))
if a.verbose or a.garbage:
    f0 = A[0].symaddr[A[1]]; print("vendor instructions not executed (function offsets):", " ".join("%#x" % (x - f0) for x in range(f0, f0 + A[2], 4) if x not in COV))
allc = CALLEES | set(SPECIAL) - {"memset", "memcpy", "private_copy_from_user", "private_kmalloc", "private_kfree"} | {"cfu", "kmalloc", "kfree", "fps_handler"}
print("oracle_t21_s_ctrl: %d mismatches in %d cases (%d ids); callees seen %d/%d; vendor instructions executed %d/%d; per id: %s" % (
    bad, total, len(IDS), len(seen & allc), len(allc), len(COV), A[2] // 4, " ".join("%#x:%d" % kv for kv in sorted(per.items()))))
sys.exit(1 if bad else 0)
