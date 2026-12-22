#!/usr/bin/env python3
"""oracle_t40_small_1222.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40] [--only NAME]

Two small T40 functions, the vendor tx-isp-t40.ko against ours (OUR_T40_O from tests/t40_recovered_o.sh --noinline)
in Unicorn (openimp #539):
  tisp_s_module_control(vinum, word): the module bypass word.  Random old register value (system_reg_read), random
      day / night flag and uninitialised-module masks (tparams_status -> two words per sensor).
  tisp_lce_curve_init_default(sensor): the LCE start curves.  A random 13 KiB parameter block per sensor.
Every callee is answered here (each with its own result value) and logged with its arguments.  Compared: return
value, ordered callee log, the parameter block / mask bytes after the call.  Coverage: vendor instructions run.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; PARSZ = 13000
CALLEES = {"system_reg_write": (2, 0x5157), "tisp_mdns_start": (1, 0x1111), "tisp_lce_top_change_state": (1, 0x2222),
           "tisp_mdns_reg_trig": (1, 0x3333), "tisp_lce_write_all_reg": (1, 0x4444)}
FNS = ("tisp_s_module_control", "tisp_lce_curve_init_default")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.c = None
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        for name, (na, rv) in CALLEES.items(): put(name, lambda _, name=name, na=na, rv=rv: self.h(name, na, rv))
        put("system_reg_read", lambda _: self.h("system_reg_read", 1, self.c["old"])); put("isp_printf", self.h_print)
        for fn in FNS:
            if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (path, fn))
        def var(*names):
            for n in names:
                if n in e.symaddr: return e.symaddr[n]
            sys.exit("%s: none of %s" % (path, names))
        self.status = var("tparams_status", "tparams_status_storage"); self.dn = var("day_night", "day_night_storage")
        self.lce = (var("lce_main_save_para"), var("lce_seco_save_para"))
    def g(self, r): return self.e.get_reg(r)
    def h(self, name, na, rv):
        self.log.append((name,) + tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1)[:na])); return (rv, self.g(UC_MIPS_REG_V1))
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); d = self.e.read(self.g(UC_MIPS_REG_A1), 80); st = struct.unpack("<2I", self.e.read(sp + 16, 8))
        s = lambda a: self.e.read(a, 24).split(b"\0")[0]
        self.log.append(("isp_printf", self.g(UC_MIPS_REG_A0), d.split(b"\0")[0], s(self.g(UC_MIPS_REG_A2)), self.g(UC_MIPS_REG_A3), s(st[0]), st[1]))
        return (0x7777, self.g(UC_MIPS_REG_V1))
    def run(self, fn, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []
        masks = [e.alloc(16, c["masks"][k]) for k in range(2)]; par = [e.alloc(PARSZ, c["par"][k]) for k in range(2)]
        e.write(self.status, struct.pack("<2I", *masks)); e.write(self.dn, struct.pack("<2I", *c["dn"]))
        for k in range(2): e.write(self.lce[k], struct.pack("<I", par[k]))
        r = e.call(fn, *c["args"])
        v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        if v0 is not None and par[0] <= v0 < par[1] + PARSZ: v0 = ("par", v0 - par[0])
        return (r.stop, v0, tuple(self.log), tuple(e.read(p, PARSZ) for p in par), tuple(e.read(m, 16) for m in masks))


def gen(rnd, fn):
    ch = rnd.choice; old = rnd.randrange(1 << 32); vin = ch([0, 0, 1])
    word = ch([old, old ^ 0x2000, old ^ 0x80, old ^ 0x200000, old ^ 0x202080, rnd.randrange(1 << 32), old ^ (1 << rnd.randrange(32))])
    def mask():     # the masks of the modules the tuning file initialises: often satisfied by the word
        return ch([M, M, ~word & M | rnd.randrange(1 << 32), (~word | 0xffc00000) & M, rnd.randrange(1 << 32), 0])
    c = {"old": old, "dn": [ch([0, 0, 1, 2]), ch([0, 1])], "masks": [struct.pack("<4I", mask(), mask(), 0, 0) for _ in range(2)],
         "par": [rnd.randbytes(PARSZ) for _ in range(2)]}
    c["args"] = (vin, word) if fn == FNS[0] else (ch([0, 0, 1, 2, 0x80000000]),)
    return c


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--only", default="")
    a = ap.parse_args(); V = Side(a.vendor); O = Side(a.ours); rc = 0
    for fn in FNS:
        if a.only and a.only != fn: continue
        VA = V.e.symaddr[fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
        seen = set(); hk = V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
        rnd = random.Random(a.seed); bad = 0; n = a.n if fn == FNS[0] else max(a.n // 10, 20)
        for k in range(n):
            c = gen(rnd, fn); rv = V.run(fn, c); ro = O.run(fn, c)
            if rv[0] is not None: sys.exit("oracle: the vendor %s stopped in case %d: %s" % (fn, k, rv[0]))
            if rv != ro:
                bad += 1
                if bad <= 3:
                    i = next(i for i in range(5) if rv[i] != ro[i])
                    print("%s case %d args %s differs in %s: vendor %s ours %s" % (fn, k, c["args"], ("stop", "ret", "log", "par", "masks")[i],
                          str(rv[i])[:300] if i < 3 else "bytes", str(ro[i])[:300] if i < 3 else "bytes"))
        V.e.uc.hook_del(hk); miss = sorted(set(range(VA, VA + size, 4)) - seen)
        print("oracle_t40_small_1222 %s: %d cases, %d mismatches; vendor insns run %d/%d%s" % (fn, n, bad, len(seen), size // 4,
              ("; never run %d in +%x..+%x" % (len(miss), miss[0] - VA, miss[-1] - VA)) if miss else ""))
        rc |= 1 if bad else 0
    sys.exit(rc)


if __name__ == "__main__":
    main()
