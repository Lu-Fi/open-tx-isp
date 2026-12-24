#!/usr/bin/env python3
"""oracle_t41_pm_1671.py STOCK_T41_KO OURS_O [--n 2000] [--seed 1671] [--no-ack 3]

openimp #1671 / #539: T41 ispcore_resume_module / ispcore_suspend_module, stock (tx-isp-t41.ko a7149dfe 0x72860 /
0x72b24) vs our compiled driver object, in Unicorn with KSEG0 pointers.
Inputs: core NULL / ERR_PTR / live, isp (core+268) NULL / ERR_PTR / live, state isp+296 incl. negative and
INT_MIN/INT_MAX (stock compares it signed: slti), 16 child slots at isp+60 (NULL / ERR_PTR / live subdev with
internal ops NULL / callback NULL / callback returning 0, -515, an error or a random value), register reads
(0xf0008, 0x200, the 0x204 ack after 0..3 polls).
Logged: every isp_printf (level, format text, function text, line, stack args), clks_ops, resume_all / suspend_all,
interrupts enable / disable, ipc_triger, child callbacks (slot, sd), system_reg_read / write.  Compared: call log,
return value, msca_pm_work_en, the word at 0xb3380000.  Exit 0 = all equal.
--no-ack K (openimp #1895, beyond vendor): K suspend cases whose 0x204 ack never comes.  Stock must not return (it
polls forever: at the 400000-instruction cap it is still reading 0x204 and never called tisp_suspend_all); ours must return 0 after exactly 100000 reads of 0x204, print the
timeout warning and still call tisp_suspend_all(0).  Nothing of the vendor module is
stored here."""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_SP)
M32 = 0xffffffff
LOW, KS0 = 0x01000000, 0x81000000      # low physical window, seen through KSEG0
MSCA = 0x13380000                      # physical page of the 0xb3380000 (KSEG1) store
CB = 0xe000                            # child callback trap slots (KSEG0 code addresses, 16 x 16 bytes)

class Side:
    def __init__(self, path, ours, mutate=None):
        self.e = e = KoEmu(path); self.log = []; self.st = {}
        e.uc.mem_map(LOW, 0x10000); e.uc.mem_map(MSCA, 0x1000)
        L = self.log
        def cstr(p):
            try: return e.read(p, 48).split(b"\0")[0]
            except Exception: return p
        def stk(i): return struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16 + 4 * i, 4))[0]
        def trap(names, fn):
            for name in (names if isinstance(names, tuple) else (names,)):
                if name in e.stubs:
                    e.hle[name] = lambda emu: (fn() or 0) & M32
                elif name in e.symaddr:
                    ad = e.addr(name)
                    def h(uc, addr, size, ud):
                        r = fn(); uc.reg_write(UC_MIPS_REG_V0, (r or 0) & M32); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
                    e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
                else:
                    continue
                return
            raise SystemExit("oracle_t41_pm_1671: %s not found in %s" % (names, path))
        A = lambda r: e.get_reg(r)
        def printf():
            lv = A(UC_MIPS_REG_A0); t = ("printf", lv, cstr(A(UC_MIPS_REG_A1)), cstr(A(UC_MIPS_REG_A2)), A(UC_MIPS_REG_A3))
            if lv == 2: t += (cstr(stk(0)), stk(1), stk(2))
            L.append(t)
        trap("isp_printf", printf)
        trap("ispcore_clks_ops", lambda: L.append(("clks", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        trap("tisp_resume_all", lambda: L.append(("resume_all", A(UC_MIPS_REG_A0))))
        trap("tisp_suspend_all", lambda: L.append(("suspend_all", A(UC_MIPS_REG_A0))))
        trap("isp_interrupts_enable", lambda: L.append(("irq_on", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        trap("isp_interrupts_disable", lambda: L.append(("irq_off", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        trap("tisp_ipc_triger", lambda: L.append(("ipc", A(UC_MIPS_REG_A0))))
        trap("system_reg_write", lambda: L.append(("wr", A(UC_MIPS_REG_A0), A(UC_MIPS_REG_A1))))
        def rd():
            r = A(UC_MIPS_REG_A0); L.append(("rd", r))
            if r == 0x204:
                if self.st.get("noack"): return 0
                self.st["polls"] -= 1; return 1 if self.st["polls"] < 0 else self.st["ack0"]
            return self.st["reg"].get(r, 0)
        trap("system_reg_read", rd)
        for i in range(16):
            ad = KS0 + CB + 16 * i
            def h(uc, addr, size, ud, i=i):
                L.append(("child", i, A(UC_MIPS_REG_A0))); uc.reg_write(UC_MIPS_REG_V0, self.st["cbret"][i] & M32)
                uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, begin=ad, end=ad)
        if ours:
            for n in ("t41_heapwatch_mark", "t41_note"):
                if n in e.symaddr or n in e.stubs: trap(n, lambda: 0)
            if any(n in e.symaddr or n in e.stubs for n in ("printk", "_printk")):
                trap(("printk", "_printk"), lambda: L.append(("printk", cstr(A(UC_MIPS_REG_A0)))))
        self.pm = e.addr("msca_pm_work_en")
    def run(self, fn, mem, core, st, pm0):
        e = self.e; del self.log[:]; self.st = dict(st)
        e.write(LOW, mem); e.write(MSCA, b"\0" * 4); e.write(self.pm, struct.pack("<I", pm0))
        r = e.call(fn, core)
        out = (("stop", r.stop) if r.stop else ("ret", r.v0 & M32),
               struct.unpack("<I", e.read(self.pm, 4))[0], struct.unpack("<I", e.read(MSCA, 4))[0], e.read(LOW, 0x10000))
        return out, list(self.log)

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--no-ack", type=int, default=0); ap.add_argument("--seed", type=int, default=1671)
a = ap.parse_args(); rnd = random.Random(a.seed)
V, O = Side(a.stock, False), Side(a.ours, True)
# coverage: every stock instruction of both functions must run at least once
cov, rng = set(), []
for n in ("ispcore_resume_module", "ispcore_suspend_module"):
    sym = [x for x in V.e.elf.get_section_by_name(".symtab").iter_symbols() if x.name == n][0]
    lo = V.e.addr(n); rng.append((lo, lo + sym["st_size"]))
    V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: cov.add(ad), begin=lo, end=lo + sym["st_size"] - 1)
ERR = lambda: (-rnd.randrange(1, 4096)) & M32
bad = 0; cnt = {}
for k in range(a.n):
    fn = ("ispcore_resume_module", "ispcore_suspend_module")[k % 2]
    mem = bytearray(rnd.getrandbits(8) for _ in range(0x10000))
    core, isp = 0x100, 0x400
    c = rnd.random()
    core_arg = 0 if c < 0.03 else ERR() if c < 0.06 else KS0 + core
    c = rnd.random()
    struct.pack_into("<I", mem, core + 268, 0 if c < 0.04 else ERR() if c < 0.08 else KS0 + isp)
    struct.pack_into("<I", mem, isp + 296, rnd.choice((-5, -1, 0, 1, 2, 2, 3, 3, 4, 7, 0x7fffffff, -0x80000000,
                                                       rnd.getrandbits(32))) & M32)
    cbret = [rnd.choice((0, 0, -515, -515, -22, -1, 1, rnd.getrandbits(32))) for _ in range(16)]
    allok = rnd.random() < 0.3              # mostly-good walks reach the end of the 16 slots
    for i in range(16):
        sd, ops, internal = 0x1000 + 0x180 * i, 0x9000 + 0x40 * i, 0xb000 + 0x40 * i
        c = rnd.random()
        struct.pack_into("<I", mem, isp + 60 + 4 * i, 0 if c < 0.15 else ERR() if c < 0.25 else KS0 + sd)
        struct.pack_into("<I", mem, sd + 252, KS0 + ops)
        c = rnd.random()
        struct.pack_into("<I", mem, ops + 16, 0 if c < 0.1 else KS0 + internal)
        for off in (8, 12):
            struct.pack_into("<I", mem, internal + off, 0 if rnd.random() < 0.15 else KS0 + CB + 16 * i)
        if allok and cbret[i] not in (0, -515): cbret[i] = rnd.choice((0, -515))
    st = {"cbret": cbret, "polls": rnd.randrange(4), "ack0": rnd.choice((0, 2, 0xfffffffe)),
          "reg": {0xf0008: rnd.getrandbits(32), 0x200: rnd.getrandbits(32)}}
    pm0 = rnd.getrandbits(32)
    v, o = V.run(fn, bytes(mem), core_arg, st, pm0), O.run(fn, bytes(mem), core_arg, st, pm0)
    key = "%s %s" % (fn.split("_")[1], v[0][0][0] == "ret" and ("err" if v[0][0][1] >> 31 else "walk" if any(t[0] == "child" for t in v[1]) else "early" if not v[1] else "nochild"))
    cnt[key] = cnt.get(key, 0) + 1
    if v != o:
        bad += 1
        if bad <= 3:
            print("case %d %s(core %#x) mismatch:\n vendor %s %s\n ours   %s %s" % (k, fn, core_arg, v[0][:3], v[1][:12], o[0][:3], o[1][:12]))
noack_bad = 0
for k in range(a.no_ack):
    mem = bytearray(rnd.getrandbits(8) for _ in range(0x10000))
    core, isp = 0x100, 0x400
    struct.pack_into("<I", mem, core + 268, KS0 + isp); struct.pack_into("<I", mem, isp + 296, 2 + k)
    for i in range(16): struct.pack_into("<I", mem, isp + 60 + 4 * i, 0)
    st = {"cbret": [0] * 16, "polls": 0, "ack0": 0, "noack": True, "reg": {0xf0008: 0x5a5a, 0x200: 0}}
    mx = V.e.max_insns; V.e.max_insns = 400000
    v = V.run("ispcore_suspend_module", bytes(mem), KS0 + core, st, 0)
    V.e.max_insns = mx
    o = O.run("ispcore_suspend_module", bytes(mem), KS0 + core, st, 0)
    reads = sum(1 for t in o[1] if t == ("rd", 0x204))
    # stock still polling at the cap: no suspend_all, the log ends in 0x204 reads (the cap ends the run without a stop
    # reason in the fast mode, so the return value alone does not tell)
    vreads = sum(1 for t in v[1] if t == ("rd", 0x204))
    ok_v = ("suspend_all", 0) not in v[1] and v[1][-1:] == [("rd", 0x204)] and vreads > 1000
    ok_o = (o[0][0] == ("ret", 0) and reads == 100000 and ("suspend_all", 0) in o[1]
            and any(t[0] == "printk" and isinstance(t[1], bytes) and b"suspend idle timeout" in t[1] for t in o[1]))
    if not (ok_v and ok_o):
        noack_bad += 1
        print("no-ack case %d: stock %s reads %d (want: still polling), ours %s reads %d tail %s" % (k, v[0][0], vreads, o[0][0], reads, o[1][-3:]))
if a.no_ack:
    print("oracle_t41_pm_1671 no-ack: %d cases, stock never returns, ours bounded: %d bad" % (a.no_ack, noack_bad))
    bad += noack_bad
tot = sum((hi - lo) // 4 for lo, hi in rng); miss = [V.e.where(x) for lo, hi in rng for x in range(lo, hi, 4) if x not in cov]
print("stock coverage %d/%d instructions%s" % (tot - len(miss), tot, (" missing " + " ".join(miss[:8])) if miss else ""))
print("oracle_t41_pm_1671: %d cases (%s), %d mismatches" % (a.n, ", ".join("%s %d" % kv for kv in sorted(cnt.items())), bad + len(miss)))
sys.exit(1 if bad else 0)
