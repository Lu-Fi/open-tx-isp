#!/usr/bin/env python3
"""oracle_t40_wdr_main_1542.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 3000] [--seed 1]

openimp #1542: stock tisp_wdr_main_process (tx-isp-t40.ko b311092b 0x40f7c, 0x208 bytes) against ours (a -fno-inline
build of tx_isp_t40_recovered.c, see tests/t40_recovered_o.sh --noinline) in Unicorn.  The callees are trapped on both
sides and logged with their argument: Tiziano_wdr_deghost_fpga (writes the per case deghost results +0x3a/+0x44/
+0x46/+0x48/+0x4e/+0x50 into the used block like the real one would), Tiziano_wdr_fusion_fpga and
tisp_wdr_softout_reg_refresh.  Inputs per case: the tool block (2668 bytes) and the used block (13980 bytes) behind
main_wdr_tool_para / main_wdr_used_para, wdr_frm_num, wdr_ev_changed, ev_wdr_s, ev_wdr_l, tgain_wdr_s, wdr_cnt,
deghost_en, stat_en.  Compared after the call: both blocks, those globals, the call log and the return value.
Coverage: every stock instruction must execute.  Exit 0 = all equal + full cover.  Nothing of the vendor module is
stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

FN, FA, FSZ = "tisp_wdr_main_process", 0x40f7c, 0x208
TOOL, USED = 2668, 13980
GL = (("wdr_frm_num", 4), ("wdr_ev_changed", 1), ("ev_wdr_s", 16), ("ev_wdr_l", 16), ("tgain_wdr_s", 16), ("wdr_cnt", 4),
      ("deghost_en", 1))   # stat_en: write-only in ours (no reader, folded), not compared


def setup(path):
    e = KoEmu(path, hle={}, max_insns=200000)
    e.log = []; e.dg = None
    def deghost(e):
        u = e.get_reg(UC_MIPS_REG_A0); e.log.append(("deghost", u == e.used))
        if e.dg: e.write(e.used + 0x3a, e.dg)
        return 0
    def fusion(e):
        e.log.append(("fusion", e.get_reg(UC_MIPS_REG_A0) == e.used)); return 0
    def softout(e):
        e.log.append(("softout", e.get_reg(UC_MIPS_REG_A0))); return 0
    at = {}
    for nm, f in (("Tiziano_wdr_deghost_fpga", deghost), ("Tiziano_wdr_fusion_fpga", fusion), ("tisp_wdr_softout_reg_refresh", softout)):
        if nm not in e.symaddr: sys.exit("%s: no symbol %s" % (path, nm))
        at[e.symaddr[nm]] = f
    def hook(uc, addr, size, ud, e=e):
        f = at.get(addr)
        if f is None: return
        v = f(e); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    for n in (FN, "main_wdr_tool_para", "main_wdr_used_para") + tuple(g for g, _ in GL):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    e.tool = e.alloc(TOOL); e.used = e.alloc(USED)
    e.write(e.addr("main_wdr_tool_para"), struct.pack("<I", e.tool)); e.write(e.addr("main_wdr_used_para"), struct.pack("<I", e.used))
    return e


st, ou = setup(a.stock), setup(a.ours)
fa = st.addr(FN); covered = set()
st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=fa, end=fa + FSZ - 1)
rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))


def gen():
    tool = bytearray(R8() for _ in range(TOOL)); used = bytearray(R8() for _ in range(USED))
    tool[0x521] = rnd.choice([1, 1, 0, 2, R8()]); tool[0x522] = R8()
    tg = [rnd.choice([0, 1, 100, 0xffff, R32()]), rnd.choice([0, 0, 0, 1, R32()]), R32(), R32()]
    dg = struct.pack("<H", rnd.choice([0, 1, 1, 2, R16()])) + bytes(R8() for _ in range(8)) + \
         struct.pack("<HHH", R16(), rnd.choice([0, 1, 1, R16()]), rnd.choice([0, 1, R16()])) + bytes(R8() for _ in range(4)) + \
         struct.pack("<HH", rnd.choice([R16(), tg[0] & 0xffff, (tg[0] - 1) & 0xffff]), R16())
    assert len(dg) == 0x18
    gl = {"wdr_frm_num": struct.pack("<I", rnd.choice([0, 0, 1, 0xffffffff, R32()])), "wdr_ev_changed": bytes([rnd.choice([0, 1, 1, 2])]),
          "ev_wdr_s": struct.pack("<4I", *(R32() for _ in range(4))), "ev_wdr_l": struct.pack("<4I", *(R32() for _ in range(4))),
          "tgain_wdr_s": struct.pack("<4I", *tg), "wdr_cnt": struct.pack("<I", R32()), "deghost_en": bytes([R8()]),
          }
    return bytes(tool), bytes(used), dg, gl


def run(e, case):
    tool, used, dg, gl = case
    e.log = []; e.dg = dg
    e.write(e.tool, tool); e.write(e.used, used)
    for n, v in gl.items(): e.write(e.addr(n), v)
    r = e.call(FN)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    return [r.v0, e.read(e.tool, TOOL), e.read(e.used, USED)] + [e.read(e.addr(n), k) for n, k in GL] + [list(e.log)]


NAMES = ["ret", "tool", "used"] + [n for n, _ in GL] + ["calls"]
bad = 0
for k in range(a.n):
    case = gen()
    rs, ro = run(st, case), run(ou, case)
    if rs != ro:
        bad += 1
        if bad <= 6:
            if rs[0] == "STOP" or ro[0] == "STOP": print("MISMATCH case %d: stock=%s ours=%s" % (k, rs[:3], ro[:3])); continue
            d = []
            for i, nm in enumerate(NAMES):
                if rs[i] != ro[i]:
                    if isinstance(rs[i], bytes):
                        d.append("%s@%s" % (nm, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in range(len(rs[i])) if rs[i][o] != ro[i][o])[:120]))
                    else: d.append("%s %s / %s" % (nm, rs[i], ro[i]))
            print("MISMATCH case %d: %s" % (k, "; ".join(d)))
# openimp #1551: the two short-frame stores (stock 0x39d14 / 0x39d68) on random 64-bit inputs
wbad = 0
for fn, g in (("tisp_wdr_main_short_ev_update", "ev_wdr_s"), ("tisp_wdr_main_short_tgain_update", "tgain_wdr_s")):
    for k in range(500):
        lo, hi, pre = R32(), rnd.choice([0, 1, R16(), R32()]), bytes(R8() for _ in range(16))
        out = []
        for e in (st, ou):
            e.write(e.addr(g), pre); r = e.call(fn, lo, hi); out.append((r.stop, e.read(e.addr(g), 16)))
        if out[0] != out[1]:
            wbad += 1
            if wbad <= 3: print("MISMATCH %s(%#x, %#x): %s / %s" % (fn, lo, hi, out[0], out[1]))
bad += wbad
miss = sorted(set(range(fa, fa + FSZ, 4)) - covered)
print("oracle_t40_wdr_main_1542: %d cases (+1000 short stores), %d mismatches, stock coverage %d/%d insns%s" % (
    a.n, bad, len(covered), FSZ // 4, "" if not miss else " missing " + ",".join("%#x" % (m - fa + FA) for m in miss[:16])))
sys.exit(1 if bad or miss else 0)
