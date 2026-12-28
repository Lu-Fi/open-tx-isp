#!/usr/bin/env python3
"""oracle_t40_ae_main_init_539.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40] [--old]

T40 tisp_ae_main_init(width, height): the vendor module (image tx-isp-t40.ko 0x23bc4 or the factory Eufy module
0x22f3c) against ours (OUR_T40_O from tests/t40_recovered_o.sh --noinline) in Unicorn (openimp #539).
Random contents of the AE context, tuning bank word, sensor / parameter blocks and ctrl blocks; every callee is
answered here with a planned result and logged with its arguments (addresses as symbol + offset / heap + offset).
Compared: return value, ordered callee log, the five buffer words, every allocated buffer, the context, the frame
size words.  Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.

Differences on purpose (checked here, not ignored):
  - ours clears the manual flags (words 0 13 14 15 36 24 16 17 26 37) of both ctrl blocks first (#749), the vendor
    leaves both blocks alone;
  - event 1: ours registers t40_ae_main_process_open, the vendor tisp_ae_main_process (#82);
  - the vendor passes sensor_ctrl_main (424 bytes) and tisp_par_info[0..152) to tisp_ae_sensor_inform by value;
    checked on the vendor side against the objects, ours passes three arguments;
  - the vendor image (not the factory module) stores *(u8 *)(ctx word 288 + 20) + 1 into ae_cache_init + 1297 and
    + 1298; ours and the factory module leave ae_cache_init alone;
  - ours prints nothing while t40_ae_diag is 0 and sets t40_ae_ev_live.
Our two helpers have no vendor counterpart; they must run inside the compared calls: every instruction of t40_vmalloc,
and of t40_ae_evlist_diag (empty outside bring-up builds; there only its entry, the print body needs t40_ae_diag != 0).
--old: OUR_T40_O is an object from before the rewrite (its AECHK lines and stack scratch copies are not compared).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff
HELPERS = ("t40_vmalloc", "t40_ae_evlist_diag")
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
FLAGS = (0, 13, 14, 15, 36, 24, 16, 17, 26, 37)
# object name -> (vendor symbol, our symbol)
OBJ = {"ctx": ("pstMainAeOri", "pstMainAeOri_storage"), "inter": ("stMainAeInter",) * 2, "outer": ("stMainAeOuter",) * 2,
       "show": ("aeShowPar", "aeShowPar_storage"), "finfo": ("fliker_info",) * 2, "fpara": ("fliker_para",) * 2,
       "bank": ("tparamsN",) * 2, "par": ("tisp_par_info",) * 2, "sctl": ("sensor_ctrl_main", "sensor_ctrl_main_storage"),
       "ctrls": ("tisp_ae_main_ctrls", "tisp_ae_main_ctrls_storage"), "ctrls2": ("tisp_ae_sec_ctrls", "tisp_ae_sec_ctrls_storage"),
       "seed": ("stMainAeInterOri",) * 2, "lock": ("main_slock",) * 2, "lockh": ("main_slock_hist",) * 2, "cache": ("ae_cache_init",) * 2,
       "irq_hist": ("tisp_ae_main_interrupt_hist",) * 2, "irq_static": ("tisp_ae_main_interrupt_static",) * 2,
       "event1": ("tisp_ae_main_process", "t40_ae_main_process_open")}
SIZE = {"ctx": 0x164, "par": 480, "sctl": 424, "ctrls": 164, "ctrls2": 164, "cache": 2600, "seed": 17772}    # cache: 2608 in ours and the factory module
CALLEES = {"private_vmalloc": 1, "private_kmalloc": 2, "tisp_ae_params_transmit": 2, "tisp_ae_params_refresh": 3,
           "tisp_ae_sensor_inform": 3, "tisp_deflicker_expt": 2, "tisp_ae_init_par_calc": 2, "tisp_ae_par_calc": 2,
           "tisp_ae_set_hardware_param": 2, "system_irq_func_set": 2, "tisp_event_set_cb": 3, "private_spin_lock_init": 1}


class Side:
    def __init__(self, path, ours, old=False):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.old = old; self.log = []; self.prints = []; self.c = None
        self.a_ = {k: e.symaddr[v[ours]] for k, v in OBJ.items()}
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        for name, na in CALLEES.items(): put(name, lambda _, name=name, na=na: self.h_call(name, na))
        put("memset", lambda _: self.h_mem("memset")); put("memcpy", lambda _: self.h_mem("memcpy"))
        if ours:
            for name in ("mutex_lock", "mutex_unlock"): put(name, lambda _: (0, self.g(UC_MIPS_REG_V1)))
            for name in ("printk", "t40_printk", "isp_printf"): put(name, self.h_print)
        self.fn = "tisp_ae_main_init"
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[:n])
    def name(self, v):                       # an address as object + offset, other values as they are
        for k, base in self.a_.items():
            if base <= v < base + SIZE.get(k, 4): return "%s+%d" % (k, v - base)
        if HEAP <= v < self.e.heap_ptr: return "heap+%d" % (v - HEAP)
        return v
    def h_print(self, _):
        s = self.e.read(self.g(UC_MIPS_REG_A0), 96).split(b"\0")[0].decode("latin1"); self.prints.append(s)
        return (0, self.g(UC_MIPS_REG_V1))
    def h_mem(self, name):
        dst, src, n = self.a(3); e = self.e
        self.log.append((name, self.name(dst), self.name(src) if name == "memcpy" else src, n))
        if dst: e.write(dst, e.read(src, n) if name == "memcpy" else bytes([src & 255]) * n)
        return (dst, self.g(UC_MIPS_REG_V1))
    def h_call(self, name, na):
        e = self.e; c = self.c; args = self.a(na); k = len(self.log); self.log.append((name,) + tuple(self.name(x) for x in args))
        rv = c["rv"][k % len(c["rv"])]
        if name in ("private_vmalloc", "private_kmalloc"):
            i = self.nalloc; self.nalloc += 1; size = args[0]; rv = 0
            if i != c["fail"] and 0 < size <= 0x10000:
                rv = e.alloc(size, c["fill"][:size]); self.bufs.append((rv, size))
        elif name == "tisp_ae_params_transmit":      # wires the context: frame size words, the block behind word 288
            e.write(args[0] + 60, u32(self.fs)); e.write(args[0] + 288, u32(self.b288))
        elif name == "tisp_ae_sensor_inform" and not self.ours:
            sp = self.g(UC_MIPS_REG_SP); sctl = u32(self.g(UC_MIPS_REG_A3)) + e.read(sp + 16, 420); par = e.read(sp + 436, 152)
            self.log.append(("by value", sctl == e.read(self.a_["sctl"], 424), par == e.read(self.a_["par"], 152)))
        return (rv, self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.prints = []; self.nalloc = 0; self.bufs = []; A = self.a_
        self.fs = e.alloc(8, c["fs"]); self.b288 = e.alloc(32, c["b288"])
        for k in ("ctx", "par", "sctl", "ctrls", "ctrls2", "cache"): e.write(A[k], c[k])
        for k in ("inter", "outer", "show", "finfo", "fpara", "lock", "lockh"): e.write(A[k], c["junk"])
        e.write(A["bank"], u32(c["bank"]))
        if self.ours:
            for k in ("finfo", "fpara"): e.write(A[k], u32(0))      # openimp #2127: ours keeps the two tables; 0 = first session
            if "regtrace_t40_ae_diag" in e.symaddr: e.write(e.symaddr["regtrace_t40_ae_diag"], u32(0))    # a constant 0 outside bring-up builds
            e.write(e.symaddr["t40_ae_ev_live"], b"\0")
        r = e.call(self.fn, c["w"], c["h"]); v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        rd = lambda k, n=4: e.read(A[k], n)
        words = tuple(self.name(struct.unpack("<I", rd(k))[0]) for k in ("inter", "outer", "show", "finfo", "fpara"))
        res = (r.stop, v0, tuple(self.log), words, tuple(e.read(a, n) for a, n in self.bufs), e.read(self.fs, 8), e.read(self.b288, 32),
               rd("ctx", 0x164), rd("par", 480), rd("sctl", 424), rd("bank"))
        own = []                                # the differences on purpose
        for k in ("ctrls", "ctrls2"):
            want = bytearray(c[k])
            if self.ours:
                for i in FLAGS: want[4 * i:4 * i + 4] = bytes(4)
            if rd(k, 164) != bytes(want): own.append("%s block" % k)
        cache = rd("cache", 2600); b = (c["b288"][20] + 1) & 255; img = bytearray(c["cache"]); img[1297] = img[1298] = b
        self.cache_store = cache != c["cache"]
        if cache != c["cache"] and (self.ours or cache != bytes(img)): own.append("ae_cache_init")
        if self.ours and r.stop is None:
            if e.read(e.symaddr["t40_ae_ev_live"], 1) != b"\1": own.append("t40_ae_ev_live not set")
            if self.prints and not self.old: own.append("prints %r" % self.prints[:2])
        return res, own


def norm(res, vendor):                      # the vendor-only 'by value' entry must be (True, True); event 1 name is aliased by OBJ
    log = []
    for x in res[2]:
        if x[0] == "by value":
            if x != ("by value", True, True): log.append(x)
            continue
        if x[0] in ("memset", "memcpy") and isinstance(x[1], int) and x[1] >= 0x7e000000: continue    # --old: stack scratch of the lift
        log.append(x)
    return res[:2] + (tuple(log),) + res[3:]


def gen(rnd):
    ch = rnd.choice; rb = rnd.randbytes
    return {"w": ch([1920, 3840, 0, 0xffff, 0x12345, rnd.randrange(1 << 32)]), "h": ch([1080, 2160, 0, 0xffff, rnd.randrange(1 << 32)]),
            "ctx": rb(0x164), "par": rb(480), "sctl": rb(424), "ctrls": rb(164), "ctrls2": rb(164), "cache": rb(2600), "junk": rb(4),
            "fs": rb(8), "b288": rb(20) + bytes([ch([0, 1, 254, 255, rnd.randrange(256)])]) + rb(11), "fill": rb(17772),
            "bank": ch([0, 0x80, M - 100, rnd.randrange(1 << 32)]), "fail": ch([-1] * 12 + [0, 1, 2, 3, 4]),
            "rv": [ch([0, 0, 1, M, rnd.randrange(1 << 32)]) for _ in range(7)]}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--old", action="store_true")
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1, a.old)
    VA = V.e.symaddr[V.fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == V.fn][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    ran = {}
    for h in () if a.old else HELPERS:           # our helpers: executed instructions
        sz = [s["st_size"] for s in O.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == h]
        if not sz: print("no symbol %s in %s" % (h, a.ours)); print("RESULT: FAIL"); sys.exit(1)
        ran[h] = (set(), sz[0] // 4, O.e.symaddr[h])
    if ran:
        def hook(uc, ad, _sz, _ud):
            for s_, n_, b_ in ran.values():
                if b_ <= ad < b_ + 4 * n_: s_.add(ad)
        O.e.uc.hook_add(UC_HOOK_CODE, hook, None, min(x[2] for x in ran.values()), max(x[2] + 4 * x[1] for x in ran.values()) - 1)
    rnd = random.Random(a.seed); bad = 0; stores = 0; fails = 0
    for k in range(a.n):
        c = gen(rnd); rv, ownv = V.run(c); ro, owno = O.run(c); stores += V.cache_store; fails += rv[0] is not None
        rv = norm(rv, 1); ro = norm(ro, 0)
        if c["fail"] >= 0 and not O.old:        # openimp #2127, on purpose: ours reports a failed allocation before it stores through 0
            if ro[0] is not None or ro[1] != 0xfffffff4 or any("irq_func_set" in str(x[0]) for x in ro[2]) or \
               V.nalloc <= c["fail"]:
                bad += 1; print("MISMATCH case %d fail=%d: ours stop %s v0 %s" % (k, c["fail"], ro[0], ro[1]))
            continue
        if rv != ro or ownv or owno:
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d w=%#x h=%#x fail=%d own vendor %s ours %s" % (k, c["w"], c["h"], c["fail"], ownv, owno))
                for i, (x, y) in enumerate(zip(rv, ro)):
                    if x == y: continue
                    if i == 2:
                        for j in range(max(len(x), len(y))):
                            p = x[j] if j < len(x) else None; q = y[j] if j < len(y) else None
                            if p != q: print("  log[%d] vendor %s\n         ours   %s" % (j, p, q)); break
                    else: print("  field %d differs: vendor %s ours %s" % (i, str(x)[:120], str(y)[:120]))
    n = size // 4; cov = len(seen)
    print("tisp_ae_main_init: %d cases, %d mismatches, vendor instructions run %d/%d, vendor ae_cache_init store in %d cases, %d cases end in a fault on both sides"
          % (a.n, bad, cov, n, stores, fails))
    ok = bad == 0 and cov == n and a.n >= 300 and fails < a.n // 3
    for h, (s_, n_, b_) in ran.items():
        full = len(s_) == n_ or (h == "t40_ae_evlist_diag" and "regtrace_t40_ae_diag" in O.e.symaddr and b_ in s_)
        print("helper %s: %d/%d instructions run: %s" % (h, len(s_), n_, "ok" if full else "NOT RUN")); ok = ok and full
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
