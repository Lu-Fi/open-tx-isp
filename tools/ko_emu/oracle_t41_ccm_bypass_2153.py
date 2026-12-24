#!/usr/bin/env python3
"""oracle_t41_ccm_bypass_2153.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 1200] [--seed 2153]

SetCCMAttr top-bypass branch table (openimp #2153): vendor tisp_s_ccm_attr (tx-isp-t41.ko 0x6c71c, a0 = 0,
a1 = the 40-byte IMPISPCCMAttr) against our t41_tuning_ccm(0, set, user ptr), in Unicorn.  top_bypass_global[0]
random (bits 9 / 15 in all four combinations).  Vendor: tisp_ccm_api_set(0, X) / tisp_bcsh_api_set_ccm(0, Y)
stubbed (log X / Y).  Ours: copy / mutexes stubbed, t41_ccm_update / t41_bcsh_update stubbed (log the force arg);
after the call t41_ccm_attr_raw / t41_ccm_man / t41_ccm_man_q10 (CCM copy) and t41_bcsh_ccm_manual /
t41_bcsh_ccm_q10 (BCSH copy) are read back.  Compared per case:
  vendor called ccm_api_set(X)      <=> ours: raw == X, man = {X[0], X[1], words}, q10 = conv(words), CCM update
  vendor called bcsh_api_set_ccm(Y) <=> ours: bcsh manual == Y[0], bcsh q10 = conv(Y words), BCSH update
  a block the vendor did not set keeps its old state on our side and gets no update
  return: equal, except both blocks on: vendor -1, ours 0 (beyond vendor, BEYOND_VENDOR row).
conv = clip(round(w, 6), -8192, 8191) (tx_isp_t41_ccm.h).  Coverage: every vendor instruction of the function.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x1000; USER = 0x100; VLEN = 0xe4
COVER = set()


def conv(w):
    v = (struct.unpack("<i", struct.pack("<I", w & M))[0] + 32) >> 6
    return max(-8192, min(8191, v))


class Side:
    def __init__(self, path, vendor):
        self.vendor = vendor; self.log = []
        if vendor: hle = {"tisp_ccm_api_set": self.ccm, "tisp_bcsh_api_set_ccm": self.bcsh}
        else: hle = {"private_copy_from_user": self.cfu, "mutex_lock": lambda e: 0, "mutex_unlock": lambda e: 0,
                     "t41_ccm_update": self.ccm, "t41_bcsh_update": self.bcsh, "t41_note": lambda e: 0, "printk": lambda e: 0}
        self.e = e = KoEmu(path, hle=hle, max_insns=200_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.va = e.symaddr["tisp_s_ccm_attr" if vendor else "t41_tuning_ccm"]; self.byp = e.symaddr["top_bypass_global"]
        self.seen = set()
        if vendor: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad - self.va), None, self.va, self.va + VLEN)
    def cfu(self, e):
        d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return 0
    def ccm(self, e):
        self.log.append(("ccm", e.read(e.get_reg(UC_MIPS_REG_A1), 40) if self.vendor else e.get_reg(UC_MIPS_REG_A2))); return 0
    def bcsh(self, e):
        self.log.append(("bcsh", e.read(e.get_reg(UC_MIPS_REG_A1), 40) if self.vendor else e.get_reg(UC_MIPS_REG_A2))); return 0
    def sym(self, n, k): return self.e.read(self.e.symaddr[n], k) if n in self.e.symaddr else b""
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); e.write(self.byp, struct.pack("<II", c["byp"], 0)); self.log = []; self.seen.clear()
        if not self.vendor:
            e.write(e.symaddr["gamma_info"] + 4, struct.pack("<I", KVA + 0x800)); e.write(e.symaddr["bcsh_info"], struct.pack("<I", KVA + 0xc00))
            for n, k in (("t41_ccm_attr_raw", 40), ("t41_ccm_man", 44), ("t41_ccm_man_q10", 18), ("t41_bcsh_ccm_manual", 4), ("t41_bcsh_ccm_q10", 18)):
                if n in e.symaddr: e.write(e.symaddr[n], c["old"][n][:k])   # old code: no BCSH copy
            r = e.call(self.va, 0, 0, KVA + USER)
        else:
            r = e.call(self.va, 0, KVA + USER); COVER.update(self.seen)
        st = None if self.vendor else {n: self.sym(n, k) for n, k in (("t41_ccm_attr_raw", 40), ("t41_ccm_man", 44),
              ("t41_ccm_man_q10", 18), ("t41_bcsh_ccm_manual", 4), ("t41_bcsh_ccm_q10", 18))}
        return r.stop, e.get_reg(UC_MIPS_REG_V0), list(self.log), st


def gen(rnd):
    mem = bytearray(rnd.randbytes(KSZ)); a = bytearray(rnd.randbytes(40)); a[0] = rnd.choice([0, 1]); a[1] = rnd.choice([0, 1])
    if rnd.random() < 0.5:
        for i in range(9): a[4 + 4 * i:8 + 4 * i] = struct.pack("<i", rnd.randint(-0x30000, 0x30000))
    mem[USER:USER + 40] = a
    byp = rnd.getrandbits(32) & ~0x8200 | rnd.choice([0, 0x200, 0x8000, 0x8200])
    old = {n: rnd.randbytes(44) for n in ("t41_ccm_attr_raw", "t41_ccm_man", "t41_ccm_man_q10", "t41_bcsh_ccm_manual", "t41_bcsh_ccm_q10")}
    return {"mem": bytes(mem), "attr": bytes(a), "byp": byp, "old": old}


def q10(b): return b"".join(struct.pack("<h", conv(struct.unpack_from("<I", b, 4 + 4 * i)[0])) for i in range(9))


def check(c, v, o):
    if v[0] is not None or o[0] is not None: return "stop %s / %s" % (v[0], o[0])
    on = (c["byp"] & 0x8200) == 0
    want = 0 if on else v[1]
    if o[1] != want: return "ret vendor %#x ours %#x (want %#x)" % (v[1], o[1], want)
    vc = [x[1] for x in v[2] if x[0] == "ccm"]; vb = [x[1] for x in v[2] if x[0] == "bcsh"]
    oc = [x[1] for x in o[2] if x[0] == "ccm"]; ob = [x[1] for x in o[2] if x[0] == "bcsh"]
    st = o[3]; old = c["old"]
    if len(vc) > 1 or len(vb) > 1: return "vendor called twice"
    if vc:
        X = vc[0]
        if oc != [1]: return "CCM update %s" % oc
        if st["t41_ccm_attr_raw"] != X: return "raw differs"
        if st["t41_ccm_man"] != struct.pack("<II", X[0], X[1]) + X[4:40]: return "t41_ccm_man differs"
        if st["t41_ccm_man_q10"] != q10(X): return "CCM q10 differs"
    else:
        if oc: return "ours updated CCM"
        for n, k in (("t41_ccm_attr_raw", 40), ("t41_ccm_man", 44), ("t41_ccm_man_q10", 18)):
            if st[n] != old[n][:k]: return "%s changed" % n
    if vb:
        Y = vb[0]
        if ob != [1]: return "BCSH update %s" % ob
        if st["t41_bcsh_ccm_manual"] != struct.pack("<I", Y[0]): return "BCSH manual %r vs %d" % (st["t41_bcsh_ccm_manual"], Y[0])
        if st["t41_bcsh_ccm_q10"] != q10(Y): return "BCSH q10 differs"
    else:
        if ob: return "ours updated BCSH"
        if st["t41_bcsh_ccm_q10"] != old["t41_bcsh_ccm_q10"][:18] or st["t41_bcsh_ccm_manual"] != old["t41_bcsh_ccm_manual"][:4]: return "BCSH copy changed"
    return ""


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=1200); ap.add_argument("--seed", type=int, default=2153); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; rows = {}
    for n in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if ro[0] is not None: O = Side(a.ours, False)
        if rv[0] is not None: V = Side(a.vendor, True)
        rows[c["byp"] & 0x8200] = rows.get(c["byp"] & 0x8200, 0) + 1
        d = check(c, rv, ro)
        if d:
            bad += 1
            if bad <= a.show: print("case %d bypass %#x: %s" % (n, c["byp"] & 0x8200, d))
    left = sorted(set(range(0, VLEN, 4)) - COVER)
    print("oracle_t41_ccm_bypass_2153: %d cases (rows %s), %d mismatches; vendor insns never run: %s" % (
        a.n, " ".join("%#x:%d" % kv for kv in sorted(rows.items())), bad, " ".join("+%x" % x for x in left) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
