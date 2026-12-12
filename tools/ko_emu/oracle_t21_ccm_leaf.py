#!/usr/bin/env python3
"""oracle_t21_ccm_leaf.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor tiziano_ct_ccm_interpolation (tx-isp-t21.ko 0x1a0b0) and
cm_control (0x15810) against our rewritten L_tiziano_ct_ccm_interpolation / L_cm_control (OUR_T21_O =
tx_isp_t21_recovered.o built by check-soc.sh), both in Unicorn on the same random state; fix_point_mult2_32 and
memcpy run for real (vendor code vs our lifted helper, HLE memcpy).
ct_interpolation: inputs ct, margin, force_update, last zone, the D/T/A matrices; compared: zone bounds, both zone
words, ccm_parameter.  CT exactly on every bound (ties) and +-1 around it.  Margins with a zero blend width
(500 for T/A, 600 for D/T: the vendor divides by zero there; jz_isp_ccm always passes 100) are not generated.
cm_control: inputs ccm (signed, incl. INT_MIN and large magnitudes), sat (Q8 and random 32-bit); compared: the
output matrix and the stock cm_in / s_in (sign, magnitude) words.  The vendor return values are not compared
(loop counter / memcpy result / last element; no caller reads them).
--freeze DIR writes DIR/t21_ccm_leaf_vendor.crc (crc32 of every vendor result line, cases from
tests/t21_ccm_leaf_cases.py) for the host guard.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from t21_ccm_leaf_cases import cases as gen_cases

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
def bss(e):
    for i, n in e.secname.items():
        if n == '.bss': return e.secbase[i]
VB = bss(V)
VA = {"list": VB + 0xca04, "zone": VB + 0xca14, "last": VB + 0xca30, "ccm": V.addr("ccm_real"), "par": V.addr("ccm_parameter"),
      "d": V.addr("_ccm_d_parameter"), "t": V.addr("_ccm_t_parameter"), "a": V.addr("_ccm_a_parameter"),
      "cm_in": V.addr("cm_in"), "s_in": V.addr("s_in"), "ct": "tiziano_ct_ccm_interpolation", "cm": "cm_control"}
OA = {"list": O.addr("oem_ct_list_18619"), "zone": O.addr("oem_ct_flag_18620"), "last": O.addr("oem_ct_flag_last_18621"),
      "ccm": O.addr("ccm_real"), "par": O.addr("ccm_parameter"), "d": O.addr("_ccm_d_parameter"), "t": O.addr("_ccm_t_parameter"),
      "a": O.addr("_ccm_a_parameter"), "cm_in": O.addr("cm_in"), "s_in": O.addr("s_in"),
      "ct": "L_tiziano_ct_ccm_interpolation", "cm": "L_cm_control"}
stk = {id(V): V.alloc(64, bytes(64)), id(O): O.alloc(64, bytes(64))}
buf = {id(V): (V.alloc(36), V.alloc(36)), id(O): (O.alloc(36), O.alloc(36))}
def W(e, ad, ws): e.write(ad, struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws]))
def R(e, ad, n): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
def run(e, A, c):
    if c["kind"] == "ct":
        W(e, A["ccm"], [c["force"]]); W(e, A["last"], [c["last"]]); W(e, A["zone"], [c["zone0"]]); W(e, A["list"], c["list0"])
        W(e, A["d"], c["d"]); W(e, A["t"], c["t"]); W(e, A["a"], c["a"]); W(e, A["par"], c["par0"])
        args = (c["ct"], c["margin"])
        r = e.call(A["ct"], *args) if e is V else e.call(A["ct"], *args, 0, 0, stack_args=(stk[id(e)],))
        return (r.stop, R(e, A["list"], 4), R(e, A["zone"], 1), R(e, A["last"], 1), R(e, A["par"], 9))
    src, dst = buf[id(e)]
    W(e, src, c["m"]); W(e, dst, c["out0"]); W(e, A["cm_in"], c["cm0"]); W(e, A["s_in"], c["s0"])
    r = e.call(A["cm"], src, c["sat"], dst) if e is V else e.call(A["cm"], src, c["sat"], dst, 0, stack_args=(stk[id(e)],))
    return (r.stop, R(e, dst, 9), R(e, A["cm_in"], 18), R(e, A["s_in"], 18))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ccm_leaf_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VA, c); ro = run(O, OA, c)
    if c["kind"] == "ct":
        k = "ct/zone%d/%s" % (rv[2][0], "copy" if rv[3][0] != c["last"] or rv[4] != c["par0"] else "skip")
    else:
        k = "cm/%s" % ("neg" if any(x >> 31 for x in rv[1]) else "pos")
    cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5: print("case %d (%s): vendor %s\n          ours   %s" % (n, k, rv[1:], ro[1:]))
    if fv: fv.write("%08x\n" % zlib.crc32(repr(rv[1:]).encode()))
print("oracle_t21_ccm_leaf: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
