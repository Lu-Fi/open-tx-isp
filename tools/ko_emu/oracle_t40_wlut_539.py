#!/usr/bin/env python3
"""oracle_t40_wlut_539.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 300] [--seed 1] [--prev OLD_NOINL_O]

openimp #539: the stock LUT streamers tisp_lsc_real_write_lut (0x37288, 0x144 bytes) and tisp_gamma_real_write_lut
(0x484f0, 0x1f8 bytes) of tx-isp-t40.ko b311092b against ours (a -fno-inline build of
driver/t40/tx_isp_t40_recovered.c, tests/t40_recovered_o.sh --noinline) in Unicorn, ours with isr_oem_hw_refresh = 0.

system_reg_write and the two spin lock helpers are trapped on both sides and logged (the lock by name: stock
lsc_ram_lock[bank] = ours t40_writer_lsc_lock<bank>; gamma: offset in the bank's gamma block).  Inputs: bank 0 / 1,
the LSC "real" buffer (random words, cell count 0 .. 1152 and a few larger) behind stock lsc_{main,seco}_real_para =
ours part[1] of t40_writer_lsc_para[bank], the gamma block (table pointer at +8, lock at +20) behind stock
gamma_para[bank] = ours t40_gamma_ctx_tab[bank], random lsc_lut_write_times / gamma_wlut_times words.
Compared: return value, call log (register, value, order), the two counter words.

With --prev (the object of a tree that still has the machine-lifted bodies) the same cases run old-ours against ours,
plus cases with isr_oem_hw_refresh != 0 (t40_writer_lsc_write / t40_writer_gamma_run trapped and logged) and cases
without an LSC context (-EAGAIN, no call).  The old LSC body took &isp_memopt + 4 * bank as its lock (lift bug); that
one difference is mapped by name here and nothing else may differ.

Coverage: every stock instruction of both functions must execute.  Exit 0 = all equal + full cover.  Nothing of the
vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--prev")
a = ap.parse_args()

LSC, GAMMA = ("tisp_lsc_real_write_lut", 0x37288, 0x144), ("tisp_gamma_real_write_lut", 0x484f0, 0x1f8)
REAL = 13832 + 12 * 2100


def setup(path, kind):
    e = KoEmu(path, hle={}, max_insns=400000)
    e.kind = kind; e.log = []; e.case = None
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1)[i])
    e.real = [e.alloc(REAL), e.alloc(REAL)]; e.blk = [e.alloc(64), e.alloc(64)]; e.tab = [e.alloc(272), e.alloc(272)]
    if kind == "stock":
        locks = {e.addr("lsc_ram_lock") + 4 * b: "lsc%d" % b for b in (0, 1)}
    else:
        e.ctx = [e.alloc(40), e.alloc(40)]
        base = e.addr("isp_memopt") if kind == "prev" else None
        locks = {(base + 4 * b if base else e.addr("t40_writer_lsc_lock%d" % b)): "lsc%d" % b for b in (0, 1)}
    for b in (0, 1): locks[e.blk[b] + 20] = "gamma%d" % b
    def lock(e):
        e.log.append(("lock", locks.get(A(0), A(0)))); e.write(A(1), struct.pack("<I", e.case["irq"])); return 0
    def unlock(e):
        e.log.append(("unlock", locks.get(A(0), A(0)), A(1))); return 0
    def reg_write(e):
        e.log.append(("wr", A(0), A(1))); return e.case["wret"]
    def writer(tag):
        def f(e): e.log.append((tag, A(0), A(1) if tag == "gamma_run" else 0)); return e.case["wret"]
        return f
    hooks = {"system_reg_write": reg_write, "__private_spin_lock_irqsave": lock, "private_spin_unlock_irqrestore": unlock}
    if kind != "stock": hooks.update({"t40_writer_lsc_write": writer("lsc_write"), "t40_writer_gamma_run": writer("gamma_run")})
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
    return e


st, ou = setup(a.stock, "stock"), setup(a.ours, "ours")
pv = setup(a.prev, "prev") if a.prev else None
covered = set()
for fn, fa, fsz in (LSC, GAMMA):
    b = st.addr(fn)
    st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=b, end=b + fsz - 1)
rnd = random.Random(a.seed)
R32 = lambda: rnd.getrandbits(32)
RB = lambda n: bytes(rnd.getrandbits(8) for _ in range(n))


def gen(k):
    cells = rnd.choice([0, 1, 2, 3, rnd.randrange(0, 64), rnd.randrange(0, 1153), 1152]) if k % 50 else rnd.randrange(1153, 2100)
    real = []
    for _ in (0, 1):
        r = bytearray(RB(13832 + 12 * cells + 64)); struct.pack_into("<H", r, 13828, cells); real.append(bytes(r))
    return {"bank": k & 1, "real": real, "tab": [RB(272), RB(272)], "blk": [RB(64), RB(64)], "lsc_times": R32(), "gamma_times": R32(),
            "wtimes": RB(2), "irq": R32(), "wret": R32(), "flag": 0, "nolsc": False}


def prep(e, c):
    e.case = c; e.log = []
    for b in (0, 1):
        e.write(e.real[b], c["real"][b]); e.write(e.tab[b], c["tab"][b])
        blk = bytearray(c["blk"][b]); struct.pack_into("<I", blk, 8, e.tab[b]); e.write(e.blk[b], bytes(blk))
    e.write(e.addr("lsc_lut_write_times"), struct.pack("<I", c["lsc_times"]))
    e.write(e.addr("gamma_wlut_times"), struct.pack("<I", c["gamma_times"]))
    if e.kind == "stock":
        e.write(e.addr("lsc_main_real_para"), struct.pack("<I", e.real[0])); e.write(e.addr("lsc_seco_real_para"), struct.pack("<I", e.real[1]))
        e.write(e.addr("gamma_para"), struct.pack("<II", e.blk[0], e.blk[1]))
    else:
        for b in (0, 1):   # struct t40_writer_context { uint8_t *part[5]; size_t size[5]; }
            e.write(e.ctx[b], struct.pack("<10I", 0, e.real[b], 0, 0, 0, 41764, 27656, 48, 8, 8))
        para = [0 if c["nolsc"] else e.ctx[0], 0 if c["nolsc"] else e.ctx[1]]
        e.write(e.addr("t40_writer_lsc_para"), struct.pack("<II", *para))
        e.write(e.addr("t40_gamma_ctx_tab"), struct.pack("<II", e.blk[0], e.blk[1]))
        e.write(e.addr("regtrace_isr_oem_hw_refresh"), struct.pack("<I", c["flag"]))
        e.write(e.addr("t40_writer_lsc_times"), c["wtimes"])


def run(e, c, fn):
    prep(e, c)
    r = e.call(fn, c["bank"])
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    res = [r.v0, list(e.log), e.read(e.addr("lsc_lut_write_times"), 4), e.read(e.addr("gamma_wlut_times"), 4)]
    if e.kind != "stock": res.append(e.read(e.addr("t40_writer_lsc_times"), 2))
    return res


bad = {"lsc": 0, "gamma": 0, "lsc-prev": 0, "gamma-prev": 0}
def cmp(tag, k, x, y):
    if x == y: return
    bad[tag] += 1
    if bad[tag] <= 4:
        d = [i for i in range(min(len(x), len(y))) if x[i] != y[i]]
        print("MISMATCH %s case %d: fields %s: %s / %s" % (tag, k, d, [str(x[i])[:200] for i in d[:2]], [str(y[i])[:200] for i in d[:2]]))
for k in range(a.n):
    c = gen(k)
    for tag, fn in (("lsc", LSC[0]), ("gamma", GAMMA[0])):
        rs = run(st, c, fn)
        if rs[0] == "STOP": sys.exit("stock stopped: %s" % (rs,))
        ro = run(ou, c, fn)
        cmp(tag, k, rs, ro[:4])
        if pv:
            cmp(tag + "-prev", k, run(pv, c, fn), ro)
            if k % 4 == 0:
                c2 = dict(c); c2["flag"] = rnd.choice([1, 1, R32() | 1, 0]); c2["nolsc"] = k % 8 == 0
                cmp(tag + "-prev", k, run(pv, c2, fn), run(ou, c2, fn))
want = set(); miss = []
for fn, fa, fsz in (LSC, GAMMA):
    b = st.addr(fn); want |= set(range(b, b + fsz, 4))
    miss += ["%#x" % (m - b + fa) for m in sorted(set(range(b, b + fsz, 4)) - covered)]
print("oracle_t40_wlut_539: %d cases, mismatches lsc %d gamma %d%s, stock coverage %d/%d insns%s" % (
    a.n, bad["lsc"], bad["gamma"], (" lsc-prev %d gamma-prev %d" % (bad["lsc-prev"], bad["gamma-prev"])) if pv else "",
    len(covered & want), len(want), "" if not miss else " missing " + ",".join(miss[:16])))
sys.exit(1 if any(bad.values()) or miss else 0)
