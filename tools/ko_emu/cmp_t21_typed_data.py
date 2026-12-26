#!/usr/bin/env python3
"""cmp_t21_typed_data.py VENDOR_T21_KO OUR_T21_O [--show] [--mutate]   (openimp #539)

The typed T21 module tables against the stock tx-isp-t21.ko: same size, and word for word the same plain value or a
pointer to the object / function of the same name.  Nothing of the vendor module is stored here.
A pointer is (symbol, offset): section relocations are resolved through the symbol table.  OWN lists the two words that
are ours on purpose (stock 0 there, docs/BEYOND_VENDOR.md); they must hold exactly the named target.  --mutate: every compared word is changed once (value + 1, or pointer moved by 4) and must
be reported, plus one wrong size per object.
"""
import argparse, bisect, struct, sys
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

OBJS = ("fs_channel_ops", "ispcore_sensor_ops", "isp_drivers", "link1", "tx_isp_devices", "vic_subdev_internal_ops", "vin_subdev_internal_ops")
OWN = {("fs_channel_ops", 0x00): ("sym", "__this_module", 0), ("fs_channel_ops", 0x1c): ("sym", "frame_channel_poll", 0)}     # .owner, .poll


class Mod:
    def __init__(self, path):
        self.elf = e = ELFFile(open(path, "rb")); self.st = st = e.get_section_by_name(".symtab"); self.sym = {}; self.at = {}
        for s in st.iter_symbols():
            if isinstance(s["st_shndx"], int) and s.name and s["st_info"]["type"] in ("STT_FUNC", "STT_OBJECT", "STT_NOTYPE") and not s.name.startswith(("$", ".L")):
                self.sym.setdefault(s.name, (s["st_shndx"], s["st_value"], s["st_size"])); self.at.setdefault(s["st_shndx"], []).append((s["st_value"], s.name))
        for v in self.at.values(): v.sort()
        self.rel = {}
        for sec in e.iter_sections():
            if isinstance(sec, RelocationSection):
                self.rel[sec["sh_info"]] = {r["r_offset"]: st.get_symbol(r["r_info_sym"]) for r in sec.iter_relocations()}
    def word(self, sec, off):
        s = self.elf.get_section(sec); return 0 if s["sh_type"] == "SHT_NOBITS" else struct.unpack_from("<I", s.data(), off)[0]
    def cstr(self, sec, off): return self.elf.get_section(sec).data()[off:].split(b"\0")[0].decode("latin1")
    def target(self, s, add):
        if s["st_shndx"] == "SHN_UNDEF": return ("sym", s.name, add)
        sec = s["st_shndx"]; off = s["st_value"] + add; name = self.elf.get_section(sec).name
        if ".str" in name: return ("str", self.cstr(sec, off))
        l = self.at.get(sec, []); i = bisect.bisect_right(l, (off, "\xff")) - 1
        if i < 0: return ("str", self.cstr(sec, off)) if name.startswith(".rodata") else ("sec", name, off)
        n, a = l[i][1], l[i][0]; size = self.sym[n][2]
        if name.startswith(".rodata") and off >= a + max(size, 1): return ("str", self.cstr(sec, off))
        return ("sym", n, off - a)
    def obj(self, name):
        if name not in self.sym: sys.exit("cmp_t21_typed_data: no symbol %s" % name)
        sec, off, size = self.sym[name]; rel = self.rel.get(sec, {}); out = []
        for o in range(off, off + size, 4):
            w = self.word(sec, o); out.append(self.target(rel[o], w) if o in rel else ("val", w))
        return size, out


def compare(v, o): return ["size %d / %d" % (v[0], o[0])] * (v[0] != o[0]) + ["+%#x stock %s ours %s" % (4 * i, a, b) for i, (a, b) in enumerate(zip(v[1], o[1])) if a != b]


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--show", action="store_true"); ap.add_argument("--mutate", action="store_true")
    a = ap.parse_args(); V, O = Mod(a.vendor), Mod(a.ours); bad = words = ptrs = killed = total = 0
    for n in OBJS:
        v, o = V.obj(n), O.obj(n)
        for (k, off), t in OWN.items():
            if k == n and off < v[0]:
                if v[1][off // 4] != ("val", 0): sys.exit("cmp_t21_typed_data: %s +%#x is set in the stock module, OWN is stale" % (n, off))
                v[1][off // 4] = t
        d = compare(v, o); bad += len(d); words += len(v[1]); ptrs += sum(1 for x in v[1] if x[0] != "val")
        for x in d: print("%s: %s" % (n, x))
        if a.show: print(n, v[0], v[1])
        if a.mutate and not d:
            total += 1; killed += bool(compare(v, (o[0] + 4, o[1])))
            for i, x in enumerate(o[1]):
                m = ("val", (x[1] + 1) & 0xffffffff) if x[0] == "val" else x[:2] + (x[2] + 4,) if len(x) == 3 else (x[0], x[1] + "x")
                total += 1; killed += bool(compare(v, (o[0], o[1][:i] + [m] + o[1][i + 1:])))
    print("cmp_t21_typed_data: %d objects, %d words (%d pointers, %d of them ours only), %d differences" % (len(OBJS), words, ptrs, len(OWN), bad))
    if a.mutate: print("cmp_t21_typed_data: %d/%d data mutants killed" % (killed, total))
    sys.exit(1 if bad or killed != total else 0)


if __name__ == "__main__":
    main()
