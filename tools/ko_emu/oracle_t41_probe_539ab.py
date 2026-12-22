#!/usr/bin/env python3
"""oracle_t41_probe_539ab.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor tx_isp_probe (tx-isp-t41.ko 0x16e7c: allocate the ISP device block, match the platform devices of the
platform data against the six ISP drivers and register them, module init, misc device "tx-isp", /proc/jz/isp,
graph, memory pool) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn
(openimp #539, #1740).
State per case: a platform device with platform data (or none), 0..17 platform devices with names from a small
pool, six driver entries (name, optional probe; logged with its one argument) written into isp_drivers of each side, random bytes in the device
block, and the answers of the helpers: private_kmalloc (block or NULL), private_platform_device_register,
tx_isp_module_init, private_misc_register (0, positive or an error), private_jz_proc_mkdir (directory or NULL),
tx_isp_create_graph_and_nodes.  Every helper is trapped on both sides, logged with its arguments and answered
alike; error prints are logged with their line number and extra arguments.
Not compared (ours on purpose): the final "probe ok" print (ours adds the build id) and t41_procwatch_start /
t41_procwatch_stop (our /proc watchdog).  Our tx_isp_bringup_level stays at its default 3 (graph + memory pool).
Compared: the return value, the ordered call log, every byte of the data region after the call (pointers to
strings and to tx_isp_fops by what they point at), globe_ispdev and proc_isp.
Coverage: all vendor instructions of the function must have run.
--mutate K (1..9): OUR side gets a changed input or helper answer; every mutant must show mismatches.  A mutant
is judged by what the function did (return, calls, bytes it changed), not by its changed input.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FN = "tx_isp_probe"; KVA = 0x81000000; KSZ = 0x2000; M = 0xffffffff
PDEV, PDATA, PARR, PLAT, NAME, DRV, DNAME, DEV = 0, 0x100, 0x140, 0x200, 0x600, 0x800, 0x900, 0x1000
DEVSZ = 0x13c; PROCDIR = 0x81a00000
HELP = ("private_kmalloc", "private_platform_device_register", "private_spin_lock_init", "tx_isp_module_init", "tx_isp_module_deinit",
        "private_misc_register", "private_misc_deregister", "private_jz_proc_mkdir", "private_proc_remove", "private_platform_set_drvdata",
        "tx_isp_create_graph_and_nodes", "isp_mem_init", "tx_isp_unregister_platforms", "private_kfree", "drv_hook")
QUIET = ("t41_procwatch_start", "t41_procwatch_stop", "printk")
POOL = (b"tx-isp-vin", b"tx-isp-csi", b"tx-isp-vic", b"tx-isp-core", b"tx-isp-fs", b"tx-isp-vi", b"tx-isp-vicx", b"", b"isp-w02", b"Tx-isp-vin")


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in HELP + QUIET + ("isp_printf",):
            e.hle[n] = (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n)
            for k, ad in e.symaddr.items():                        # every definition of the name (the vendor ko has two tx_isp_module_init)
                if k == n or k.startswith(n + "@"): e.stubname[ad] = n
        self.hook = e._stub("drv_hook")
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
        self.fops = e.symaddr["tx_isp_fops"]
    def trap(self, name):
        e = self.e; c = self.c; a0, a1 = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        if name in QUIET: return 0
        if name == "isp_printf":
            if a0 != 2: return 0                                   # the "probe ok" line
            line = e.get_reg(UC_MIPS_REG_A3); sp = e.get_reg(UC_MIPS_REG_SP); st = struct.unpack("<4I", e.read(sp + 16, 16))
            extra = {2462: st[2:3], 2911: st[2:4]}.get(line, ())
            self.log.append((name, line, st[1]) + tuple(extra)); return 0
        if name == "private_kmalloc": self.log.append((name, a0, a1)); return KVA + DEV if c["alloc"] else 0
        if name == "private_platform_device_register": k = self.regs; self.regs += 1; self.log.append((name, a0)); return c["reg"][k % len(c["reg"])]
        if name == "tx_isp_module_init": self.log.append((name, a0, a1)); return c["minit"]
        if name == "private_misc_register": self.log.append((name, a0)); return c["misc"]
        if name == "private_jz_proc_mkdir": self.log.append((name, self.cstr(a0))); return c["proc"]
        if name == "tx_isp_create_graph_and_nodes": self.log.append((name, a0)); return c["graph"]
        if name == "private_platform_set_drvdata": self.log.append((name, a0, a1)); return 0
        if name == "isp_mem_init": self.log.append((name,)); return 0x81b00000
        self.log.append((name, a0)); return 0
    def cstr(self, a):
        if not a: return None
        out = b""
        while len(out) < 32:                                        # byte by byte: the string may end a mapped section
            ch = self.e.read(a + len(out), 1)
            if ch == b"\0": break
            out += ch
        return out
    def run(self, c, mem=None, over=None):
        e = self.e; self.c = dict(c, **(over or {})); self.log = []; self.regs = 0; m = bytearray(mem or c["mem"])
        for j in range(6):                                          # the hook words of the driver entries name this side's trap
            if m[DRV + 0x20 * j] & 1: m[DRV + 0x20 * j:DRV + 0x20 * j + 4] = struct.pack("<I", self.hook)
            else: m[DRV + 0x20 * j:DRV + 0x20 * j + 4] = bytes(4)
        e.write(KVA, m); e.write(e.symaddr["isp_drivers"], b"".join(struct.pack("<I", KVA + DRV + 0x20 * j) for j in range(6)))
        e.write(e.symaddr["globe_ispdev"], struct.pack("<I", 0x11112222)); e.write(e.symaddr["proc_isp"], struct.pack("<I", 0x33334444))
        r = e.call(FN, KVA + PDEV); out = bytearray(e.read(KVA, KSZ)); marks = []
        if self.c["alloc"]:
            for off in (0x10, 0x108):                               # misc name, version string
                p = struct.unpack("<I", out[DEV + off:DEV + off + 4])[0]
                if p and not KVA <= p < KVA + KSZ and e.where(p): marks.append((off, self.cstr(p))); out[DEV + off:DEV + off + 4] = b"STR!"
            for off in (0x14, 0x34):
                if struct.unpack("<I", out[DEV + off:DEV + off + 4])[0] == self.fops: out[DEV + off:DEV + off + 4] = b"FOPS"
        for j in range(6): out[DRV + 0x20 * j:DRV + 0x20 * j + 4] = m[DRV + 0x20 * j:DRV + 0x20 * j + 4] = bytes(4)
        g = struct.unpack("<I", e.read(e.symaddr["globe_ispdev"], 4))[0], struct.unpack("<I", e.read(e.symaddr["proc_isp"], 4))[0]
        return (r.stop, e.get_reg(UC_MIPS_REG_V0) if r.stop is None else 0, tuple(self.log), tuple(marks), g, bytes(out)), bytes(m)


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    w(PDEV + 92, 0 if rnd.random() < 0.04 else KVA + PDATA)
    mem[PDATA + 4] = ch([0, 1, 2, 3, 4, 5, 6, 6, 8, 16, 16, 17, 40]) if rnd.random() < 0.5 else rnd.randrange(0, 7); w(PDATA + 8, KVA + PARR)
    names = [ch(POOL[:6]) if rnd.random() < 0.8 else ch(POOL) for _ in range(17)]
    for i in range(17):
        w(PARR + 4 * i, KVA + PLAT + 0x20 * i); w(PLAT + 0x20 * i, KVA + NAME + 0x10 * i); mem[NAME + 0x10 * i:NAME + 0x10 * i + 0x10] = names[i].ljust(16, b"\0")
    dn = list(POOL[:5]) + [ch(POOL)]
    if rnd.random() < 0.3: rnd.shuffle(dn)
    for j in range(6):
        mem[DRV + 0x20 * j:DRV + 0x20 * j + 4] = bytes([rnd.random() < 0.6, 0, 0, 0]); w(DRV + 0x20 * j + 20, KVA + DNAME + 0x10 * j)
        mem[DNAME + 0x10 * j:DNAME + 0x10 * j + 0x10] = dn[j].ljust(16, b"\0")
    err = lambda: ch([-12 & M, -16 & M, -22 & M, 1, 0x80000000])
    return {"mem": bytes(mem), "alloc": rnd.random() < 0.95, "reg": ch([[0]] * 7 + [[err()], [0, err()], [0, 0, 0, err()]]),
            "minit": 0 if rnd.random() < 0.85 else err(), "misc": ch([0, 0, 0, 0, 0, 0, 5, 0x7fffffff, -16 & M, -22 & M, 0x80000000, M]),
            "proc": PROCDIR if rnd.random() < 0.85 else 0, "graph": 0 if rnd.random() < 0.8 else err()}


def mutated(c, k):
    m = bytearray(c["mem"]); num = m[PDATA + 4]; live = c["alloc"] and struct.unpack("<I", m[PDEV + 92:PDEV + 96])[0] and num <= 16
    full = live and c["reg"] == [0] and c["minit"] == 0
    if k == 1 and full and c["misc"] < 0x80000000: return None, {"misc": -16 & M}       # the misc device is refused
    if k == 2 and live and c["reg"] == [0] and c["minit"] == 0: return None, {"minit": -12 & M}
    if k == 3 and full and c["misc"] < 0x80000000 and c["proc"]: return None, {"proc": 0}
    if k == 4 and full and c["misc"] < 0x80000000 and c["proc"] and c["graph"] == 0: return None, {"graph": -22 & M}
    if k == 5 and live and num: m[PDATA + 4] = num - 1; return bytes(m), None             # one platform device fewer
    if k == 6 and live and num: m[NAME] ^= 0x20; return bytes(m), None                    # the first device name changes
    if k == 7 and live and num and c["reg"] == [0]: return None, {"reg": [-16 & M]}
    if k == 8 and live and num:                                                           # the hooks go away
        for j in range(6): m[DRV + 0x20 * j] = 0
        return bytes(m), None
    if k == 9 and c["alloc"]: return None, {"alloc": False}
    return None


def delta(before, after):
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; ran = 0
    lvl = struct.unpack("<i", O.e.read(O.e.symaddr["tx_isp_bringup_level"], 4))[0]
    if lvl != 3: sys.exit("oracle: our tx_isp_bringup_level is %d, expected the default 3" % lvl)
    for n in range(a.n):
        c = gen(rnd, n); mem = over = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, over = mu
        (rv, bv), (ro, bo) = V.run(c), O.run(c, mem, over); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if a.mutate: rv = rv[:-1] + (delta(bv, rv[-1]),); ro = ro[:-1] + (delta(bo, ro[-1]),)
        if rv != ro:
            bad += 1
            if bad <= a.show and not a.mutate:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                offs = sorted({i & ~3 for i in range(KSZ) if rv[5][i] != ro[5][i]})
                print("case %d misc %#x minit %#x proc %#x graph %#x: stop %s return vendor %#x ours %#x; call %d of %d/%d: vendor %s ours %s; marks %s; globals %s; %d words differ%s" % (
                      n, c["misc"], c["minit"], c["proc"], c["graph"], ro[0], rv[1], ro[1], k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1],
                      "same" if rv[3] == ro[3] else "%s / %s" % (rv[3], ro[3]), "same" if rv[4] == ro[4] else "%s / %s" % (rv[4], ro[4]), len(offs),
                      (", first +%#x" % offs[0]) if offs else ""))
    if a.mutate:
        print("oracle_t41_probe_539ab: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_probe_539ab: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (a.n, bad, len(V.seen), V.size // 4,
          " ".join("+%x" % x for x in miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
