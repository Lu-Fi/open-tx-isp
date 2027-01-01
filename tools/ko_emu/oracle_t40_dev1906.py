#!/usr/bin/env python3
"""oracle_t40_dev1906.py STOCK_T40_KO OURS_NOINL_O [--n 300] [--only case,..] [--show K]

openimp #1906: T40 functions whose automatic oracle said DEVIATION because the generated state was not usable (NULL
tables, a missing return convention, the address of a local symbol).  Stock tx-isp-t40.ko vs our -fno-inline object in
Unicorn on a valid state in KSEG0:
  waitq   private_init_waitqueue_head: queue and name string (only the address of the local lockdep key differs)
  regmap  tisp_reg_map_set: value written, MDNS / LCE hooks, return 0 (ours refuses addresses outside the ISP window)
  fcount  tisp_push_frame_count: 64-bit counter of both sensors with carry
  evinit  tisp_event_init: free list of 60 nodes in stock order, empty used list, one wait queue and one lock init;
          a second call (ours, on purpose) keeps the queue and the node the event thread holds
  gibir   tisp_gib_interp_by_ir: result block, return value, both sensors, mode, forced or not
  gauss   func_gauss_local: 24 weights, parameter cache (sensor 0: ours never sets up a second ADR block)
  bcshct  tisp_bcsh_ct_update: the three steps, then the six CT matrix registers
  wdrirq / wdrinit  tisp_wdr_main_interrupt_static, tisp_wdr_main_init (no caller in our driver yet): return 1, block sizes,
          hooks irq 11 / event 15
  vicidx  tx_isp_vic_index_cal: slot, selector / mux words, number of error lines
  fdwait  isp_frame_done_wait: return value, counter copy, sleeps.  A frame does what the wakeup of both modules does:
          count + 1, flag = 1.  The VIC leg starts from a cleared VIC flag, which stock does not clear (#1458).  Ours waits for
          the count and leaves the flag alone (#2717): checked, and a second waiter that clears the flag must not take the frame
Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UcError
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1

M = 0xffffffff
LOW, KS0, WIN = 0x01000000, 0x81000000, 0x40000
OBJ, OBJ2, OBJ3 = KS0 + 0x1000, KS0 + 0x8000, KS0 + 0x10000
A = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)
W = lambda *w: struct.pack("<%dI" % len(w), *[x & M for x in w])


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.log = []; self.rv = {}
        e.uc.mem_map(LOW, WIN)
        self.img = [(b, bytes(e.uc.mem_read(b, e.elf.get_section(i)["sh_size"]))) for i, b in e.secbase.items()
                    if e.elf.get_section(i)["sh_flags"] & 1 and e.elf.get_section(i)["sh_size"]]
        for n in ("isp_printf", "printk", "_raw_spin_lock_irqsave", "_raw_spin_unlock_irqrestore"): self.trap(n)
    def trap(self, name, fn=None):
        e = self.e
        def h(emu):
            r = fn(*[emu.get_reg(x) for x in A]) if fn else 0
            return ((r if isinstance(r, int) else 0) & M, emu.get_reg(UC_MIPS_REG_V1))
        e.hle[name] = h
        if name in e.symaddr: e.stubname[e.symaddr[name]] = name
    def logged(self, name, *idx):
        self.trap(name, lambda *a: (self.log.append((name,) + tuple(a[i] for i in idx)), self.rv.get(name, 0))[1])
    def sec(self, name, off): return [b for i, b in self.e.secbase.items() if self.e.elf.get_section(i).name == name][0] + off
    def at(self, stock, ours):
        """one object on both sides: stock (section, offset) or symbol, ours symbol"""
        if self.ours: return self.e.addr(ours)
        return self.e.addr(stock) if isinstance(stock, str) else self.sec(*stock)
    def reset(self):
        for b, d in self.img: self.e.uc.mem_write(b, d)
        self.e.write(KS0, b"\0" * WIN); self.log = []; self.rv = {}
    def w(self, a, *v): self.e.write(a, W(*v))
    def r(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))
    def call(self, fn, *a, stack=()):
        r = self.e.call(fn, *a, stack_args=stack)
        if r.stop: raise RuntimeError("%s %s stopped: %s" % ("ours" if self.ours else "stock", fn, r.stop))
        return r.v0


def waitq(s, q):
    s.trap("__init_waitqueue_head", lambda a, b, c, d: s.log.append((a, s.e.read(b, 28).split(b"\0")[0])))
    s.call("private_init_waitqueue_head", OBJ + 16 * q.randrange(9)); return s.log

def regmap(s, q):
    v, reg = q.randrange(2), q.choice((0x40, 0x44, 0x40, 0x44, q.randrange(0x40000) << 2 & 0xffffc)); regs = {reg: q.getrandbits(32)}
    val = regs[reg] ^ q.choice((0, 0x2000, 0x200000, 0x80, 0x200080, q.getrandbits(32)))
    s.w(OBJ, *[q.getrandbits(32) for _ in range(4)], 0x13300000 + reg, val)
    s.trap("system_reg_read", lambda a, *_: (s.log.append(("rd", a)), regs.get(a, 0))[1])
    s.trap("system_reg_write", lambda a, b, *_: s.log.append(("wr", a, b)))
    for n in ("tisp_mdns_start", "tisp_mdns_reg_trig", "tisp_lce_clear_stat_ram", "tisp_lce_top_change_state"): s.rv[n] = q.getrandbits(32); s.logged(n, 0)
    return s.call("tisp_reg_map_set", v, OBJ), s.log

def fcount(s, q):
    a = s.at((".bss", 6792), "t40_tisp_frame_count"); v = [q.choice((0, 5, M, M - 1, q.getrandbits(32))) for _ in range(4)]; s.w(a, *v); b = q.randrange(2)
    return s.call("tisp_push_frame_count", b), s.r(a, 4)

STRIDE, NN = 2912, 60
def evlist(s, ch):
    """(free, used) as node numbers in list order"""
    if s.ours:
        base = s.e.addr("regtrace_tisp_events") + ch * ((s.e.elf.get_section_by_name(".symtab").get_symbol_by_name("regtrace_tisp_events")[0]["st_size"]) // 2)
        nodes = base + 116; heads = (base + 20, base + 68)
    else:
        base = s.sec(".bss", 7104) + ch * STRIDE; nodes = base + 16; heads = (base + 2904, base + 2896)
    out = []
    for h in heads:
        l, p, prev = [], s.r(h)[0], h
        while p != h and len(l) < 99:
            assert s.r(p + 4)[0] == prev, "back link"
            l.append((p - nodes) // 48); assert (p - nodes) % 48 == 0; prev, p = p, s.r(p)[0]
        assert s.r(h + 4)[0] == prev; out.append(l)
    return out, nodes, heads

def evinit(s, q):
    ch = q.randrange(2)
    for n in ("__init_waitqueue_head", "private_spin_lock_init"): s.logged(n)
    if s.ours: s.w(s.e.addr("regtrace_tisp_events"), 0)
    ret = s.call("tisp_event_init", ch); l, nodes, heads = evlist(s, ch)
    wq = [x for x in s.log if x[0] == "__init_waitqueue_head"]
    if s.ours:                                        # second stream start: two nodes queued, one held by the event thread
        n = lambda i: nodes + 48 * i
        s.w(heads[0], n(3), n(59)); s.w(n(3) + 4, heads[0]); s.w(heads[1], n(1), n(2)); s.w(n(1), n(2), heads[1]); s.w(n(2), heads[1], n(1))
        s.w(n(0), 0x100, 0x200); s.log = []; r2 = s.call("tisp_event_init", ch); m = evlist(s, ch)[0]
        assert r2 == 0 and m == [list(range(3, 60)) + [1, 2], []] and not s.log and s.r(n(0), 2) == (0x100, 0x200), "second call"
    return ret, l, len(wq)

def gibir(s, q):
    i = q.randrange(2); th = sorted(q.randrange(65536) for _ in range(4)) if q.randrange(4) else [q.randrange(9) for _ in range(4)]
    tool = bytearray(q.randrange(256) for _ in range(1100)); struct.pack_into("<4H", tool, 150, *th)
    ir = max(0, q.choice(th) + q.choice((-1, 0, 1, q.randrange(3000)))); old = q.choice((ir, 1024, q.randrange(70000)))
    s.e.write(OBJ, bytes(tool)); s.e.write(OBJ2, b"\xa5" * 400)
    s.w(s.at((".bss", 16792 if i else 16796), "gib_seco_tool_para" if i else "gib_main_tool_para"), OBJ)
    s.w(s.at((".bss", 16784 if i else 16788), "gib_seco_real_para" if i else "gib_main_real_para"), OBJ2)
    s.e.write(s.at((".bss", 16800), "t40_gib_ir_mode") + i, bytes([q.randrange(5) and 1])); s.w(s.at((".data", 0x30000 - 16512), "gib_IR") + 4 * i, old)
    return s.call("tisp_gib_interp_by_ir", i, 7, ir, 9, stack=(q.randrange(2),)), s.e.read(OBJ2, 400), s.e.read(OBJ, 1100), s.r(s.at((".data", 0x30000 - 16512), "gib_IR"), 2)

def gauss(s, q):
    c = 0; s.w(s.at((".bss", 17848), "adr_main_soft_para"), OBJ); s.w(OBJ + 136, OBJ2); s.w(OBJ + 0, 0)
    out = []
    for _ in range(2):
        p = [q.choice((q.randrange(-32768, 32768), q.randrange(1100))), q.randrange(-20, 230), q.randrange(-20, 350), q.randrange(-1, 7)]
        s.e.write(OBJ2 + 12, struct.pack("<4h", *p)); s.call("func_gauss_local", OBJ3, c); out.append(s.r(OBJ3, 24))
    s.call("func_gauss_local", OBJ3 + 0x100, c)       # same parameters: nothing is written
    return out, s.r(OBJ3 + 0x100, 24), s.e.read(s.at("adr_gauss_old", "t40_adr_gauss_old"), 8)

def bcshct(s, q):
    s.w(OBJ + 40, OBJ2); s.w(OBJ2, *[q.randrange(0x4000) if q.randrange(9) else q.getrandbits(32) for _ in range(9)])
    for n in ("tisp_bcsh_Tccm_Comp2Orig", "tisp_bcsh_ct_interpolation", "tisp_bcsh_Tccm_RGB2YUV"): s.logged(n, 0)
    s.logged("system_reg_write", 0, 1); s.call("tisp_bcsh_ct_update", OBJ, q.choice((0, 1, 1, 7))); return s.log

def vicidx(s, q):
    s.e.write(OBJ, bytes(q.randrange(256) for _ in range(0x500))); s.w(OBJ + 788, q.choice((1, 2, 3, 0, 9)))
    for i in range(3):
        s.w(OBJ + 564 + 4 * i, q.choice((0, 1, 1))); a = OBJ2 + 0x100 * i
        s.w(OBJ + 328 + 96 * i, a); s.w(a + 20, q.choice((1, 1, 2))); s.e.write(a + 40, bytes([q.choice((0, 1, 1, 2))]))
    s.trap("isp_printf", lambda *_: s.log.append(1))
    return s.call("tx_isp_vic_index_cal", OBJ, q.randrange(3)), s.e.read(OBJ, 0x500), len(s.log)

def fdwait(s, q, steal=False):
    state = q.getstate(); vic, bank, tmo, wake, sig = q.randrange(2), q.randrange(2), q.choice((0, 1, 7, 50)), q.randrange(1, 5), q.randrange(4) == 0
    f = "vic_frame_done_" if vic else "frame_done_"; cond = f + ("cond_sec" if bank else "cond"); st = dict(n=0, left=tmo)
    old = 0 if vic else q.randrange(2); s.w(s.e.addr(cond), old); cnt = s.e.addr(f + "cnt"); s.w(cnt, *[q.getrandbits(32) for _ in range(4)])
    def sleep(t, *_):
        st["n"] += 1
        if st["n"] == wake:
            a = cnt + 8 * bank; n = (s.r(a)[0] | s.r(a + 4)[0] << 32) + 1; s.w(a, n, n >> 32); s.w(s.e.addr(cond), 0 if steal else 1)
        return max(0, t - 2)
    s.trap("schedule_timeout", sleep); s.trap("prepare_to_wait_event", lambda *_: -512 if sig and st["n"] else 0)
    s.logged("finish_wait"); ret = s.call("isp_frame_done_wait", bank, tmo, OBJ, vic); res = ret, s.r(OBJ, 2), st["n"], len(s.log); flag = s.r(s.e.addr(cond))[0]
    if steal: return res
    assert flag == (1 if st["n"] >= wake else old if s.ours else 0), "flag"
    if s.ours:
        q.setstate(state); s.reset(); assert fdwait(s, q, True) == res, "frame taken by a second waiter"
    return res

def wdrirq(s, q):
    bank = q.randrange(4); s.trap("system_reg_read", lambda a, *_: (s.log.append(a), bank)[1]); s.w(s.at("tispinfo", "tispinfo") + 84, OBJ)
    for n in ("private_dma_cache_sync", "tisp_wdr_get_data"): s.logged(n, 0, 1, *((2, 3) if n[0] == "p" else ()))
    s.trap("tisp_event_push", lambda a, b, *_: s.log.append(("event", a, s.r(b + 8)[0])))
    return s.call("tisp_wdr_main_interrupt_static"), s.log

HIST = ("tool_para", "used_para", "hist_R0", "hist_G0", "hist_B0", "hist_R1", "hist_G1", "hist_B1")
def wdrinit(s, q):
    w, h = q.randrange(64, 4096), q.randrange(64, 2400); st = [OBJ3]
    def alloc(n, *_):
        a = st[0]; st[0] += (n + 63) & ~63; s.log.append(("alloc", n)); s.e.write(a, b"\xa5" * n); return a
    s.trap("private_kmalloc", alloc)
    b = q.randrange(256), q.randrange(256)
    s.trap("tisp_wdr_params_tool_refresh", lambda a, *_: (s.log.append(("tool", a)), s.e.write(OBJ3 + 1313, bytes(b))))
    for n in ("tisp_wdr_process_init", "tisp_wdr_params_used_refresh", "tisp_wdr_default_reg_refresh", "tisp_wdr_direct_reg_refresh",
              "tisp_wdr_softout_reg_refresh", "tisp_wdr_frame_out"): s.logged(n, *(() if n.endswith("s_init") else (0,)))
    s.logged("system_reg_write", 0, 1); fn = {s.e.addr(n): n for n in ("tisp_wdr_main_interrupt_static", "tisp_wdr_main_process")}
    s.trap("system_irq_func_set", lambda a, f, *_: s.log.append(("irq", a, fn.get(f))))
    s.trap("tisp_event_set_cb", lambda a, e, f, *_: s.log.append(("cb", a, e, fn.get(f))))
    s.call("tisp_wdr_main_init", w, h)
    ptr = [s.r(s.at((".bss", o), "main_wdr_" + n))[0] for o, n in zip((17064, 17056, 17048, 17044, 17040, 17036, 17032, 17028), HIST)]
    flags = s.e.read(s.at((".bss", 16932), "deghost_en"), 1)
    return s.log, ptr, flags, s.e.read(OBJ3, 2668 + 63 & ~63), s.e.read(ptr[1], 13980)

CASES = dict(wdrirq=wdrirq, wdrinit=wdrinit, waitq=waitq, regmap=regmap, fcount=fcount, evinit=evinit, gibir=gibir, gauss=gauss, bcshct=bcshct, vicidx=vicidx, fdwait=fdwait)

def first(a, b):
    """the first differing part of two results, for the report"""
    while type(a) is type(b) and isinstance(a, (list, tuple)) and len(a) == len(b):
        a, b = next((x, y) for x, y in zip(a, b) if x != y)
    if isinstance(a, bytes) and isinstance(b, bytes):
        k = next((k for k in range(min(len(a), len(b))) if a[k] != b[k]), 0); return "+%#x %s" % (k, a[k:k + 16].hex()), "+%#x %s" % (k, b[k:k + 16].hex())
    return a, b

def first(a, b):
    """the first differing part of two results, for the report"""
    while type(a) is type(b) and isinstance(a, (list, tuple)) and len(a) == len(b):
        a, b = next((x, y) for x, y in zip(a, b) if x != y)
    if isinstance(a, bytes) and isinstance(b, bytes):
        k = next((k for k in range(min(len(a), len(b))) if a[k] != b[k]), 0); return "+%#x %s" % (k, a[k:k + 16].hex()), "+%#x %s" % (k, b[k:k + 16].hex())
    return a, b

def sites(e, fn):
    """addresses of the calls and non-stack stores of one function (instruction mutants: replaced by a nop)"""
    sz = [y["st_size"] for y in e.elf.get_section_by_name(".symtab").get_symbol_by_name(fn) if y["st_size"]][0]; a = e.symaddr[fn]
    ws = struct.unpack("<%dI" % (sz // 4), e.uc.mem_read(a, sz & ~3))
    return [a + 4 * i for i, w in enumerate(ws) if (w >> 26 in (0x28, 0x29, 0x2b) and w >> 21 & 31 != 29) or w >> 26 == 3 or (w >> 26 == 0 and w & 63 == 9)]


FN = dict(waitq="private_init_waitqueue_head", regmap="tisp_reg_map_set", fcount="tisp_push_frame_count", evinit="tisp_event_init", gibir="tisp_gib_interp_by_ir",
          gauss="func_gauss_local", bcshct="tisp_bcsh_ct_update", vicidx="tx_isp_vic_index_cal", fdwait="isp_frame_done_wait",
          wdrirq="tisp_wdr_main_interrupt_static", wdrinit="tisp_wdr_main_init")

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=300)
    ap.add_argument("--only"); ap.add_argument("--mutants", type=int, default=0); ap.add_argument("--show", type=int, default=2); ap.add_argument("--seed", type=int, default=1906)
    o = ap.parse_args(); V, O = Side(o.stock, 0), Side(o.ours, 1); bad = 0
    for name in (o.only.split(",") if o.only else CASES):
        keep = [dict(x.e.stubname) for x in (V, O)]
        def one(s, i):
            s.reset()
            try: return CASES[name](s, random.Random("%d %s %d" % (o.seed, name, i)))
            except (RuntimeError, AssertionError, KeyError, UcError) as ex: return "%s: %s" % (type(ex).__name__, ex)
        fails, ref = 0, []
        for i in range(o.n):
            res = [one(V, i), one(O, i)]; ref.append(res[0])
            if res[0] != res[1] or isinstance(res[0], str):
                fails += 1
                if fails <= o.show: print("   %s %d\n     stock %.260s\n     ours  %.260s" % (name, i, *first(*res)))
        if o.mutants and not fails:
            at = sites(O.e, FN[name]); at = random.Random(o.seed).sample(at, min(len(at), o.mutants)); alive = []
            for a in at:
                w = bytes(O.e.uc.mem_read(a, 4)); O.e.uc.mem_write(a, bytes(4)); O.e.uc.ctl_remove_cache(a, a + 4)
                if all(one(O, i) == ref[i] for i in range(min(o.n, 60))): alive.append("+%#x" % (a - O.e.symaddr[FN[name]]))
                O.e.uc.mem_write(a, w); O.e.uc.ctl_remove_cache(a, a + 4)
            print("%s: mutants %d of %d killed, alive: %s" % (name, len(at) - len(alive), len(at), " ".join(alive) or "-"))
        for x, k in zip((V, O), keep): x.e.stubname.clear(); x.e.stubname.update(k)
        print("%s: %d cases %d mismatches" % (name, o.n, fails)); bad += fails
    return 1 if bad else 0

if __name__ == "__main__": sys.exit(main())
