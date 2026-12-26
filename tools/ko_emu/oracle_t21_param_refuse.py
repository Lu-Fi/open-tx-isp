#!/usr/bin/env python3
"""oracle_t21_param_refuse.py VENDOR_T21_KO OUR_NOINL_O [--only NAME]   (openimp #539, #1989)

The refused ids of the T21 tuning table entries tisp_*_param_array_get / _set, stock against ours: same return value and the
same rendered log line (level, format, function name, line, id in the stock order).  Ids: every id 0..0x1ff plus edge
values; an id counts as refused when the stock function prints and returns without another call.  The accepted ids are
compared by the specs tests/t21pa_*.spec.
"""
import os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_V1

M = 0xffffffff; IDS = list(range(0x200)) + [0x200, 0x7fffffff, 0x80000000, M]
MUST = ("tisp_clm_param_array_set", "tisp_defog_param_array_get")      # the two that no other oracle runs


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=20000); self.log = []
        for n in ("isp_printf",):
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
            e.hle[n] = self.h_print
        self.names = {n for n, a in e.symaddr.items() if a is not None and re.fullmatch(r"tisp_\w+_param_array_(get|set)", n)}
    def h_print(self, _):
        e = self.e; g = e.get_reg; reg = [g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)] + list(struct.unpack("<4I", e.read(g(UC_MIPS_REG_SP) + 16, 16)))
        s = lambda a: e.read(a, 160).split(b"\0")[0].decode("latin1"); it = iter(reg[2:])
        self.log.append((reg[0], re.sub(r"%([sd])", lambda m: s(next(it)) if m.group(1) == "s" else str(next(it)), s(reg[1])))); return (0, g(UC_MIPS_REG_V1))
    def run(self, name, i):
        e = self.e; e.heap_reset(); self.log = []; b = e.alloc(8192, bytes(8192)); n = e.alloc(16, bytes(16))
        try: r = e.call(name, i, b, n)
        except Exception as x: return ("exception", str(x)[:60], ())
        return ("stop", str(r.stop)[:60], tuple(self.log)) if r.stop is not None else ("ret", e.get_reg(UC_MIPS_REG_V0), tuple(self.log))


def main():
    V, O = Side(sys.argv[1]), Side(sys.argv[2]); bad = total = 0; fns = sorted(V.names & O.names); seen = {}
    only = sys.argv[4] if sys.argv[3:4] == ["--only"] else None
    if only: fns = [f for f in fns if f == only]
    for f in fns:
        k = 0
        for i in IDS:
            v = V.run(f, i)
            if v[0] != "ret" or len(v[2]) != 1 or v[1] != M: continue
            k += 1; o = O.run(f, i)
            if v != o:
                bad += 1
                if bad < 6: print("%s id %#x: stock %s ours %s" % (f, i, v, o))
        seen[f] = k; total += k
    for f in [only] if only else MUST:
        if seen.get(f, 0) < 400: sys.exit("oracle_t21_param_refuse: %s: only %d refused ids run" % (f, seen.get(f, 0)))
    print("oracle_t21_param_refuse: %d functions, %d refused ids, %d mismatches (%s)" % (len(fns), total, bad, " ".join("%s:%d" % (f[5:].replace("_param_array", ""), n) for f, n in seen.items())))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
