#!/usr/bin/env python3
"""oracle_t21_relocdata.py <vendor tx-isp-t21.ko> <our tx_isp_t21_recovered.o> [--all] [-v]

Binary oracle for the run-time data linking of the T21 driver (Lu-Fi/openimp#539, #1769).

The vendor module gets its pointers inside .data from the module loader (.rel.data).  Our driver keeps the
same objects as byte arrays and sets the pointers in regtrace_patch_relocated_data(), the first thing
init_module() does.  This oracle runs our init_module() in Unicorn up to its first kernel call and
compares the result with the vendor relocations.  Since the typed-data change only the tparams directory is
still linked at run time; the other objects are static initialisers, compared the same way:

  tparams, tparams_day, tparams_night (always): the whole 0x6640-byte prefix of each object must equal
      the vendor .data bytes with the 409 vendor relocations applied to OUR object address
      (3 * 0x6640 bytes, 3 * 409 pointers; vacuity: every vendor relocation must be inside the object).
  --all: every other vendor .data object that holds a relocation (ops tables, descriptors, resources,
      file_operations, link sets) is compared word by word with our object of the same name: pointers by
      target (symbol + offset, string contents, kernel symbol), other words by value.  Own differences are
      listed in ALLOW / EXTRA with the reason; vendor objects we do not have are listed in GONE.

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
GONE = []           # vendor data objects with pointers that our driver does not have
RODATA_OBJS = ("isp_drivers", "configs")
FOLDED = ("configs",)   # const, read with constant index: the compiler may fold it away (then its contents are checked through link1 only)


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
        self.relocs = self.relocs_of(".data", self.data)
        self.ri = [i for i, s in enumerate(self.secs) if s.name == ".rodata"][0]
        self.rodata = self.secs[self.ri].data()
        self.ro_relocs = {o: (sym, a) for o, sym, a in self.relocs_of(".rodata", self.rodata)}

    def relocs_of(self, secname, data):
        out = []
        for r in self.e.get_section_by_name(".rel" + secname).iter_relocations():
            if r["r_info_type"] != R_MIPS_32: raise SystemExit("unexpected reloc type %d" % r["r_info_type"])
            sym = self.st.get_symbol(r["r_info_sym"])
            out.append((r["r_offset"], sym, struct.unpack_from("<I", data, r["r_offset"])[0]))
        out.sort(key=lambda t: t[0]); return out

    def rosym(self, name):
        for s in self.st.iter_symbols():
            if s.name == name and s["st_shndx"] == self.ri: return s["st_value"], s["st_size"]
        raise SystemExit("vendor .rodata symbol %s missing" % name)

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
    e.symsize = {s.name: s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s["st_info"]["type"] == "STT_OBJECT"}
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


# Deliberate differences from the vendor data (holder, offset) -> (our target, reason).  Anything else fails.
ALLOW = {}
for _d in ("tx_isp", "tx_isp_fs", "tx_isp_core", "tx_isp_vic", "tx_isp_vin"):
    ALLOW[(_d + "_platform_device", 0x70)] = (_d + "_platform_device_dma_mask", "own dma mask per device (vendor: one tx_isp_module_dma_mask)")
    ALLOW[(_d + "_platform_device", 0xc0)] = (_d + "_platform_device_platform_release", "own empty release per device (vendor: tx_isp_release_device)")
ALLOW.update({
    ("isp_vic_frd_fops", 0xc): ("t21_isp_vic_cmd_set", "own name of isp_vic_cmd_set"),
    ("video_input_cmd_fops", 0xc): ("t21_video_input_cmd_set", "own name of video_input_cmd_set"),
    ("vin_subdev_core_ops", 0x14): ("vic_core_ops_ioctl_1", "second static vic_core_ops_ioctl of the vendor (vin copy)"),
    ("isp_core_tunning_fops", 0x20): ("t21_isp_m0_ioctl_watch", "own ioctl watchdog wrapper"),
    ("tx_isp_fops", 0x20): ("t21_tx_isp_ioctl_watch", "own ioctl watchdog wrapper"),
    ("isp_info_proc_fops", 0x2c): ("t21_isp_info_open_watch", "own open wrapper"),
})
# words we set and the vendor leaves zero: (holder, offset) -> our target
EXTRA = {
    ("fs_channel_ops", 0x0): ("__this_module", "module pinned while a framechan fd is open"),
    ("fs_channel_ops", 0x1c): ("frame_channel_poll", "own poll()"),
    ("isp_vic_frd_fops", 0x0): ("__this_module", "module pinned while the proc node is open"),
    ("isp_framesource_fops", 0x0): ("__this_module", "module pinned while the proc node is open"),
    ("isp_core_tunning_fops", 0x0): ("__this_module", "own .owner"),
    ("isp_info_proc_fops", 0x0): ("__this_module", "own .owner"),
    ("tx_isp_fops", 0x0): ("__this_module", "own .owner"),
    ("video_input_cmd_fops", 0x0): ("__this_module", "own .owner"),
}


def our_name(e, a):
    """symbol name of an address in our object / stub name"""
    if a in e.stubname: return e.stubname[a]
    if a < 0x1000: return hex(a)
    if not hasattr(e, "_rev"):
        e._rev = {}
        for n, x in e.symaddr.items():
            if "@" not in n: e._rev.setdefault(x, []).append(n)
    return "|".join(sorted(e._rev.get(a, []))) or (e.where(a) if a >= 0x1000 else hex(a))


def check_all(v, e, verbose):
    """every other vendor data object that holds a pointer: whole object, by holder symbol"""
    ok = words = 0; bad = []; allowed = 0
    spans = [v.sym(n) for n in OBJS]; holders = {}
    for off, sym, addend in v.relocs:
        if any(b <= off < b + s for b, s in spans): continue
        h = v.locate(v.di, off)
        if not h: bad.append("vendor reloc at .data+%#x has no holder symbol" % off); continue
        holders.setdefault(h[0], {})[h[1]] = (sym, addend)
    sizes = {n: sz for b, sz, n in v.bysec[v.di]}
    gone = sorted(h for h in holders if h not in e.symaddr)
    jobs = [(h, v.sym(h)[0], sizes[h], v.data, holders[h]) for h in sorted(holders) if h in e.symaddr]
    for h in RODATA_OBJS:            # pointer tables the vendor keeps in .rodata
        vb, vs = v.rosym(h)
        if h not in e.symaddr:
            if h in FOLDED: continue
            gone.append(h); continue
        jobs.append((h, vb, vs, v.rodata, {o - vb: t for o, t in v.ro_relocs.items() if vb <= o < vb + vs}))
    for h, vb, vsize, vdata, rel in jobs:
        if e.symsize.get(h) != vsize: bad.append("%s: size %s, vendor %d" % (h, e.symsize.get(h), vsize)); continue
        n = vsize & ~3
        got = e.read(e.addr(h), n)
        for o in range(0, n, 4):
            g = struct.unpack_from("<I", got, o)[0]; words += 1
            if o in rel:
                t = v.target(*rel[o])
                if t[0] == "str":
                    try: s = e.read(g, len(t[1]) + 1) if g >= 0x1000 else None
                    except Exception: s = None
                    good = s == t[1] + b"\0"; want = repr(t[1])
                elif t[0] == "sym":
                    if t[1] in e.symaddr: good = g == e.addr(t[1]) + t[2]
                    else: good = t[2] == 0 and e.stubname.get(g) in (t[1], t[1].replace("private_", "", 1))   # kernel symbol / vendor private_ wrapper
                    want = "%s+%#x" % (t[1], t[2])
                elif t[0] == "ext":
                    good = e.stubname.get(g) in (t[1], t[1].replace("private_", "", 1)) and t[2] == 0; want = "extern " + t[1]
                else:
                    good = False; want = "%s %s" % (t[0], t[1:])
                if not good and (h, o) in ALLOW and ALLOW[(h, o)][0] in our_name(e, g).split("|"): allowed += 1; good = True
                if good: ok += 1
                else: bad.append("%s+%#x: ours %s, vendor %s" % (h, o, our_name(e, g), want))
            else:
                x = struct.unpack_from("<I", vdata, vb + o)[0]
                if g == x: continue
                if x == 0 and (h, o) in EXTRA and EXTRA[(h, o)][0] in our_name(e, g).split("|"): allowed += 1; continue
                bad.append("%s+%#x: ours %s, vendor value %#x" % (h, o, our_name(e, g), x))
    holders = dict.fromkeys([j[0] for j in jobs] + gone)
    print("all: %d vendor data objects with pointers, %d words compared, %d pointers equal (%d of them listed own differences), %d unexpected"
          % (len(holders) - len(gone), words, ok, allowed, len(bad)))
    if gone: print("  not in our object (vendor only): " + " ".join(gone))
    for b in bad[:None if verbose else 40]: print("  DIFF " + b)
    return len(bad), gone


def main():
    a = [x for x in sys.argv[1:] if not x.startswith("-")]
    if len(a) != 2: print(__doc__); return 2
    verbose = "-v" in sys.argv
    v = Vendor(a[0]); e, r = run_ours(a[1])
    bad, nptr = check_tparams(v, e, verbose)
    print("oracle_t21_relocdata: %d bytes, %d directory pointers compared, %d mismatching words, init_module ran %d insns to %s"
          % (3 * PREFIX, nptr, bad, r.insns, r.stop))
    if "--all" in sys.argv:
        nbad, gone = check_all(v, e, verbose)
        if nbad or gone != GONE: print("oracle_t21_relocdata: --all FAIL (vendor-only list expected: %s)" % " ".join(GONE)); return 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
