#!/usr/bin/env python3
"""oracle_t40_gsm_1565.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 2000] [--seed 1565]

openimp #1565: the T40 GSM histogram path, stock (tx-isp-t40.ko b311092b, tiziano-gsm.c 0x70798..0x71254) against ours
(a -fno-inline build of tx_isp_t40_recovered.c, tests/t40_recovered_o.sh --noinline) in Unicorn:
  tisp_gsm_main_init, tisp_gsm_sec_init, tisp_gsm_single_get_hist, tisp_gsm_dual_get_hist, tisp_gsm_interrupt_hist,
  tisp_gsm_main_long_process_api, tisp_gsm_sec_long_process_api, tisp_gsm_main_process, tisp_gsm_sec_process.
The register accessors, event/IRQ registration, event push and the spinlock wrappers are trapped on both sides and
logged (register address/value, lock object by symbol name, callback by symbol name, pushed channel + event id);
system_reg_read returns per-case values (ready flags, 256 random RAM words per bank).  fix_point_mult2 / fix_point_div
run for real (div64_u64 emulated).  Compared: return value, call log, st{Main,Sec}GsmInterOri, pst{Main,Sec}GsmOri and
the 0x41c-byte work / last tables (in-object bytes only: the stock copies 16 bytes at +0x414 and so writes 8 bytes
past both tables, ours copies the 8 in-object bytes).  Every stock instruction of the nine functions must execute.
Exit 0 = all equal + full cover.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, _ret64
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA, \
    UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_V1

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1565)
a = ap.parse_args()

FNS = ("tisp_gsm_main_init", "tisp_gsm_sec_init", "tisp_gsm_single_get_hist", "tisp_gsm_dual_get_hist",
       "tisp_gsm_interrupt_hist", "tisp_gsm_main_long_process_api", "tisp_gsm_sec_long_process_api",
       "tisp_gsm_main_process", "tisp_gsm_sec_process")
NAMED = ("pstMainGsmOri", "pstSecGsmOri", "stMainGsmInterOri", "stSecGsmInterOri", "main_gsm_slock_hist",
         "sec_gsm_slock_hist", "tisp_gsm_main_process", "tisp_gsm_sec_process", "tisp_gsm_interrupt_hist")
HIST = 0x41c
RAM = (0x501a8, 0x501b8)


def div64(e):
    n = e.get_reg(UC_MIPS_REG_A0) | e.get_reg(UC_MIPS_REG_A1) << 32
    d = e.get_reg(UC_MIPS_REG_A2) | e.get_reg(UC_MIPS_REG_A3) << 32
    e.log.append(("div0",)) if d == 0 else None
    return _ret64(n // d if d else 0)


def setup(path, trap_lp=False):
    e = KoEmu(path, hle={"div64_u64": div64}, max_insns=400000)
    e.log = []; e.rd = {}; e.ram = {}
    for n in FNS + NAMED + ("tisp_par_info", "tisp_gsm_main_hist", "tisp_gsm_sec_hist", "tisp_gsm_main_hist_last",
                            "tisp_gsm_sec_hist_last"):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    rev = {e.addr(n): n for n in NAMED}
    nm = lambda v: rev.get(v, "%#x" % v)
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])

    def rd(e):
        r = A(0); e.log.append(("r", r))
        if r in e.ram:
            q = e.ram[r]; return q.pop(0) if q else 0
        return e.rd.get(r, 0)
    traps = {
        "system_reg_read": rd,
        "system_reg_write": lambda e: e.log.append(("w", A(0), A(1))) or 0,
        "tisp_event_push": lambda e: e.log.append(("push", A(0), struct.unpack("<I", e.read(A(1) + 8, 4))[0])) or 0,
        "tisp_event_set_cb": lambda e: e.log.append(("cb", A(0), A(1), nm(A(2)))) or 0,
        "system_irq_func_set": lambda e: e.log.append(("irq", A(0), nm(A(1)))) or 0,
        "private_spin_lock_init": lambda e: e.log.append(("lockinit", nm(A(0)))) or 0,
        "__private_spin_lock_irqsave": lambda e: e.log.append(("lock", nm(A(0)))) or 0,
        "private_spin_unlock_irqrestore": lambda e: e.log.append(("unlock", nm(A(0)))) or 0,
    }
    if trap_lp:
        for f in ("tisp_gsm_main_long_process_api", "tisp_gsm_sec_long_process_api"):
            traps[f] = (lambda f: lambda e: e.log.append((f, nm(A(0)))) or 0)(f)
    at = {}
    for n, f in traps.items():
        if n in e.symaddr: at[e.symaddr[n]] = f
        else: e.hle[n] = f
    def hook(uc, addr, size, ud, e=e):
        f = at.get(addr)
        if f is None: return
        v = f(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_V1, 0)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    e.nm = nm
    return e


st, ou = setup(a.stock), setup(a.ours)
stp, oup = setup(a.stock, True), setup(a.ours, True)
covered = set(); ranges = {}
for f in FNS:
    sym = [s for s in st.elf.get_section_by_name(".symtab").iter_symbols() if s.name == f][0]
    lo = st.addr(f); ranges[f] = (lo, sym["st_size"])
    for e in (st, stp):
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=lo, end=lo + sym["st_size"] - 1)
rnd = random.Random(a.seed)
R8, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(32))
TAB = ("tisp_gsm_main_hist", "tisp_gsm_sec_hist", "tisp_gsm_main_hist_last", "tisp_gsm_sec_hist_last")


def ready(): return rnd.choice([1, 1, 1, 0, 2, 0xffffffff, R32()])


def bins(kind):
    if kind == 0: return [0] * 256
    if kind == 1: return [rnd.choice([0, 0, 1, 2, R8()]) for _ in range(256)]
    if kind == 2: return [R32() for _ in range(256)]                       # u32 wrap of the sums
    if kind == 3: return [rnd.getrandbits(22) for _ in range(256)]           # real hardware range
    b = [0] * 256; b[rnd.randrange(256)] = rnd.choice([1, 0xffff, R32()]); return b


def edges():
    k = rnd.randrange(5)
    if k == 0: return bytes([0x0d, 0x40, 0x90, 0xc0])                        # vendor default
    if k == 1: return bytes(sorted(R8() for _ in range(4)))
    if k == 2: return bytes([rnd.choice([0, 255, R8()]) for _ in range(4)])
    if k == 3: v = R8(); return bytes([v] * 4)
    return bytes(R8() for _ in range(4))


def gen():
    c = {"par": rnd.choice([0, 1, 1, 2, R32()]), "rd": {0x1b004: ready(), 0x1b044: ready()},
         "ram": {r: [R32() for _ in range(256)] for r in RAM},
         "ori": {n: struct.pack("<256I", *bins(rnd.randrange(5))) for n in ("stMainGsmInterOri", "stSecGsmInterOri")},
         "tab": {}}
    for t in TAB:
        b = bytearray(R8() for _ in range(HIST)); b[0x414:0x418] = edges(); c["tab"][t] = bytes(b)
    c["sec"] = rnd.choice([0, 1, 1, 2, 0xffffffff])
    return c


def prep(e, c):
    e.log = []; e.rd = dict(c["rd"]); e.ram = {k: list(v) for k, v in c["ram"].items()}
    e.write(e.addr("tisp_par_info") + 456, struct.pack("<I", c["par"]))
    for n, v in c["ori"].items(): e.write(e.addr(n), v)
    for n, v in c["tab"].items(): e.write(e.addr(n), v)
    e.write(e.addr("pstMainGsmOri"), struct.pack("<I", e.addr("stMainGsmInterOri")))
    e.write(e.addr("pstSecGsmOri"), struct.pack("<I", e.addr("stSecGsmInterOri")))


def state(e, r):
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    p = lambda n: e.nm(struct.unpack("<I", e.read(e.addr(n), 4))[0])
    return [r.v0, list(e.log), p("pstMainGsmOri"), p("pstSecGsmOri")] + \
        [e.read(e.addr(n), 1024) for n in ("stMainGsmInterOri", "stSecGsmInterOri")] + [e.read(e.addr(t), HIST) for t in TAB]


NAMES = ["ret", "calls", "pstMain", "pstSec", "stMainInter", "stSecInter"] + list(TAB)


def run(e, fn, c):
    prep(e, c)
    if fn in ("tisp_gsm_main_init", "tisp_gsm_sec_init"):
        e.write(e.addr("pstMainGsmOri"), b"\0" * 4); e.write(e.addr("pstSecGsmOri"), b"\0" * 4)
    args = ()
    if fn in ("tisp_gsm_single_get_hist", "tisp_gsm_main_long_process_api"): args = (e.addr("pstMainGsmOri"),)
    elif fn == "tisp_gsm_sec_long_process_api": args = (e.addr("pstSecGsmOri"),)
    elif fn == "tisp_gsm_dual_get_hist":
        args = (e.addr("pstSecGsmOri" if c["sec"] else "pstMainGsmOri"), c["sec"])
    return state(e, e.call(fn, *args))


bad = 0; per = {}
for k in range(a.n):
    c = gen()
    for fn in FNS:
        pair = (stp, oup) if fn in ("tisp_gsm_main_process", "tisp_gsm_sec_process") else (st, ou)
        if fn in ("tisp_gsm_main_init", "tisp_gsm_sec_init", "tisp_gsm_main_process", "tisp_gsm_sec_process") and k >= 50:
            continue
        rs, ro = run(pair[0], fn, c), run(pair[1], fn, c)
        if fn == "tisp_gsm_sec_long_process_api" and rs[0] != "STOP":
            # stock: 8 bytes of the +0x414 copy land in the next object (b311092b: tisp_gsm_main_hist_last 0..7);
            # ours must leave them as they were
            i = NAMES.index("tisp_gsm_main_hist_last"); rs[i] = c["tab"]["tisp_gsm_main_hist_last"][:8] + rs[i][8:]
        per[fn] = per.get(fn, 0) + 1
        if rs != ro:
            bad += 1
            if bad <= 8:
                if rs[0] == "STOP" or ro[0] == "STOP": print("MISMATCH %s case %d: stock=%s ours=%s" % (fn, k, rs[:3], ro[:3])); continue
                d = []
                for i, n in enumerate(NAMES):
                    if rs[i] != ro[i]:
                        if isinstance(rs[i], bytes):
                            d.append("%s@%s" % (n, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in range(len(rs[i])) if rs[i][o] != ro[i][o])[:100]))
                        elif n == "calls":
                            j = next((j for j in range(min(len(rs[i]), len(ro[i]))) if rs[i][j] != ro[i][j]), min(len(rs[i]), len(ro[i])))
                            d.append("calls[%d] %s / %s (len %d/%d)" % (j, rs[i][j:j + 2], ro[i][j:j + 2], len(rs[i]), len(ro[i])))
                        else: d.append("%s %s / %s" % (n, rs[i], ro[i]))
                print("MISMATCH %s case %d: %s" % (fn, k, "; ".join(d)))
miss = []
for f, (lo, sz) in ranges.items():
    miss += ["%s+%#x" % (f, m - lo) for m in range(lo, lo + sz, 4) if m not in covered]
tot = sum(sz // 4 for lo, sz in ranges.values())
print("oracle_t40_gsm_1565: %d calls over %d functions, %d mismatches, stock coverage %d/%d insns%s" % (
    sum(per.values()), len(per), bad, tot - len(miss), tot, "" if not miss else " missing " + ",".join(miss[:12])))
sys.exit(1 if bad or miss else 0)
