#!/usr/bin/env python3
"""oracle_t40_ho1224.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 400] [--seed 1224] [--only KEY[,KEY]] [--mutants K] [--list]

Hand oracles for T40 functions the 2026-12-24 re-validation could not prove automatically (openimp #1820): the stock
tx-isp-t40.ko against ours (tests/t40_recovered_o.sh --noinline) in Unicorn.  Each function gets VALID object graphs
(the automatic specs faulted on random pointers), every kernel callee is answered here with a planned result and
logged with its arguments, printed lines are logged as rendered text.  Compared per case: stop reason, return value,
ordered callee log, all objects after the call.  Pointers into the module are compared by symbol name (the two
modules are laid out differently), stack pointers as "stack".
--mutants K: K single-instruction mutants of OUR function (mutate_insn.py) must make the comparison fail.  A function
with several rows (one per switch setting, "modes") is mutated once per row, judged over the cases of all its rows: code
of one setting never runs in the other.  Every survivor is red.  Rows with "allmut" run every mutant, not a sample of K.
Coverage: vendor instructions run.  Nothing of the vendor module is stored here.
Functions that deviate from stock carry their issue number, are left out of the default set and are run with --only
(the proof for the fix); --list shows both groups.  --loose (triage, exit code 3) leaves printed lines and lock names
out, --show K prints both callee logs of case K.
"""
import argparse, bisect, os, random, re, resource, signal, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, BASE, STACK_TOP, STACK_SZ, HEAP
from mutate_insn import sites
from elftools.elf.relocation import RelocationSection
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FP = 0x71000000         # FP: page of function-pointer targets (callbacks stored in objects)
OWN = "tx_isp_t40_recovered: "          # our own diagnostic lines (no stock counterpart): not part of the comparison
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
r32 = lambda b, o=0: struct.unpack_from("<I", b, o)[0]
# our name -> stock name of the same object (module pointers are compared by name)
# #2207: a mutant that loops over a callee (a flipped loop branch around system_reg_write) logged one entry per pass; the
# per-call plan count was a scan of the whole log (quadratic), so the 3M instruction cap was never reached and the
# mutant "hung" (wall clock).  Counts are incremental now, and a run whose callee log passes LOG_CAP entries ends with
# stop "callee log cap" (a stock run that reaches it counts as a vendor stop, so the cap cannot hide a difference).
LOG_CAP = int(os.environ.get("HO_LOG_CAP", "20000"))
# #2207 D7: a mutant whose deciding run ended at the callee log cap or the instruction cap is a runaway: it counts as
# killed but is listed as "capped" and shares the 25 % budget with "hung" (set in the forked mutant child only)
RUNAWAY = [False]
ALIAS = {"t40_video_input_cmd_show": "video_input_cmd_show", "t40_printk": "printk"}
# ours-only diagnostics without a stock counterpart: silent, result 0 (own static state only)
ONOP = ("regtrace_fr_mark",)
# argument count of the logged callees (default 4)
NARGS = {"PDE_DATA": 1, "single_open_size": 4, "_raw_spin_lock_irqsave": 1, "_raw_spin_unlock_irqrestore": 2, "kfree": 1,
         "tx_isp_send_event_to_remote": 3, "__wake_up": 4, "csi_phy_start": 2, "tx_isp_vic_index_cal": 2, "__mutex_init": 2,
         "__kmalloc": 2, "private_kmalloc": 2, "private_kfree": 1, "system_reg_write": 2, "system_reg_read": 1, "private_wake_up_all": 1,
         "tisp_af_params_refresh": 3, "tisp_af_set_hardware_param": 2, "tx_isp_subdev_init": 3, "tx_isp_subdev_deinit": 1, "private_request_mem_region": 3, "private_ioremap": 2, "fp0": 2}
# planned results (one picked per call from the case seed); default 0
RV = {"PDE_DATA": [0, 0x60000100, 0x12345678], "single_open_size": [0, 0, -12 & M, 7], "_raw_spin_lock_irqsave": [0, 1, 0x2000ff01],
      "tx_isp_send_event_to_remote": [0, 0, -515 & M, 5, M], "csi_phy_start": [0, 0, -22 & M, 1, 0x7fffffff],
      "tx_isp_vic_index_cal": [0, 1, 2, 3], "system_reg_read": [0, 0, 0, 0x100, 0xfffffeff, 0x12345678], "fp0": [0, 0, 1, M],
      "tx_isp_subdev_init": [0, 0, 0, -12 & M, 1], "private_ioremap": [0xb0022000, 0]}


def planned(c, name, k): return random.Random("%d/%s/%d" % (c["seed"], name, k)).choice(RV.get(name, [0]))
def kptr(a): return HEAP <= a < HEAP + 0x1000000 or a == FP      # what counts as a kernel pointer in the emulator


class Side:
    def __init__(self, path, traps, ours=False):
        self.e = e = KoEmu(path, max_insns=3_000_000); self.log = []; self.c = None; self.objs = []; self.ours = ours; self.owncalls = ()
        self._cn = (None, 0, {}); self.capped = False; self.ref_len = None; self.longer = False
        e.uc.mem_map(FP, 0x1000); e.stubname[FP] = "fp0"; e.hle["fp0"] = lambda _: self.h_gen("fp0")
        for name in list(e.stubs):                       # every undefined symbol: logged + planned result
            if name not in e.hle: e.hle[name] = (lambda _, n=name: self.h_gen(n))
        for name in ("isp_printf", "printk", "t40_printk"):
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
            e.hle[name] = (lambda _, n=name: self.h_print(ALIAS.get(n, n), 1 if n == "isp_printf" else 0))
        for name in ONOP:
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name; e.hle[name] = lambda _, n=name: (self.own(n, 2), (0, self.g(UC_MIPS_REG_V1)))[1]
        for name in traps:                               # module functions answered here (both sides have them)
            if name not in e.symaddr: sys.exit("%s: no symbol %s" % (path, name))
            e.stubname[e.symaddr[name]] = name; e.hle[name] = getattr(self, "h_" + name, None) or (lambda _, n=name: self.h_gen(n))
        e.hle["private_kmalloc"] = self.h_private_kmalloc; e.hle["__kmalloc"] = self.h_private_kmalloc
        e.hle["regtrace_is_kernel_ptr"] = lambda _: (self.own("regtrace_is_kernel_ptr", 1), 1 if kptr(self.g(UC_MIPS_REG_A0)) else 0, self.g(UC_MIPS_REG_V1))[1:]
        names = sorted((a, n) for n, a in e.symaddr.items() if a is not None and "@" not in n and not n.startswith(("$", ".L")) and BASE <= a < e.end)
        self.sa = [a for a, _ in names]; self.sn = [n for _, n in names]
    def own(self, name, n):
        """a call that only our code makes: logged when the row names it in "own" (model rows), else not compared"""
        if name in self.owncalls: self.nth(name); self.log.append((name,) + self.a(n))
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[:n])
    def cstr(self, a): return self.e.read(a, 160).split(b"\0")[0].decode("latin1")
    def canon(self, v):
        """a value as both sides can compare it: module pointer -> (symbol, offset) or the string it points at"""
        e = self.e
        if STACK_TOP - STACK_SZ <= v < STACK_TOP: return "stack"
        if not BASE <= v < e.end: return v
        w = e.where(v)
        if ".str" in w or w.startswith(".rodata"):
            s = self.cstr(v)
            if s and all(32 <= ord(ch) < 127 or ch in "\n\t" for ch in s): return ("str", s)
        i = bisect.bisect_right(self.sa, v) - 1
        if i < 0: return ("mod", w)
        return ("sym", ALIAS.get(self.sn[i], self.sn[i]), v - self.sa[i])
    def nth(self, name):
        """entries named NAME in the callee log so far (incremental: same value as a scan of the whole log)"""
        lg, n, cnt = self._cn
        if lg is not self.log or n > len(self.log): lg, n, cnt = self.log, 0, {}
        for x in self.log[n:]: cnt[x[0]] = cnt.get(x[0], 0) + 1
        self._cn = (lg, len(self.log), cnt)
        # mutant runs: ref_len = length of the stock callee log of this case; one entry more and the logs cannot be
        # equal (same_log needs equal length; set only without LOOSE / norm), so the run ends there: a stock-visible
        # extra callee call, decided by the spec before the mutant loops on
        if self.ref_len is not None and len(self.log) > self.ref_len and not self.longer: self.longer = True; self.e.uc.emu_stop()
        if len(self.log) >= LOG_CAP and not self.capped: self.capped = True; RUNAWAY[0] = True; self.e.uc.emu_stop()
        return cnt.get(name, 0)
    def plan(self, name):
        k = self.nth(name)
        if name in self.c.get("rv", {}):
            v = self.c["rv"][name]; return self.late[v] if isinstance(v, str) else v
        return planned(self.c, name, k)
    def h_gen(self, name):
        rv = self.plan(name); self.log.append((name,) + self.a(NARGS.get(name, 4)))
        return (rv, self.g(UC_MIPS_REG_V1))
    def h_private_kmalloc(self, _):
        size, flags = self.a(2); self.nth("kmalloc"); self.log.append(("kmalloc", size, flags))
        if self.c.get("nomem"): return (0, self.g(UC_MIPS_REG_V1))
        blk = random.Random("%d/kmalloc/%d" % (self.c["seed"], len(self.log))).randbytes(size)
        p = self.e.alloc(size, blk); self.objs.append((p, size)); return (p, self.g(UC_MIPS_REG_V1))
    def h_print(self, name, first):         # the rendered line: what reaches the kernel log
        reg = list(self.a(4)) + list(struct.unpack("<8I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[first + 1:])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            return self.cstr(v) if t == "s" else str(self.canon(v)) if t == "p" else str(v - (1 << 32) if t in "di" and v >> 31 else v)
        fmt = self.cstr(reg[first])
        if len(fmt) > 1 and fmt[0] == "\x01": fmt = fmt[2:]                 # KERN_<level> prefix
        line = SPEC.sub(conv, fmt)
        if not (self.ours and line.startswith(OWN)): self.nth(name); self.log.append((name,) + tuple(reg[:first]) + (line,))
        return (0x7777, self.g(UC_MIPS_REG_V1))
    def new(self, data):
        p = self.e.alloc(len(data), data); self.objs.append((p, len(data))); return p
    def run(self, f, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.objs = []; self.late = {}; self.owncalls = f.get("own", ())
        for sym, n in f.get("globals", ()): e.write(e.symaddr[sym], bytes(n))
        if self.ours:
            for sym, data in f.get("ours_set", {}).items():
                if sym in e.symaddr: e.write(e.symaddr[sym], data)            # a switch the compiler folded away is off
        args = f["build"](self, c); self.pre = [(a, e.read(a, n)) for a, n in self.objs]
        name = next(n for n in f["names"] if n in e.symaddr)
        self.capped = False; self.longer = False; self._cn = (None, 0, {})
        r = e.call(name, *args)
        stop = "callee log longer than stock (%d)" % self.ref_len if self.longer else "callee log cap %d" % LOG_CAP if self.capped else r.stop
        v0 = self.g(UC_MIPS_REG_V0) if stop is None else None
        if stop is None and self.g(UC_MIPS_REG_SP) != STACK_TOP - 0x1000: stop = "stack pointer not restored"
        if f.get("void"): v0 = None
        if f.get("norm"): self.log = f["norm"](self, self.log)
        mem = []
        for a, n in self.objs:
            b = e.read(a, n); mem.append(b)
        for sym, n in f.get("globals", ()): mem.append(e.read(e.symaddr[sym], n))
        if f.get("expect") and not self.ours: mem = f["expect"](self, c, mem)      # ours-only mode: the stock result, patched
        return (stop, v0, tuple(self.log), tuple(mem))


def same_mem(V, O, mv, mo):
    """objects equal byte for byte, or word for word after canon() where they differ (module / stack pointers)"""
    if len(mv) != len(mo): return False
    for bv, bo in zip(mv, mo):
        if bv == bo: continue
        if len(bv) != len(bo): return False
        for o in range(0, len(bv) & ~3, 4):
            if bv[o:o + 4] != bo[o:o + 4]:
                cv = V.canon(r32(bv, o)); co = O.canon(r32(bo, o))
                if cv != co or isinstance(cv, int): return False
        if bv[len(bv) & ~3:] != bo[len(bo) & ~3:]: return False
    return True


def eq(V, O, x, y):
    """equal values, or pointers to the same thing in the two modules (same symbol + offset, same string, stack)"""
    if x == y: return True
    if not isinstance(x, int) or not isinstance(y, int): return False
    cx = V.canon(x); return not isinstance(cx, int) and cx == O.canon(y)


LOOSE = False       # --loose (triage only, never a verdict): printed lines and lock names are not compared
def same_log(V, O, lv, lo):
    if LOOSE:
        cut = lambda l: [t[:2] if t[0] == "__mutex_init" else t for t in l if t[0] not in ("isp_printf", "printk")]
        lv = cut(lv); lo = cut(lo)
    return len(lv) == len(lo) and all(len(x) == len(y) and x[0] == y[0] and all(eq(V, O, p, q) for p, q in zip(x[1:], y[1:])) for x, y in zip(lv, lo))


def same(V, O, rv, ro): return rv[0] == ro[0] and eq(V, O, rv[1], ro[1]) and same_log(V, O, rv[2], ro[2]) and same_mem(V, O, rv[3], ro[3])


def first_diff(V, O, rv, ro):
    if rv[0] != ro[0]: return "stop: vendor %s ours %s" % (str(rv[0])[:120], str(ro[0])[:120])
    if not eq(V, O, rv[1], ro[1]): return "ret: vendor %s ours %s" % (V.canon(rv[1]), O.canon(ro[1]))
    if not same_log(V, O, rv[2], ro[2]):
        n = min(len(rv[2]), len(ro[2])); j = next((j for j in range(n) if not same_log(V, O, rv[2][j:j + 1], ro[2][j:j + 1])), n)
        sh = lambda S, l: str([tuple(S.canon(x) if isinstance(x, int) else x for x in t) for t in l[j:j + 1]])[:260]
        return "log entry %d: vendor %s ours %s" % (j, sh(V, rv[2]), sh(O, ro[2]))
    for k, (bv, bo) in enumerate(zip(rv[3], ro[3])):
        for o in range(0, min(len(bv), len(bo)) & ~3, 4):
            if bv[o:o + 4] != bo[o:o + 4] and (V.canon(r32(bv, o)) != O.canon(r32(bo, o)) or isinstance(V.canon(r32(bv, o)), int)):
                return "object %d +%#x: vendor %s ours %s" % (k, o, V.canon(r32(bv, o)), O.canon(r32(bo, o)))
    return "object count/size"


# ---------------------------------------------------------------------------------------------------------------------
# the functions: gen(rnd) -> case, build(side, case) -> arguments (objects made with side.new are compared afterwards)
def lst(s, head, nodes, off=0):
    """link NODES (object addresses, list_head at +off) into the list whose head is at HEAD"""
    seq = [head] + [n + off for n in nodes]
    for i, p in enumerate(seq): s.e.write(p, u32(seq[(i + 1) % len(seq)], seq[i - 1]))


def g_open(r): return {"inode": r.choice([0, r.randrange(1 << 32)]), "file": r.choice([0, r.randrange(1 << 32)])}
def b_open(s, c): return (c["inode"], c["file"])


def g_lock(r): return {"blob": r.randbytes(32)}
def b_lock(s, c): return (s.new(c["blob"][:16]), s.new(c["blob"][16:]))


def g_vbq(r):
    n = r.choice([0, 1, 2, 3, 8, 30, 64, r.randrange(65)])
    return {"blob": r.randbytes(0x600), "n": n, "bufs": r.randbytes(64 * 64), "bad": r.choice([None] * 12 + [0, 0xfffff001, M]),
            "rel": r.choice([n, n, n, 0, 1, n - 1, n + 1, r.randrange(70), -1, r.randrange(1 << 32)])}
def b_vbq(s, c, free=False):
    q = s.new(c["blob"]); s.e.write(q + 492, u32(c["n"]))
    for i in range(64): s.e.write(q + 236 + 4 * i, u32(s.new(c["bufs"][64 * i:64 * i + 64])))
    if free: return (q, c["rel"])
    return (q if c["bad"] is None else c["bad"],)


def g_tun(r): return {"dev": r.randrange(1 << 32), "nomem": r.random() < 0.2}
def b_tun(s, c): return (c["dev"],)


def g_css(r):
    return {"sd": r.randbytes(0x400), "attr": r.randbytes(0x40 * 3), "ch": r.choice([0, 0, 1, 2]), "act": r.choice([1, 1, 1, 0, 2, r.randrange(1 << 32)]),
            "start": r.choice([0, 0, 1, 1, r.randrange(1 << 32)]), "bad": r.choice([None] * 12 + [0, 0xfffff001, M])}
def b_css(s, c):
    sd = s.new(c["sd"]); cmd = s.new(u32(c["start"], c["ch"]) + bytes(8))
    for ch in range(3):                     # +0x148 + ch * 0x60: pointer to the sensor attribute of the channel, +0x14 its bus type (1 = MIPI)
        at = s.new(c["attr"][0x40 * ch:0x40 * ch + 0x40]); s.e.write(sd + 0x148 + 0x60 * ch, u32(at))
        if ch == c["ch"]: s.e.write(at + 0x14, u32(c["act"]))
    return (sd if c["bad"] is None else c["bad"], cmd)


def g_clr(r):
    return {"sd": r.randbytes(0x200), "vic": r.randbytes(0xa00), "ch": r.choice([0, 0, 1, 2, 3]), "k": r.choice([0, 0, 1, 2, 5, 9]),
            "nodes": r.randbytes(32 * 9), "bad": r.choice([None] * 10 + [0, 0xfffff001]), "badvic": r.choice([None] * 10 + [0, 0xfffff001, M])}
def b_clr(s, c):
    sd = s.new(c["sd"]); vic = s.new(c["vic"]); s.e.write(sd + 0x10c, u32(vic if c["badvic"] is None else c["badvic"]))
    for ch in range(4):
        q = vic + 0x7a8 + 0x24 * ch; k = c["k"] if ch == c["ch"] else 1
        lst(s, q + 4, [s.new(c["nodes"][32 * i:32 * i + 32]) for i in range(k)])
    return (sd if c["bad"] is None else c["bad"], c["ch"])


def g_qbuf(r):
    return {"sd": r.randbytes(0x200), "vic": r.randbytes(0xa00), "ch": r.choice([0, 0, 1, 2]), "fmt": r.randbytes(0x40), "idx": r.choice([0, 1, 2, 3]),
            "sec": r.choice([0, 0, 1, r.randrange(1 << 32)]), "nq": r.choice([0, 0, 0, 1, 2, 4]), "nf": r.choice([0, 1, 1, 2, 4]), "nd": r.choice([0, 1, 3]),
            "nodes": r.randbytes(0x40 * 16), "slot": [r.randrange(8) for _ in range(16)], "regs": r.randbytes(0x400), "wh": (r.randrange(1, 4097), r.randrange(1, 4097)),
            "bad": r.choice([None] * 12 + ["sd0", "sdh", "vic0", "vich", "buf0", "bufh"]), "rv": {"tx_isp_vic_index_cal": r.choice([0, 0, 1, 2, 3])}}
def b_qbuf(s, c):
    e = s.e; sd = s.new(c["sd"]); vic = s.new(c["vic"]); fmt = s.new(c["fmt"]); ch = c["ch"]
    regs = s.new(bytes(0x40000)); idx = c["rv"]["tx_isp_vic_index_cal"]; e.write(regs + (idx << 16) + 0x300, c["regs"])
    e.write(sd + 0x10c, u32(vic)); e.write(vic + 0x32c + 4 * ch, u32(fmt)); e.write(fmt + 0x28, u32(c["idx"])); e.write(fmt + 0x20, u32(c["sec"]))
    e.write(vic + 0xe8, u32(regs)); e.write(vic + c["idx"] * 0x60 + 0x114, u32(c["wh"][0], c["wh"][1]))
    nodes = []
    for i in range(16):
        p = s.new(c["nodes"][0x40 * i:0x40 * i + 0x40]); e.write(p + 0x18 + 16, u32(c["slot"][i])); nodes.append(p)
    q = vic + 0x7a8 + 0x24 * ch; a = c["nq"]; b = a + c["nf"]; d = b + c["nd"]
    lst(s, q + 4, nodes[:a], 0x18); lst(s, q + 12, nodes[a:b], 0x18); lst(s, q + 20, nodes[b:d], 0x18)
    buf = nodes[15] + 0x18; bad = c["bad"]
    if bad == "vic0": e.write(sd + 0x10c, u32(0))
    if bad == "vich": e.write(sd + 0x10c, u32(0xfffff001))
    return ({"sd0": 0, "sdh": 0xfffff001}.get(bad, sd), ch, {"buf0": 0, "bufh": 0xfffffff0}.get(bad, buf))


def g_paixu(r):
    k = r.choice([225, 225, 224, 1, 2, 0, r.randrange(226), r.randrange(226)])
    v = [r.choice([r.randrange(65536), r.randrange(8), 0, 65535]) for _ in range(256)]
    if r.random() < 0.1: v.sort(reverse=r.random() < 0.5)
    return {"v": struct.pack("<256H", *v), "k": k}
def b_paixu(s, c): return (s.new(c["v"]), c["k"])


def g_cinit(r):
    return {"sd": r.randbytes(0x400), "regs": r.randbytes(0x80), "en": r.choice([0, 0, 0, 1, r.randrange(1 << 32)]), "ch": r.choice([0, 0, 1, 2]),
            "cnt": r.choice([0, 1, 1, 2, r.randrange(1 << 32)]), "lanes": r.choice([1, 1, 2, 2, 0, 3, r.randrange(1 << 32)]), "bad": r.choice([None] * 12 + [0, 0xfffff001, M])}
def b_cinit(s, c):
    sd = s.new(c["sd"]); req = s.new(u32(c["en"], c["ch"]) + bytes(8)); e = s.e
    e.write(sd + 232, u32(s.new(c["regs"][:0x40]), s.new(c["regs"][0x40:]))); e.write(sd + 636, u32(c["cnt"], c["lanes"]))
    return (sd if c["bad"] is None else c["bad"], req)


def g_mask(r): return {"st": r.randbytes(0x800), "ch": r.choice([0, 0, 1, 2, r.randrange(1 << 20)]), "zero": r.random() < 0.15}
def b_mask(s, c): return (c["ch"], s.new(bytes(0x800) if c["zero"] else c["st"]))


def g_virq(r):
    return {"vsd": r.randbytes(0x200), "idx": r.randrange(4), "cb": r.choice([FP, FP, FP, 0]), "st": r.choice([0, 0, 0, 1, r.randrange(1 << 32)]),
            "regs": r.randbytes(0x40), "bad": r.choice([None] * 12 + [0, 0xfffff001, M])}
def b_virq(s, c):
    e = s.e; vsd = s.new(c["vsd"]); regs = s.new(bytes(0x40000)); e.write(regs + (c["idx"] << 16) + 0x1c0, c["regs"])
    e.write(vsd + 172, u32(c["cb"])); e.write(vsd + 156 + 4 * c["idx"], u32(c["st"])); e.write(vsd + 232, u32(regs))
    e.write(e.symaddr["dump_vsd"], u32(vsd if c["bad"] is None else c["bad"])); return (c["idx"],)
def x_virq_ack(s, c, mem):
    """our acknowledge-filter mode (#505): pending bits cleared, only frame done (+ frame start on VIC0/1) left unmasked"""
    if c["bad"] is None and c["cb"] and c["st"] == 0:
        b = bytearray(mem[1]); o = c["idx"] << 16
        b[o + 0x1e8:o + 0x1f8] = u32(0xffffffee if c["idx"] < 2 else 0xfffffffe, 0xfffffffc, M, M); mem[1] = bytes(b)
    return mem


def g_probe(r):
    return {"pdev": r.randbytes(0x100), "res0": r.randbytes(16), "nomem": r.random() < 0.15, "noreg": r.random() < 0.2}
def b_probe(s, c):
    e = s.e; pdev = s.new(c["pdev"]); e.write(pdev + 0x5c, u32(s.new(c["res0"])))
    # the region the kernel hands back is the requested one (0x10022000, 0x1000)
    s.late["res"] = 0 if c["noreg"] else s.new(u32(0x10022000, 0x10022fff) + c["res0"][:8] + bytes(16))
    c.setdefault("rv", {})["private_request_mem_region"] = "res"; return (pdev,)


def g_afw(r): return {"banks": r.randbytes(3 * 0x18c00), "w": r.randbytes(232), "outer": 0x60ff0000 + 16 * r.randrange(256)}
def g_afw01(r): c = g_afw(r); c["v"] = r.choice([0, 1]); return c
def b_afw01(s, c):
    """sensor 0 or 1 (#1929): that sensor's three tuning banks loaded and its AF context initialised, the other sensor's
    bank words zero; stock pstMainAfOri / stMainAfOuter or pstSecAfOri / stSecAfOuter, ours t40_af_hw0 or t40_af_hw1"""
    e = s.e; v = c["v"]; bk = [s.new(c["banks"][0x18c00 * i:0x18c00 * (i + 1)]) for i in range(3)]; w = s.new(c["w"]); A = e.symaddr; s.bank0 = bk[0]
    for i, n in enumerate(("tparamsN", "tparams_day_storage", "tparams_night_storage") if s.ours else ("tparamsN", "tparams_day", "tparams_night")):
        e.write(A[n], bytes(8)); e.write(A[n] + 4 * v, u32(bk[i]))
    if s.ours:
        for h in [x for x in ("t40_af_hw0", "t40_af_hw1") if x in A]: e.write(A[h] + 0x54c, b"\x50\0" + (b"\1" if h[-1] == str(v) else b"\0") + b"\0")
    else:
        ori, out = ("pstSecAfOri", "stSecAfOuter") if v else ("pstMainAfOri", "stMainAfOuter")
        e.write(A[ori] + 28, u32(e.alloc(16, bytes(16)), e.alloc(16, bytes(16)))); e.write(A[out], u32(c["outer"]))
    return (v, w)
def n_afw01(s, log):
    """the AF refresh after the store as one event: stock tisp_af_params_refresh(context V, outer V, bank + 0x18674) +
    tisp_af_set_hardware_param(context V, V); ours t40_af_weight_refresh(t40_af_hwV, t40_af_inter_ori[V], bank, V, writer),
    which is these two (compared with stock by oracle_t40_af_hw_1212.py)"""
    A = s.e.symaddr; v = s.c["v"]
    if s.ours:
        if [t[:5] for t in log] == [("t40_af_weight_refresh", A.get("t40_af_hw%d" % v), A["t40_af_inter_ori"] + 5420 * v, s.bank0, v)]: return [("af_refresh", s.bank0)]
    else:
        ori = A["pstSecAfOri" if v else "pstMainAfOri"]; out = s.c["outer"]
        if log == [("tisp_af_params_refresh", ori, out, s.bank0 + 0x18674), ("tisp_af_set_hardware_param", ori, v)]: return [("af_refresh", s.bank0)]
    return log
def g_afw2(r): return {"bank": r.randbytes(0x18c00), "w": r.randbytes(232), "v": r.choice([2, 3, 0x3fff, r.randrange(2, 1 << 32)])}
def b_afw2(s, c):
    """vinum > 1 (beyond vendor, #1929): a loaded bank planted at tparamsN[vinum] where the table has room, both AF
    contexts ready, so a missing refusal would store and refresh"""
    e = s.e; A = e.symaddr; bk = s.new(c["bank"]); w = s.new(c["w"])
    if c["v"] < 0x4000: e.write(A["tparamsN"] + 4 * c["v"], u32(bk))
    for h in ("t40_af_hw0", "t40_af_hw1"): e.write(A[h] + 0x54c, b"\x50\0\1\0")
    return (c["v"], w)
def m_afw2(c, pre):
    """refused: no store, no call (stock indexes its 2-entry bank tables with any vinum)"""
    return (None, (), [b for a, b in pre])

# ---- our own functions (no stock counterpart): compared with a model of what they have to do
def g_oirq(r):
    return {"sd": r.randbytes(0x200), "idx": r.choice([0, 1, 2, 3, 3, 4, 7, r.randrange(1 << 32)]), "cb": r.choice([FP, FP, FP, 0, 0x1234]),
            "st": r.choice([0, 0, 0, 1, r.randrange(1 << 32)]), "bad": r.choice([None] * 10 + [0, 0x1234, 0xfffff001])}
def b_oirq(s, c):
    sd = s.new(c["sd"]); s.e.write(sd + 172, u32(c["cb"]))
    if c["idx"] < 4: s.e.write(sd + 156 + 4 * c["idx"], u32(c["st"]))
    return (sd if c["bad"] is None else c["bad"], c["idx"])
def m_oirq(c, pre):
    """-ENODEV without a device, -EINVAL for a slot >= 4; under the slot lock: the enable callback runs once (state 0,
    callback present), state 1 only when it returned 0; its result is the result.  Counters: enabled / skipped"""
    sd, b = pre[0]; b = bytearray(b); idx = c["idx"]; en = sk = 0
    if c["bad"] is not None: return (-19 & M, (("regtrace_is_kernel_ptr", c["bad"]),), [bytes(b), u32(0), u32(0)])
    if idx >= 4: return (-22 & M, (("regtrace_is_kernel_ptr", sd),), [bytes(b), u32(0), u32(0)])
    base = sd + 132; lock = base + 4 * idx; ret = 0; isp = "regtrace_is_kernel_ptr"      # the tested pointers: table, state word, callback
    log = [(isp, sd), (isp, base), (isp, base + 24 + 4 * idx), ("_raw_spin_lock_irqsave", lock), (isp, c["cb"])]
    if kptr(c["cb"]) and c["st"] == 0:
        ret = planned(c, "fp0", 0); log.append(("fp0", base, idx))
        if ret == 0: b[156 + 4 * idx:160 + 4 * idx] = u32(1); en = 1
    else: sk = 1
    log.append(("_raw_spin_unlock_irqrestore", lock, planned(c, "_raw_spin_lock_irqsave", 0)))
    return (ret, tuple(log), [bytes(b), u32(en), u32(sk)])


def g_virqown(r):
    c = g_virq(r); c["idx"] = r.choice([0, 1, 2, 3, 4, 4, 5, r.randrange(1 << 31), r.randrange(1 << 31, 1 << 32)])
    c["base"] = r.choice([None, None, None, 0, 0xfffff001, M]); return c
def b_virqown(s, c):
    """b_virq with slots our bound refuses and VIC register bases our guard refuses (NULL, error pointers)"""
    e = s.e; vsd = s.new(c["vsd"]); regs = s.new(bytes(0x40000)); i = c["idx"]; e.write(vsd + 172, u32(c["cb"]))
    if i < 4: e.write(regs + (i << 16) + 0x1c0, c["regs"]); e.write(vsd + 156 + 4 * i, u32(c["st"]))
    e.write(vsd + 232, u32(regs if c["base"] is None else c["base"]))
    e.write(e.symaddr["dump_vsd"], u32(vsd if c["bad"] is None else c["bad"])); return (i,)
def m_virqown(c, pre):
    """what stock does not have: a slot >= 4 is refused before the lock, no register access through a bad VIC base, frame
    ring marks 0x73 (callback | state) and 0x74 (slot), enable counter + 1.  Mask words are 0 (filter off)"""
    (vsd, b), (_, g) = pre; b = bytearray(b); g = bytearray(g); i = c["idx"]; n = 0; log = []
    if c["bad"] is None and i < 4:
        base = vsd + 132; lock = base + 4 * i; mark = "regtrace_fr_mark"
        log = [("_raw_spin_lock_irqsave", lock), (mark, 0x73, c["cb"] | (c["st"] != 0))]
        if c["cb"] and c["st"] == 0:
            log += [("fp0", base, i), (mark, 0x74, i)]; b[156 + 4 * i:160 + 4 * i] = u32(1); n = 1
            if c["base"] is None: o = i << 16; g[o + 0x1e8:o + 0x1f0] = bytes(8)
        log.append(("_raw_spin_unlock_irqrestore", lock, planned(c, "_raw_spin_lock_irqsave", 0)))
    return (None, tuple(log), [bytes(b), bytes(g), u32(vsd if c["bad"] is None else c["bad"]), u32(n)])


def g_afwr(r): return {"reg": r.randrange(1 << 32), "val": r.randrange(1 << 32)}
def b_afwr(s, c): return (c["reg"], c["val"])
def m_afwr(c, pre): return (None, (("system_reg_write", c["reg"], c["val"]),), [u32(1)])     # one register write, write counter + 1


FNS = {
    "open": dict(names=("video_input_cmd_open",), gen=g_open, build=b_open),
    # stock has no result (v0 = the saved flags by accident, no stock caller reads it); ours returns 0
    "lock": dict(names=("__private_spin_lock_irqsave",), gen=g_lock, build=b_lock, void=1),
    # private_wake_up_all is answered here: ours guards the wait queue pointer (own function, not part of this row)
    "cancel": dict(names=("__vb2_queue_cancel",), gen=g_vbq, build=b_vbq, void=1, traps=("tx_isp_send_event_to_remote", "private_wake_up_all")),
    "free": dict(names=("__vb2_queue_free",), gen=g_vbq, build=lambda s, c: b_vbq(s, c, True), traps=("tx_isp_send_event_to_remote",), issue="1914"),
    "tun": dict(names=("isp_core_tuning_init",), gen=g_tun, build=b_tun, traps=("private_kmalloc",), issue="1917"),
    "css": dict(names=("csi_video_s_stream",), gen=g_css, build=b_css, traps=("csi_phy_start",), issue="1915, #1917"),
    "clr": dict(names=("ispvic_frame_channel_clearbuf",), gen=g_clr, build=b_clr),
    "qbuf": dict(names=("ispvic_frame_channel_qbuf",), gen=g_qbuf, build=b_qbuf, traps=("tx_isp_vic_index_cal",), issue="1883"),
    "paixu": dict(names=("tisp_wdr_paixu.part.0", "tisp_wdr_paixu_part_0"), gen=g_paixu, build=b_paixu, div=8),
    # with all mutants (--only cinit --mutants 100) +28 / +2c survive: two addresses for an empty asm statement that nothing
    # reads (openimp #2461, driver); no exemption
    "cinit": dict(names=("csi_core_ops_init",), gen=g_cinit, build=b_cinit),
    "mask": dict(names=("Tzn_Msca_Shd_mask",), gen=g_mask, build=b_mask, traps=("system_reg_read", "system_reg_write"), issue="1852, #1916"),
    # stock tx_vic_enable_irq against ours with our two switches off (skip, acknowledge filter)
    "virq": dict(names=("tx_vic_enable_irq",), gen=g_virq, build=b_virq, void=1, globals=(("dump_vsd", 4),),
                 ours_set={"regtrace_skip_vic_irq_enable": b"\0", "regtrace_enable_vic_irq_ack_filter": b"\0"}, modes=("virqack", "virqown"), allmut=1),
    "virqack": dict(names=("tx_vic_enable_irq",), gen=g_virq, build=b_virq, void=1, globals=(("dump_vsd", 4),), expect=x_virq_ack,
                    ours_set={"regtrace_skip_vic_irq_enable": b"\0", "regtrace_enable_vic_irq_ack_filter": b"\1", "t40_vic_fs_irq": b"\1"}, modes=("virq", "virqown"), allmut=1),
    # our own part of it (slot bound, VIC base guard, frame ring marks, counter); its cases judge the mutants of the two rows above
    "virqown": dict(names=("tx_vic_enable_irq",), gen=g_virqown, build=b_virqown, model=m_virqown, void=1, nomut=1, own=("regtrace_fr_mark",),
                    globals=(("dump_vsd", 4), ("regtrace_vic_irq_enable_count", 4)),
                    ours_set={"regtrace_skip_vic_irq_enable": b"\0", "regtrace_enable_vic_irq_ack_filter": b"\0"}),
    # sensor 0 or 1 (#1929): all 102 stock instructions run.  No result in stock (v0 = a context pointer by accident);
    # NULL weights are not generated (stock faults)
    # mutants are judged over the cases of afw2 (vinum > 1 refusal) as well: the vinum < 2 test decides only there
    "afw01": dict(names=("tisp_af_set_weight",), gen=g_afw01, build=b_afw01, norm=n_afw01, void=1, div=4, modes=("afw2",),
                  traps_v=("tisp_af_params_refresh", "tisp_af_set_hardware_param"), traps_o=("t40_af_weight_refresh", "regtrace_is_kernel_ptr")),
    "afw2": dict(names=("tisp_af_set_weight",), gen=g_afw2, build=b_afw2, model=m_afw2, void=1, div=4, nomut=1,
                 traps=("t40_af_weight_refresh", "regtrace_is_kernel_ptr")),
    "oirq": dict(names=("regtrace_core_irq_oem_enable",), gen=g_oirq, build=b_oirq, model=m_oirq, traps=("regtrace_is_kernel_ptr",),
                 globals=(("regtrace_core_irq_oem_enable_count", 4), ("regtrace_core_irq_oem_skip_count", 4)),
                 own=("regtrace_is_kernel_ptr",), allmut=1),
    "afwr": dict(names=("t40_af_hw_wr",), gen=g_afwr, build=b_afwr, model=m_afwr, void=1, globals=(("t40_af_hw_writes", 4),), traps=("system_reg_write",)),
    "probe": dict(names=("tx_isp_csi_probe",), gen=g_probe, build=b_probe, globals=(("dump_csd", 4),),
                  traps=("private_kmalloc", "tx_isp_subdev_init", "tx_isp_subdev_deinit", "private_request_mem_region", "private_ioremap"), issue="1849, #1917"),
}


MUT_TIMEOUT = float(os.environ.get("MUT_TIMEOUT", "60"))   # wall-clock seconds per mutant (env-tunable)


def run_mutant(e, ad, new, differs, tmo):
    """One mutant in a forked child: 1 = differs (killed), 0 = alive, 2 = emulator crash, None = hung (the child did not
    finish within TMO wall-clock seconds: SIGKILL of that child only, reaped here).  RLIMIT_CPU in the child is a
    second belt."""
    pid = os.fork()
    if pid == 0:
        try:
            lim = int(tmo) + 5; resource.setrlimit(resource.RLIMIT_CPU, (lim, lim + 5))
            e.write(ad, struct.pack("<I", new)); e.uc.ctl_remove_cache(ad, ad + 4); RUNAWAY[0] = False
            r = (3 if RUNAWAY[0] or e.stop == "max_insns" else 1) if differs() else 0
        except BaseException:
            r = 2
        os._exit(r)
    end = time.monotonic() + tmo
    while True:
        p, st = os.waitpid(pid, os.WNOHANG)
        if p == pid:
            if os.WIFEXITED(st): return os.WEXITSTATUS(st) if os.WEXITSTATUS(st) in (0, 1, 3) else 2
            return None if os.WIFSIGNALED(st) and os.WTERMSIG(st) in (signal.SIGXCPU, signal.SIGKILL) else 2
        if time.monotonic() > end:
            os.kill(pid, signal.SIGKILL); os.waitpid(pid, 0); return None
        time.sleep(0.05)


def mutants(O, fn, k, rnd, differs, equiv, tmo=None):
    """K single-instruction mutants of OUR function (immediate + 1, beq <-> bne), each in a forked child.  Left out:
    instructions that carry a relocation (they form addresses of callees and data, not logic; a callee address + 1 is
    the same call in the emulator) and the offsets in EQUIV (our own diagnostics and guards, named in FNS).  A mutant
    that does not finish within MUT_TIMEOUT seconds is "hung": it no longer ends like the finite stock run, so it counts
    as killed, but it is listed (a target with more than 25 % hung mutants fails: a timeout farm would hide weak specs)."""
    e = O.e; sym = [x for x in e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == fn][0]; a0 = e.symaddr[fn]
    rel = set()
    for sec in e.elf.iter_sections():
        if isinstance(sec, RelocationSection) and sec["sh_info"] == sym["st_shndx"]:
            rel |= {r["r_offset"] - sym["st_value"] for r in sec.iter_relocations()}
    ms = [(ad, new) for ad, new in sites(e, fn) if ad - a0 not in rel and ad - a0 not in equiv]
    rnd.shuffle(ms); ms = ms[:k]; killed = 0; alive = []; hung = []; capped = []
    for ad, new in ms:
        r = run_mutant(e, ad, new, differs, MUT_TIMEOUT if tmo is None else tmo)
        if r is None: killed += 1; hung.append("+%x" % (ad - a0))
        elif r == 3: killed += 1; capped.append("+%x" % (ad - a0))
        elif r == 1: killed += 1
        else: alive.append("+%x%s" % (ad - a0, "" if r == 0 else "(emulator crash)"))
    return killed, len(ms), alive, hung, capped


def selftest_hang(O, fn, tmo=2.0):
    """A branch-to-self ('b .') at the entry of FN with no instruction cap must be reported hung within TMO, not block."""
    e = O.e; a0 = e.symaddr[fn]
    def differs():
        e.write(a0 + 4, bytes(4)); e.uc.ctl_remove_cache(a0, a0 + 8)          # nop in the delay slot: a pure spin
        e.max_insns = 1 << 62; e.call(fn, 0, 0, 0, 0); return False
    t0 = time.monotonic(); r = run_mutant(e, a0, 0x1000ffff, differs, tmo); dt = time.monotonic() - t0
    ok = r is None and dt < tmo + 10
    print("oracle_t40_ho1224 selftest: 'b .' mutant in %s %s after %.1f s" % (fn, "reported hung" if ok else "NOT hung (r=%s)" % r, dt))
    return ok


def selftest_cap(O):
    """#2207: a callee loop must end at LOG_CAP with stop "callee log cap" in linear time, and the incremental callee
    counts must equal a scan of the whole log."""
    O.c = {"seed": 1}; O.log = []; O._cn = (None, 0, {}); O.capped = False; r = random.Random(7); same = True
    t0 = time.monotonic()
    for i in range(LOG_CAP + 1):
        n = r.choice(("system_reg_write", "system_reg_read", "isp_printf")); k = O.nth(n)
        if i % 997 == 0 and k != sum(1 for x in O.log if x[0] == n): same = False
        O.log.append((n, i))
    dt = time.monotonic() - t0; ok = same and O.capped and dt < 10
    print("oracle_t40_ho1224 selftest: callee log cap %s (%d entries, counts %s, %.1f s)" % ("reached" if ok else "NOT reached",
          len(O.log), "equal" if same else "DIFFER", dt))
    return ok


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1224); ap.add_argument("--only", default="")
    ap.add_argument("--mutants", type=int, default=0); ap.add_argument("--list", action="store_true")
    ap.add_argument("--loose", action="store_true"); ap.add_argument("--show", type=int, default=-1)
    ap.add_argument("--selftest-hang", action="store_true", help="a 'b .' mutant must be reported hung, then exit")
    a = ap.parse_args(); rc = 3 if a.loose else 0
    if a.selftest_hang:
        f = FNS["afw01"]; O = Side(a.ours, f.get("traps", ()) + f.get("traps_o", ()), True)
        ok = selftest_hang(O, next(n for n in f["names"] if n in O.e.symaddr)); sys.exit(0 if selftest_cap(O) and ok else 1)
    global LOOSE; LOOSE = a.loose
    if a.list:
        for k, f in FNS.items(): print("%-8s %-32s %s" % (k, f["names"][-1], "DEVIATES, openimp #%s (not in the default set)" % f["issue"] if "issue" in f else "default set"))
        return
    for key in (a.only.split(",") if a.only else [k for k in FNS if "issue" not in FNS[k]]):
        f = FNS[key]; O = Side(a.ours, f.get("traps", ()) + f.get("traps_o", ()), True); on = next(n for n in f["names"] if n in O.e.symaddr)
        rnd = random.Random(a.seed); bad = 0; stops = 0; cases = []; sigs = set(); n = max(a.n // f.get("div", 1), 20)
        if f.get("model"):                               # our own function: the model is the reference
            V = O; vn = on
            def ref(c):
                O.run(f, c); pre = O.pre; ret, log, mem = f["model"](c, pre); return (None, ret, tuple(log), tuple(mem))
        else:
            V = Side(a.vendor, f.get("traps", ()) + f.get("traps_v", ())); vn = next(n for n in f["names"] if n in V.e.symaddr); VA = V.e.symaddr[vn]
            size = [x["st_size"] for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == vn][0]
            seen = set(); hk = V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
            def ref(c): return V.run(f, c)
        for k in range(n):
            c = f["gen"](rnd); c["seed"] = a.seed * 100000 + k; rv = ref(c); ro = O.run(f, c); cases.append((c, rv))
            if rv[0] is not None: stops += 1
            if str(rv[0]).startswith("callee log cap"): sys.exit("oracle_t40_ho1224 %s: the stock run of case %d reached the callee log cap (HO_LOG_CAP=%d too small)" % (key, k, LOG_CAP))
            if k == a.show:
                for S_, r_ in ((V, rv), (O, ro)): print("show %d: stop %s ret %s log %s" % (k, r_[0], r_[1], [tuple(S_.canon(x) if isinstance(x, int) else x for x in t) for t in r_[2]]))
            if not same(V, O, rv, ro):
                bad += 1
                d = first_diff(V, O, rv, ro); sig = re.sub(r"\d+", "N", d)[:90]
                if sig not in sigs and len(sigs) < 6: sigs.add(sig); print("%s case %d differs in %s" % (vn, k, d))
        if f.get("model"):
            print("oracle_t40_ho1224 %s: %d cases, %d mismatches; model of our own function (no stock counterpart)" % (key + "/" + vn, n, bad))
        else:
            V.e.uc.hook_del(hk); miss = sorted(set(range(VA, VA + size, 4)) - seen)
            print("oracle_t40_ho1224 %s: %d cases, %d mismatches, %d vendor stops; vendor insns run %d/%d%s" % (key + "/" + vn, n, bad, stops, len(seen), size // 4,
                  (("; never run %d in +%x..+%x" % (len(miss), miss[0] - VA, miss[-1] - VA)) if miss else "") + ((" (declared: %s)" % f["partial"]) if miss and f.get("partial") else "")))
        rc |= 1 if bad or stops * 4 > n else 0
        if a.mutants and not bad and not f.get("nomut"):
            sub = cases[:min(len(cases), 150 // f.get("div", 1))]
            runs = [(f, c, rv) for c, rv in sub]
            for m in f.get("modes", ()):             # the same function under its other switch settings
                g = FNS[m]; rg = random.Random(a.seed)
                for k in range(len(sub)):
                    c = g["gen"](rg); c["seed"] = a.seed * 100000 + k
                    if g.get("model"): O.run(g, c); ret, log, mem = g["model"](c, O.pre); runs.append((g, c, (None, ret, tuple(log), tuple(mem))))
                    else: runs.append((g, c, V.run(g, c)))
            runs = [x for k in range(len(sub)) for x in runs[k::len(sub)]]       # rows interleaved: a mutant of any row dies early
            if not all(same(V, O, rv, O.run(g, c)) for g, c, rv in runs): sys.exit("oracle_t40_ho1224 %s: the unmodified function differs in a mutant case" % key)
            def differs():
                for h, c, rv in runs:
                    O.ref_len = None if LOOSE or h.get("norm") else len(rv[2])
                    try: ro = O.run(h, c)
                    finally: O.ref_len = None
                    if not same(V, O, rv, ro): return True
                return False
            if differs():                                # guard: the stock-length stop must never kill the unmutated function
                print("oracle_t40_ho1224 %s: the unmutated function differs in the mutant comparison (stock-length stop)" % (key + "/" + vn)); rc |= 2
            killed, nm, alive, hung, capped = mutants(O, on, None if f.get("allmut") else a.mutants, random.Random(a.seed), differs, f.get("equiv", {}))
            print("oracle_t40_ho1224 %s: mutants %d of %d killed (hung %d%s, capped %d%s); alive: %s" % (key + "/" + vn, killed, nm,
                  len(hung), (": " + " ".join(hung)) if hung else "", len(capped), (": " + " ".join(capped)) if capped else "",
                  " ".join(alive) or "-"))
            if killed == 0 or alive or (len(hung) + len(capped)) * 4 > nm: rc |= 2   # runaways (hung + capped) <= 25 %
    sys.exit(rc)


if __name__ == "__main__":
    main()
