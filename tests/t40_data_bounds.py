#!/usr/bin/env python3
"""t40_data_bounds.py OBJ.o: OBJ.o is built with one section per data object (t40_recovered_o.sh --datasections).  Every
HI16 / LO16 address in the code must stay inside the object it names (openimp #2505: the lift reached stock .bss
offsets through unrelated symbols, which only the oversized stand-ins caught).  Three functions that nothing calls and
the linker drops are listed with their exact addresses; a new or changed one fails."""
import re, struct, sys
from elftools.elf.elffile import ELFFile

DEAD = {("isp_memopt", 16180, "tisp_awb_param_array_set"), ("isp_memopt", 67728, "tisp_wdr_param_array_set_intel"),
        ("lce_frm_num_storage", 17296, "tisp_lce_tool_to_awdr"), ("lce_wdr_en_storage", 69216, "tisp_lce_tool_to_awdr")}
WIDTH = {0x23: 4, 0x2b: 4, 0x21: 2, 0x25: 2, 0x29: 2, 0x20: 1, 0x24: 1, 0x28: 1}

elf = ELFFile(open(sys.argv[1], "rb")); sym = elf.get_section_by_name(".symtab")
sec = list(elf.iter_sections()); n = 0; bad = set()
for rel in sec:
    if rel["sh_type"] != "SHT_REL" or not rel.name.startswith(".rel.text"): continue
    code = sec[rel["sh_info"]]; data = code.data(); fn = code.name[6:]; hi = {}
    for r in rel.iter_relocations():
        t = r["r_info_type"]
        if t not in (5, 6): continue
        s = sym.get_symbol(r["r_info_sym"])
        if not isinstance(s["st_shndx"], int): continue
        o = sec[s["st_shndx"]]
        if not re.match(r"\.(bss|data)\.", o.name): continue
        w = struct.unpack_from("<I", data, r["r_offset"])[0]; imm = w & 0xffff
        key = r["r_info_sym"]
        if t == 5: hi[key] = imm << 16; continue
        n += 1
        at = s["st_value"] + hi.get(key, 0) + (imm - 0x10000 if imm & 0x8000 else imm)
        if at < 0 or at + WIDTH.get(w >> 26, 0) > o["sh_size"]:
            bad.add((o.name.split(".", 2)[2], at, fn))
if n < 4000: sys.exit("t40_data_bounds: only %d addresses found, wrong object?" % n)
new = bad - DEAD
for b in sorted(new): print("t40_data_bounds: %s + %d is outside the object, in %s" % b)
print("t40_data_bounds: %d addresses, %d outside (%d known in unlinked functions)" % (n, len(new), len(bad & DEAD)))
sys.exit(1 if new else 0)
