#!/usr/bin/env python3
"""gen_t40_gsm_1565.py STOCK_T40_KO [N] > tests/t40_gsm_1565/expected.txt

openimp #1565: frozen stock results for the host guard tests/t40_gsm_1565.sh.  Runs the stock (tx-isp-t40.ko b311092b)
GSM functions in Unicorn (tools/ko_emu) on cases drawn from a xorshift32 stream that tests/t40_gsm_1565/host.c draws
identically, and prints one FNV-1a hash per case over the call log, the return values (after the log of that call) and
the tables (see host.c for the encoding).
Line 1: "init <hash>" (tisp_gsm_main_init + tisp_gsm_sec_init), then "<seed> <hash>".  Only hashes are stored.
"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
from ko_emu import KoEmu, _ret64
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA, \
    UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff
class X:
    def __init__(s, seed): s.x = seed or 1
    def n(s):
        x = s.x; x ^= (x << 13) & M; x ^= x >> 17; x ^= (x << 5) & M; s.x = x; return x
class H:
    def __init__(s): s.h = 0x811c9dc5
    def b(s, data):
        for c in data: s.h = ((s.h ^ c) * 0x01000193) & M
    def w(s, *ws):
        for v in ws: s.b(struct.pack("<I", v & M))

e = KoEmu(sys.argv[1], max_insns=400000)
N = int(sys.argv[2]) if len(sys.argv) > 2 else 600
A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
FID = {e.addr("tisp_gsm_main_process"): 1, e.addr("tisp_gsm_sec_process"): 2, e.addr("tisp_gsm_interrupt_hist"): 3}
LID = {e.addr("main_gsm_slock_hist"): 1, e.addr("sec_gsm_slock_hist"): 2}
e.log = []; e.ram = {}; e.rd = {}
def rd(e):
    r = A(0); e.log += [1, r]
    if r in e.ram: return e.ram[r].pop(0)
    return e.rd.get(r, 0)
def div64(e):
    n = A(0) | A(1) << 32; d = A(2) | A(3) << 32; return _ret64(n // d if d else 0)
e.hle["div64_u64"] = div64
traps = {"system_reg_read": rd,
         "system_reg_write": lambda e: (e.log.extend([2, A(0), A(1)]), 0)[1],
         "tisp_event_push": lambda e: (e.log.extend([3, A(0), struct.unpack("<I", e.read(A(1) + 8, 4))[0]]), 0)[1],
         "tisp_event_set_cb": lambda e: (e.log.extend([4, A(0), A(1), FID.get(A(2), 0xff)]), 0)[1],
         "system_irq_func_set": lambda e: (e.log.extend([5, A(0), FID.get(A(1), 0xff)]), 0)[1],
         "private_spin_lock_init": lambda e: (e.log.extend([6, LID.get(A(0), 0xff)]), 0)[1],
         "__private_spin_lock_irqsave": lambda e: (e.log.extend([7, LID.get(A(0), 0xff)]), 0)[1],
         "private_spin_unlock_irqrestore": lambda e: (e.log.extend([8, LID.get(A(0), 0xff)]), 0)[1]}
at = {e.addr(n): f for n, f in traps.items()}
def hook(uc, addr, size, ud):
    f = at.get(addr)
    if f is None: return
    v = f(e); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_V1, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
def call(fn, *args):
    r = e.call(fn, *args)
    if r.stop or e.unmapped: sys.exit("gen_t40_gsm_1565: %s stopped: %s %s" % (fn, r.stop, e.unmapped))
    return r.v0

h = H(); e.log = []
call("tisp_gsm_main_init"); call("tisp_gsm_sec_init")
ptr = lambda n: struct.unpack("<I", e.read(e.addr(n), 4))[0]
h.w(*e.log); h.w(ptr("pstMainGsmOri") == e.addr("stMainGsmInterOri"), ptr("pstSecGsmOri") == e.addr("stSecGsmInterOri"))
print("init %08x" % h.h)
TAB = ("tisp_gsm_main_hist", "tisp_gsm_sec_hist", "tisp_gsm_main_hist_last", "tisp_gsm_sec_hist_last")
for k in range(N):
    seed = 0x9e3779b9 * (k + 1) & M; x = X(seed)
    v = x.n() % 4; par = v if v < 3 else x.n()
    def ready():
        return 1 if x.n() % 4 else x.n() % 3
    e.rd = {0x1b004: ready(), 0x1b044: ready()}
    ram = {0x501a8: [x.n() for _ in range(256)], 0x501b8: [x.n() for _ in range(256)]}
    for n in ("stMainGsmInterOri", "stSecGsmInterOri"):
        kind = x.n() % 4
        b = [0 if kind == 0 else (lambda r: (r & 0xff, r, r & 0x3fffff)[kind - 1])(x.n()) for _ in range(256)]
        e.write(e.addr(n), struct.pack("<256I", *b))
    for t in TAB:
        b = bytearray(x.n() & 0xff for _ in range(0x41c)); kind = x.n() % 3
        if kind == 0: b[0x414:0x418] = bytes([0x0d, 0x40, 0x90, 0xc0])
        elif kind == 1: b[0x414:0x418] = bytes(x.n() & 0xff for _ in range(4))
        else:
            v = x.n() & 0xff
            for j in range(4): b[0x414 + j] = v; v = min(255, v + x.n() % 64)
        e.write(e.addr(t), bytes(b))
    e.write(e.addr("tisp_par_info") + 456, struct.pack("<I", par))
    h = H()
    e.ram = {r: list(q) for r, q in ram.items()}; e.log = []
    r = call("tisp_gsm_interrupt_hist"); h.w(*e.log); h.w(r)
    h.b(e.read(e.addr("stMainGsmInterOri"), 1024)); h.b(e.read(e.addr("stSecGsmInterOri"), 1024))
    e.log = []; r = call("tisp_gsm_main_long_process_api", e.addr("pstMainGsmOri")); h.w(*e.log); h.w(r)
    h.b(e.read(e.addr("tisp_gsm_main_hist"), 0x41c)); h.b(e.read(e.addr("tisp_gsm_main_hist_last"), 0x41c))
    e.log = []; r = call("tisp_gsm_sec_long_process_api", e.addr("pstSecGsmOri")); h.w(*e.log); h.w(r)
    h.b(e.read(e.addr("tisp_gsm_sec_hist"), 0x41c)); h.b(e.read(e.addr("tisp_gsm_sec_hist_last"), 0x41c))
    e.ram = {r: list(q) for r, q in ram.items()}; e.log = []
    r = call("tisp_gsm_dual_get_hist", e.addr("pstSecGsmOri"), 1); h.w(*e.log); h.w(r)
    h.b(e.read(e.addr("stSecGsmInterOri"), 1024))
    print("%08x %08x" % (seed, h.h))
