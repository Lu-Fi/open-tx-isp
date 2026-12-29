#!/usr/bin/env python3
"""oracle_t41_ivdc_init.py VENDOR_T41_KO OUR_T41_O [--n 2000] [--seed 41] [--mutate K]

The vendor ivdc_core_ops_init (tx-isp-t41.ko 0xed98) against ours (OUR_T41_O = tx_isp_t41_recovered.o built with the
Kbuild flags) in Unicorn.  A case is: the subdev pointer (NULL, error pointer or valid), its private IVDC device
(likewise), the state word +432, the register window, the enable word of the argument and direct_mode.  The two
global control words 0xb33f0030 / 0xb3300100 are mapped.  The reset bit (window +0) clears after `spins` loop passes:
on the vendor side a code hook at the loop head counts, on ours the udelay() of the bounded wait does (the cases use
at least one pass).  isp_printf is trapped on both sides.
Compared: return value, prints (level, format text, decoded arguments), subdev, IVDC device, register window, the
enable argument, direct_mode and both control words.
Ours beyond the vendor, checked on our side only: t41_ivdc_started is set after a direct-mode start, and a reset bit
that never clears gets one pulse of CPM SRBC bit 19 with a sleep in between and a second block reset (#2598).  If that
frees it, the start ends like a good one; if not, -EIO after 2 x 2000 spins (the vendor loops forever), state unchanged,
memory mode bit cleared before the reset (#1262).  SRBC ends as it began and no other case sleeps.  The stack pointer must be back; ours returns int64_t (high word = sign).
--mutate K: K single-instruction mutants of OUR function must each fail.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ko_emu
ko_emu.BASE = 0x20000000               # the module image away from the CPM page (0x10000000)
from ko_emu import KoEmu
from mutate_insn import mutate_run, report
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FN = "ivdc_core_ops_init"; CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")
SZ = {"sd": 0x120, "priv": 0x1c0, "regs": 0x100, "arg": 16}
SRBC = 0x100000c4; IVDC_RST = 1 << 19
CTRL = (0x133f0030, 0x13300100)         # KSEG1 0xb33f0030 / 0xb3300100


class Side:
    def __init__(self, path, loop_head=None):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []
        for n in (FN, "direct_mode", "isp_printf"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        e.stubname[e.symaddr["isp_printf"]] = "isp_printf"; e.hle["isp_printf"] = self.h_isp_printf
        e.hle["printk"] = self.h_printk
        for n in ("__udelay", "__const_udelay", "__delay", "__ndelay"): e.hle[n] = self.h_udelay
        e.hle["msleep"] = self.h_msleep
        # openimp #2609: each SRBC change holds a spinlock with the interrupts off; the pulse sleeps outside of it
        e.hle["_raw_spin_lock_irqsave"] = lambda e: self.lock(1); e.hle["_raw_spin_unlock_irqrestore"] = lambda e: self.lock(-1)
        for a in CTRL + (SRBC,): e.uc.mem_map(a & ~0xfff, 0x1000)
        self.started = e.symaddr.get("t41_ivdc_started")
        if loop_head is not None: e.uc.hook_add(UC_HOOK_CODE, self.on_loop, None, e.symaddr[FN] + loop_head, e.symaddr[FN] + loop_head)
    def a(self, i): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    def cstr(self, a):
        try: d = self.e.read(a, 120)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def clear(self):
        w = struct.unpack("<I", self.e.read(self.b["regs"], 4))[0]; self.e.write(self.b["regs"], struct.pack("<I", w & ~1))
    def on_loop(self, uc, ad, sz, ud):          # vendor: the load of the reset word at the loop head
        self.passes += 1
        if self.passes > self.c["spins"]: self.clear()
    def h_udelay(self, e):                      # ours: one call per pass of the bounded wait
        self.passes += 1
        if self.passes >= self.c["spins"]: self.clear()
        return 0
    def h_printk(self, e):
        f = self.cstr(self.a(0)); self.lines.append(f); return 0
    def lock(self, d):
        self.depth += d
        if self.depth not in (0, 1): self.lines.append(b"spinlock depth %d" % self.depth)
        return 0
    def h_msleep(self, e):                      # ours: inside the CPM reset pulse
        v = struct.unpack("<I", e.read(SRBC, 4))[0]; self.pulses.append((self.a(0), v, self.passes))
        if self.depth: self.lines.append(b"msleep under a spinlock")
        if self.c["hang"] == "freed" and v & IVDC_RST: self.clear(); self.passes = 0; self.c = dict(self.c, spins=3)
        return 0
    def h_isp_printf(self, e):
        f = self.cstr(self.a(1)); raw = [self.a(2), self.a(3)]
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append((self.a(0), f, tuple(args))); return self.c["junk"]

    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.passes = 0; self.pulses = []; self.lines = []; self.depth = 0
        b = self.b = {k: e.alloc(n) for k, n in SZ.items()}
        for k in SZ: e.write(b[k], c[k])
        priv = {"ok": b["priv"], "null": 0, "err": c["errptr"]}[c["priv_kind"]]
        e.write(b["sd"] + 268, struct.pack("<I", priv)); e.write(b["priv"] + 272, struct.pack("<I", b["regs"]))
        e.write(b["priv"] + 432, struct.pack("<I", c["state"])); e.write(b["arg"], struct.pack("<I", c["enable"]))
        e.write(e.symaddr["direct_mode"], struct.pack("<I", c["direct_mode"]))
        for a in CTRL: e.write(a, struct.pack("<I", c["junk"]))
        e.write(SRBC, struct.pack("<I", c["srbc"]))
        if self.started: e.write(self.started, b"\0")
        sd = {"ok": b["sd"], "null": 0, "err": c["errptr"]}[c["sd_kind"]]
        r = e.call(FN, sd, b["arg"])
        self.flag = e.read(self.started, 1)[0] if self.started else None
        self.hi = e.get_reg(UC_MIPS_REG_V1)       # ours returns int64_t: the high word is the sign of the low one
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log)) + tuple(e.read(b[k], n) for k, n in SZ.items()) + \
               (e.read(e.symaddr["direct_mode"], 4),) + tuple(e.read(a, 4) for a in CTRL) + (e.get_reg(UC_MIPS_REG_SP),)


NAMES = ("stop", "ret", "prints") + tuple(SZ) + ("direct_mode", "ctrl_enable", "ctrl_direct", "sp")


def gen(rnd):
    ch = rnd.choice; r32 = lambda: rnd.getrandbits(32)
    c = {k: rnd.randbytes(n) for k, n in SZ.items()}
    c.update(sd_kind=ch(["ok"] * 12 + ["null", "err"]), priv_kind=ch(["ok"] * 12 + ["null", "err"]), errptr=ch([0xfffff001, M, 0xfffffff4, 0xfffff800]),
             state=ch([0, 1, 2, 2, 3, 3, 4, r32()]), enable=ch([0, 0, 1, 1, 1, 2, r32()]), direct_mode=ch([0, 0, 1, 1, 5, M, r32()]),
             spins=ch([1, 1, 2, 3, 7, 40, 1999]), junk=r32(), hang=False, srbc=r32() & ~IVDC_RST)
    return c


def expect_started(c):
    return c["sd_kind"] == "ok" and c["priv_kind"] == "ok" and c["enable"] != 0 and c["state"] != 3 and c["direct_mode"] != 0


def check(V, O, c):
    """list of differing fields, for one case"""
    ro = O.run(c); srbc = struct.unpack("<I", O.e.read(SRBC, 4))[0]
    want = [(1, c["srbc"] | IVDC_RST, 2000)] if c["hang"] else []
    if O.pulses != want or srbc != c["srbc"]: return ["CPM pulses %s srbc %#x, want %s srbc %#x" % (O.pulses, srbc, want, c["srbc"])]
    lines = [b"\x014t41: ivdc: reset not done after 20 ms, CPM reset and retry: %d\n"] if c["hang"] else []
    if c["hang"] == "dead": lines.append(b"\x014t41: ivdc: reset not done after the retry (0x00=%#x 0x5c=%#x), direct mode not started\n")
    if O.lines != lines: return ["kernel log %s" % (O.lines,)]
    if c["hang"] == "freed":
        if O.passes != 3: return ["freed: %d passes after the pulse, want 3 (second block reset)" % O.passes]
        c = dict(c, hang=False, spins=3)        # from here on like a good start of the vendor
    if c["hang"]:                               # ours only: the reset bit never clears
        old = struct.unpack("<I", c["regs"][0x5c:0x60])[0]; w = lambda off: struct.unpack("<I", ro[5][off:off + 4])[0]
        ok = ro[0] is None and ro[1] == (-5 & M) and O.hi == M and O.flag == 1 and struct.unpack("<I", ro[4][432:436])[0] == c["state"] and \
            w(0) == 1 and w(0x70) == 0x30 and w(0x88) == 0x30 and w(0x5c) == (0 if old & 1 else old)       # #1262: memory mode cleared
        return [] if ok else ["hang: ret %s started %s regs %#x %#x %#x %#x" % (ro[1], O.flag, w(0), w(0x5c), w(0x70), w(0x88))]
    rv = V.run(c)
    if rv[0] is not None: sys.exit("oracle: the vendor function stopped: %s" % rv[0])
    d = ["%s: vendor %s ours %s" % (NAMES[i], str(rv[i])[:120], str(ro[i])[:120]) if not isinstance(rv[i], bytes) else
         "%s +%#x" % (NAMES[i], next(k for k in range(len(rv[i])) if rv[i][k] != ro[i][k])) for i in range(len(rv)) if rv[i] != ro[i]]
    if O.flag is not None and O.flag != (1 if expect_started(c) else 0): d.append("t41_ivdc_started %d" % O.flag)
    if ro[0] is None and O.hi != (M if ro[1] >> 31 else 0): d.append("high word of our int64_t result %#x" % O.hi)
    return d


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, loop_head=0xc0); O = Side(a.ours)
    if struct.unpack("<I", V.e.read(V.e.symaddr[FN] + 0xc0, 4))[0] != 0x8c820000: sys.exit("oracle: vendor loop head +0xc0 is not 'lw v0,0(a0)'")
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    cases = [gen(rnd) for _ in range(a.n)]
    for i in range(0, len(cases), 23):
        if expect_started(cases[i]): cases[i]["hang"] = "freed" if i // 23 % 2 else "dead"; cases[i]["spins"] = 1 << 30
    bad = 0
    for n, c in enumerate(cases):
        d = check(V, O, c)
        if d:
            bad += 1
            if bad <= 6: print("case %d sd=%s priv=%s enable=%#x state=%#x mode=%#x spins=%d differs: %s" % (n, c["sd_kind"], c["priv_kind"], c["enable"], c["state"], c["direct_mode"], c["spins"], d))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t41_ivdc_init: %d cases (%d stuck resets, ours only, %d freed by the CPM), %d mismatches; vendor insns run %d/%d; never run: %s" % (a.n,
          sum(c["hang"] is not False for c in cases), sum(c["hang"] == "freed" for c in cases), bad, len(seen), size // 4, " ".join("+%x" % (x - VA) for x in miss[:16]) or "-"))
    if bad: sys.exit(1)
    if a.mutate:
        if not report(FN, mutate_run(O.e, FN, a.mutate, rnd, lambda: any(check(V, O, c) for c in cases[:600]))): sys.exit(2)
    sys.exit(0)


if __name__ == "__main__":
    main()
