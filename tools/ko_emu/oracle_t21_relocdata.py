#!/usr/bin/env python3
"""oracle_t21_relocdata.py <vendor tx-isp-t21.ko> <our tx_isp_t21_recovered.o> [--all] [-v]

Binary oracle for the run-time data linking of the T21 driver (Lu-Fi/openimp#539, #1769).

The vendor module gets its pointers inside .data from the module loader (.rel.data).  Our driver keeps the
same objects as byte arrays and sets the pointers in regtrace_patch_relocated_data(), the first thing
init_module() does.  This oracle runs our init_module() in Unicorn up to its first kernel call and
compares the result with the vendor relocations:

  tparams, tparams_day, tparams_night (always): the whole 0x6640-byte prefix of each object must equal
      the vendor .data bytes with the 409 vendor relocations applied to OUR object address
      (3 * 0x6640 bytes, 3 * 409 pointers; vacuity: every vendor relocation must be inside the object).
  --all: every other vendor .rel.data relocation whose holder symbol exists in our object is compared
      by target (symbol + offset, or string contents).  Informational list, exit code unchanged.

Exit 0 = equal, 1 = mismatch, 2 = usage / harness fault.
"""
import sys, os, struct, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from elftools.elf.elffile import ELFFile
from ko_emu import KoEmu

OBJS = ("tparams", "tparams_day", "tparams_night")
PREFIX = 0x6640
NDIR = 409
R_MIPS_32 = 2


class Vendor:
    def __init__(self, path):
        self.e = e = ELFFile(open(path, "rb"))
        self.st = st = e.get_section_by_name(".symtab")
        self.secs = list(e.iter_sections())
        self.di = [i for i, s in enumerate(self.secs) if s.name == ".data"][0]
        self.data = self.secs[self.di].data()
        self.bysec = {}
        for s in st.iter_symbols():
            sh = s["st_shndx"]
            if isinstance(sh, int) and s.name and s["st_info"]["type"] in ("STT_OBJECT", "STT_FUNC"):
                self.bysec.setdefault(sh, []).append((s["st_value"], s["st_size"], s.name))
        for v in self.bysec.values(): v.sort()
        rel = e.get_section_by_name(".rel.data")
        self.relocs = []
        for r in rel.iter_relocations():
            if r["r_info_type"] != R_MIPS_32: raise SystemExit("unexpected reloc type %d" % r["r_info_type"])
            sym = st.get_symbol(r["r_info_sym"])
            self.relocs.append((r["r_offset"], sym, struct.unpack_from("<I", self.data, r["r_offset"])[0]))
        self.relocs.sort(key=lambda t: t[0])

    def sym(self, name):
        for s in self.st.iter_symbols():
            if s.name == name and s["st_shndx"] == self.di: return s["st_value"], s["st_size"]
        raise SystemExit("vendor symbol %s missing" % name)

    def locate(self, sh, off):
        """(name, offset) of the symbol covering off in section sh, or None"""
        v = self.bysec.get(sh, [])
        i = bisect.bisect_right(v, (off, 1 << 40, "")) - 1
        if i >= 0 and (v[i][0] <= off < v[i][0] + max(v[i][1], 1)): return v[i][2], off - v[i][0]
        return None

    def target(self, sym, addend):
        """canonical target of a relocation: ('sym', name, off) / ('str', bytes) / ('?', text)"""
        sh = sym["st_shndx"]
        if not isinstance(sh, int): return ("ext", sym.name, addend)
        off = addend + (0 if sym["st_info"]["type"] == "STT_SECTION" else sym["st_value"])
        sec = self.secs[sh]
        if sec.name.startswith(".rodata.str"):
            d = sec.data(); return ("str", d[off:d.index(b"\0", off)])
        hit = self.locate(sh, off)
        if hit: return ("sym", hit[0], hit[1])
        return ("?", "%s+%#x" % (sec.name, off))


def run_ours(path):
    e = KoEmu(path, max_insns=20_000_000)
    r = e.call("init_module")
    # the data linking has no kernel call: the first one ends the run
    if r.stop is None or r.stop.startswith("unmapped") or r.stop == "max_insns":
        raise SystemExit("harness: init_module stop=%s (expected the first kernel call)" % r.stop)
    return e, r


def check_tparams(v, e, verbose):
    bad = 0; nptr = 0
    for n in OBJS:
        vb, vs = v.sym(n); ob = e.addr(n)
        exp = bytearray(v.data[vb:vb + PREFIX]); k = 0
        for off, sym, addend in v.relocs:
            o = off - vb
            if not 0 <= o < vs: continue
            if o >= PREFIX or sym.name != n or sym["st_shndx"] != v.di or not PREFIX <= addend < vs:
                raise SystemExit("vendor reloc outside the model: %s+%#x -> %s+%#x" % (n, o, sym.name, addend))
            exp[o:o + 4] = struct.pack("<I", ob + addend); k += 1
        if k != NDIR: raise SystemExit("vacuity: %s has %d vendor relocations, expected %d" % (n, k, NDIR))
        got = e.read(ob, PREFIX); nptr += k
        for o in range(0, PREFIX, 4):
            if got[o:o + 4] != exp[o:o + 4]:
                bad += 1
                if verbose or bad <= 8:
                    g, x = struct.unpack_from("<I", got, o)[0], struct.unpack_from("<I", exp, o)[0]
                    print("  MISMATCH %s+%#x: ours %s, vendor %s" % (n, o, e.where(g) if g >= 0x1000 else hex(g), "%s+%#x" % (n, x - ob) if x >= ob else hex(x)))
    return bad, nptr


def check_all(v, e, verbose):
    """other vendor data relocations, by holder symbol"""
    ok = miss = 0; skipped = {}; bad = []
    spans = [v.sym(n) for n in OBJS]
    for off, sym, addend in v.relocs:
        if any(b <= off < b + s for b, s in spans): continue
        holder = v.locate(v.di, off)
        if not holder or holder[0] not in e.symaddr:
            skipped[holder[0] if holder else "?"] = skipped.get(holder[0] if holder else "?", 0) + 1; miss += 1; continue
        got = struct.unpack("<I", e.read(e.addr(holder[0]) + holder[1], 4))[0]
        t = v.target(sym, addend)
        if t[0] == "str":
            try: s = e.read(got, len(t[1]) + 1) if got >= 0x1000 else None
            except Exception: s = None
            good = s == t[1] + b"\0"; want = repr(t[1])
        elif t[0] == "sym":
            good = t[1] in e.symaddr and got == e.addr(t[1]) + t[2]; want = "%s+%#x" % (t[1], t[2])
        else:
            good = False; want = "%s %s" % (t[0], t[1:])
        if good: ok += 1
        else: bad.append("%s+%#x: ours %s, vendor %s" % (holder[0], holder[1], e.where(got) if got >= 0x1000 else hex(got), want))
    print("all: %d other vendor data relocations equal, %d differ, %d in holders we do not have (%d holders)" % (ok, len(bad), miss, len(skipped)))
    for b in bad[:None if verbose else 40]: print("  DIFF " + b)
    if verbose: print("  holders missing:", " ".join("%s(%d)" % kv for kv in sorted(skipped.items())))


def main():
    a = [x for x in sys.argv[1:] if not x.startswith("-")]
    if len(a) != 2: print(__doc__); return 2
    verbose = "-v" in sys.argv
    v = Vendor(a[0]); e, r = run_ours(a[1])
    bad, nptr = check_tparams(v, e, verbose)
    print("oracle_t21_relocdata: %d bytes, %d directory pointers compared, %d mismatching words, init_module ran %d insns to %s"
          % (3 * PREFIX, nptr, bad, r.insns, r.stop))
    if "--all" in sys.argv: check_all(v, e, verbose)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
