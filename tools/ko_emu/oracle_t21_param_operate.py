#!/usr/bin/env python3
"""oracle_t21_param_operate.py VENDOR_T21_KO OUR_T21_O [--n 12] [--seed 539] [--verbose] [--outside]

openimp #539: the vendor tisp_param_operate_process (tx-isp-t21.ko 0xd580, the netlink tuning dispatcher) against
ours (OUR_T21_O = tx_isp_t21_recovered.c built with the Kbuild flags plus the no-inline / no-IPA flags of
tests/t21_g_ctrl_oracle.sh) in Unicorn: message types 0 (get array), 1 (set array), 2 (set control), 3 (get control)
and unknown ones, every array-id range edge and control id, --n cases each.  World: the reply buffer behind opmsg, a
message on the heap, tisp_ae_ctrls and sensor_info, all random.  Trapped and logged on both sides: the sixteen
tisp_*_param_array_get / _set (id, buffer, length word; a get fills the buffer and sets the length; a set logs the
bytes it would read), netlink_send_msg (length and the bytes), system_reg_read / _write, tisp_day_or_night_s_ctrl /
_g_ctrl, tisp_s_wb_attr (mode and the two gains: the tail words are unused), tisp_g_wb_attr (fills 28 bytes),
isp_printf.  Equal must be: return value, call log, every heap byte, the 64 bytes of tisp_ae_ctrls.
Ours also refuses what the vendor does not check (a message shorter than its 24-byte head, a set length that is
negative or longer than the message): those cases are drawn only with --outside and then listed, not compared.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys, hashlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ, STACK_TOP, BASE
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP
from elftools.elf.elffile import ELFFile

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=12); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--verbose", action="store_true"); ap.add_argument("--outside", action="store_true")
a = ap.parse_args()
MODS = "ae awb gamma gib lsc dmsc ccm sharpen dpc sdns mdns clm defog adr hldc af".split()
EDGES = [0, 1, 0x15, 0x16, 0x2e, 0x2f, 0x30, 0x45, 0x46, 0x4e, 0x4f, 0x7b, 0x7c, 0x82, 0x83, 0x8f, 0x90, 0xb0, 0xb1, 0xce, 0xcf, 0x150,
         0x151, 0x153, 0x154, 0x16a, 0x16b, 0x184, 0x185, 0x186, 0x198, 0x199, 0x1000, 0xffffffff, 0x80000000]
CASES = [(t, i) for t in (0, 1) for i in EDGES] + [(t, i) for t in (2, 3) for i in (0, 1, 2, 3, 4, 5, 6, 7, 0xffffffff)] + \
        [(t, i) for t in (4, 5, 0xffffffff, 0x80000001) for i in (0, 3)]
LOG = []; W = {}
A0123 = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), b)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
def norm(e, v):
    v &= 0xffffffff
    if STACK_TOP - 0x2000 <= v < STACK_TOP: return "stk"
    if HEAP <= v < HEAP + HEAP_SZ: return ("heap", v - HEAP)
    if BASE <= v < e.end:
        try:
            s = e.read(v, 80); s = s[:s.index(b"\0")] if b"\0" in s else s
            if s and all(32 <= c < 127 or c in (9, 10) for c in s): return ("str", s)
        except Exception: pass
        return ("mod", e.where(v).split("+")[0])
    return v
def ok(p, n): return (HEAP <= p and p + n <= HEAP + HEAP_SZ) or (STACK_TOP - 0x2000 <= p and p + n <= STACK_TOP)
def regs(e): return [e.get_reg(r) for r in A0123]
def rec(name, nargs=1, ret=None):
    def f(e):
        args = regs(e)
        if name == "isp_printf":
            fmt = norm(e, args[1]); n = min(4, 2 + (fmt[1].count(b"%") if isinstance(fmt, tuple) and fmt[0] == "str" else 0))
        else: n = nargs
        LOG.append((name,) + tuple(norm(e, x) for x in args[:n]))
        return ret(e) if ret else 0
    return f
def getter(name):
    def f(e):
        i, buf, plen = regs(e)[:3]; n = W["rnd"].choice((0, 4, 0x24, 0x100, 0x400, 0xffe8, 0x10004))
        LOG.append((name, i, norm(e, buf), norm(e, plen), U(e.read(plen, 4))[0] if ok(plen, 4) else "bad"))
        if ok(buf, min(n, 0x400)): e.write(buf, bytes(W["rnd"].getrandbits(8) for _ in range(min(n, 0x400))))
        if ok(plen, 4): e.write(plen, P([n]))
        return W["rnd"].choice((0, 0, 1, 0xffffffff))
    return f
def setter(name):
    def f(e):
        i, buf, plen = regs(e)[:3]; n = U(e.read(plen, 4))[0] if ok(plen, 4) else None
        data = hashlib.sha1(e.read(buf, n)).hexdigest()[:12] if n is not None and n <= 0x1000 and ok(buf, n) else "?"
        LOG.append((name, i, norm(e, buf), norm(e, plen), n, data)); return W["rnd"].choice((0, 0, 1, 0xffffffff))
    return f
def send(e):
    buf, n = regs(e)[:2]
    LOG.append(("netlink_send_msg", norm(e, buf), n, hashlib.sha1(e.read(buf, n)).hexdigest()[:12] if n <= 0x10018 and ok(buf, n) else "?"))
    return W["rnd"].choice((0, 0, 0xffffffff))
def g_wb(e):
    p = regs(e)[0]; LOG.append(("tisp_g_wb_attr", norm(e, p)))
    if ok(p, 0x1c): e.write(p, bytes(W["rnd"].getrandbits(8) for _ in range(0x1c)))
    return 0
def memset(e):
    d, c, n = regs(e)[:3]; e.write(d, bytes([c & 0xff]) * n); return d
def memcpy(e):
    d, s, n = regs(e)[:3]; e.write(d, e.read(s, n)); return d
SPECIAL = {"memset": memset, "memcpy": memcpy, "netlink_send_msg": send, "tisp_g_wb_attr": g_wb,
           "system_reg_write": rec("system_reg_write", 2), "system_reg_read": rec("system_reg_read", 1, lambda e: W["rnd"].getrandbits(32)),
           "tisp_day_or_night_s_ctrl": rec("tisp_day_or_night_s_ctrl", 1),
           "tisp_day_or_night_g_ctrl": rec("tisp_day_or_night_g_ctrl", 0, lambda e: W["rnd"].choice((0, 1, 2, 0xffffffff))),
           "tisp_s_wb_attr": rec("tisp_s_wb_attr", 3), "isp_printf": rec("isp_printf")}
for m in MODS: SPECIAL["tisp_%s_param_array_get" % m] = getter("tisp_%s_param_array_get" % m); SPECIAL["tisp_%s_param_array_set" % m] = setter("tisp_%s_param_array_set" % m)
COV = set(); FN = "tisp_param_operate_process"
def mods(path, cover=False):
    e = KoEmu(path, hle=dict(SPECIAL)); hle = e.hle
    for nm in list(e.stubs): hle.setdefault(nm, rec(nm))
    for name, addr in list(e.symaddr.items()):
        if "@" in name or addr == e.symaddr[FN]: continue
        if name in SPECIAL and addr not in e.stubname: e.stubname[addr] = name; hle[name] = SPECIAL[name]
    size = 0
    if cover:
        with open(path, "rb") as f:
            for s in ELFFile(f).get_section_by_name(".symtab").iter_symbols():
                if s.name == FN: size = s["st_size"]
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, sz, ud: COV.add(addr), begin=e.symaddr[FN], end=e.symaddr[FN] + size - 1)
    return e, size
A = mods(a.a, True); B = mods(a.b)
def run(e, ours, typ, mid, seed, k):
    rr = random.Random(seed); e.heap_reset()
    ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
    reply = e.alloc(0x10018 + 0x40, bytes(rr.getrandbits(8) for _ in range(0x600)) + b"\x77" * (0x10018 + 0x40 - 0x600))
    dlen = rr.choice((0, 4, 0x40, 0x100, 0x400))
    w2 = rr.choice((0, 1, 2, dlen, rr.getrandbits(17), 0x20000 | rr.getrandbits(17), 0x1ffff, rr.getrandbits(32))) if typ != 1 else (dlen if k % 3 else rr.randrange(dlen + 1))
    plen = 0x18 + max(dlen, 0x40)
    outside = False
    if a.outside and k % 4 == 0:
        outside = True
        if typ == 1 and k % 8 == 0: w2 = rr.choice((dlen + 1, 0x7fffffff, 0x80000000, 0xffffffff))
        else: plen = rr.choice((0, 4, 0x14, 0x17))
    msg = e.alloc(0x18 + 0x400 + 0x40, P([typ, mid, w2, rr.getrandbits(32), rr.getrandbits(32), rr.getrandbits(32)]) + bytes(rr.getrandbits(8) for _ in range(0x440)))
    e.write(e.symaddr["opmsg"], P([reply]))
    e.write(e.symaddr["tisp_ae_ctrls"], bytes(rr.getrandbits(8) for _ in range(0x40)))
    e.write(e.symaddr["sensor_info"], bytes(rr.getrandbits(8) for _ in range(0x4c)))
    W["rnd"] = random.Random(seed ^ 0x5a5a)
    e.write(STACK_TOP - 0x2000, bytes([0 if not ours else 0xa5]) * 0x2000)
    LOG[:] = []
    try:
        r = e.call(FN, msg, plen); stop, v0 = r.stop, r.v0
    except Exception as ex:
        stop, v0 = "exception %s" % ex, 0
    return stop, v0, list(LOG), e.read(HEAP, e.heap_ptr - HEAP), e.read(e.symaddr["tisp_ae_ctrls"], 0x40), outside
bad = 0; total = 0; per = {}; seen = set(); out = {}
rnd = random.Random(a.seed)
for typ, mid in CASES:
    for k in range(a.n):
        seed = rnd.getrandbits(32)
        sa, va, la, ha, ca, oa = run(A[0], False, typ, mid, seed, k)
        sb, vb, lb, hb, cb, ob = run(B[0], True, typ, mid, seed, k)
        seen |= {c[0] for c in la}
        if oa:
            key = "ours %#x, vendor %s" % (vb, "same" if (va, la, ha, ca) == (vb, lb, hb, cb) else "goes on"); out[key] = out.get(key, 0) + 1; continue
        total += 1
        if a.verbose: print("type %#x id %#x case %d v0 %#x calls %s" % (typ, mid, k, va, [c[0] for c in la]))
        if not (sa is None and sb is None and va == vb and la == lb and ha == hb and ca == cb):
            bad += 1; per[(typ, mid)] = per.get((typ, mid), 0) + 1
            if a.verbose or per[(typ, mid)] <= 1:
                diff = [i for i in range(0, min(len(ha), len(hb)), 4) if ha[i:i + 4] != hb[i:i + 4]]
                fd = next(((x, y) for x, y in zip(la, lb) if x != y), (la[len(lb):len(lb) + 1], lb[len(la):len(la) + 1]))
                print("type %#x id %#x case %d: stop %s/%s v0 %#x/%#x calls %d/%d first diff %s heap words differ %d %s ctrls %s" % (
                    typ, mid, k, sa, sb, va, vb, len(la), len(lb), str(fd)[:400], len(diff), [hex(x) for x in diff[:3]], ca == cb))
if a.outside: print("outside the vendor's checks (not compared): %s" % "; ".join("%s: %d" % kv for kv in sorted(out.items())))
f0 = A[0].symaddr[FN]
if a.verbose: print("vendor instructions not executed (function offsets):", " ".join("%#x" % (x - f0) for x in range(f0, f0 + A[1], 4) if x not in COV))
allc = set(SPECIAL) - {"memset", "memcpy"}
print("oracle_t21_param_operate: %d mismatches in %d cases (%d type/id pairs); callees seen %d/%d; vendor instructions executed %d/%d; per pair: %s" % (
    bad, total, len(CASES), len(seen & allc), len(allc), len(COV), A[1] // 4, " ".join("%#x/%#x:%d" % (t, i, n) for (t, i), n in sorted(per.items()))))
sys.exit(1 if bad else 0)
