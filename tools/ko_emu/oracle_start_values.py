#!/usr/bin/env python3
"""oracle_start_values.py STOCK_KO OUR_OBJECT [ALLOWED,NAMES]    (openimp #2693, #2694)

Content of the writable data right after the load: every object of the stock module against our object of the same name
(also with the prefix oem_).  Words with a relocation (pointers) and platform tables are left out, a size difference is
compared up to the smaller size.  Exit 1 on a difference that is not in the allowed list, or on an allowed name that is equal.
"""
import sys
from elftools.elf.elffile import ELFFile
SKIP = ("_platform_device", "_pads", "_widget", "__this_module", "_miscdevice", "_driver", "_dma_mask", "_ops", "_fops")
def objects(path):
    e = ELFFile(open(path, "rb")); d = {}; rel = {}
    for s in e.iter_sections():
        if s["sh_type"] == "SHT_REL": rel.setdefault(s["sh_info"], set()).update(r["r_offset"] & ~3 for r in s.iter_relocations())
    for y in e.get_section_by_name(".symtab").iter_symbols():
        if y["st_info"]["type"] != "STT_OBJECT" or not isinstance(y["st_shndx"], int) or not y["st_size"]: continue
        s = e.get_section(y["st_shndx"]); a, n = y["st_value"], y["st_size"]
        if not s["sh_flags"] & 1: continue
        b = bytes(n) if s["sh_type"] == "SHT_NOBITS" else s.data()[a:a + n]
        d.setdefault(y.name.split(".")[0], []).append((b, {i for i in range(n) if (a + i) & ~3 in rel.get(y["st_shndx"], ())}))
    return d
V, O = objects(sys.argv[1]), objects(sys.argv[2]); allowed = set(filter(None, sys.argv[3].split(","))) if len(sys.argv) > 3 else set()
n = 0; bad = {}
for name in sorted(V):
    ours = O.get(name) or O.get("oem_" + name)
    if not ours or any(k in name for k in SKIP) or len(V[name]) > 1 or len(ours) > 1: continue
    (a, ra), (b, rb) = V[name][0], ours[0]; n += 1
    x = [i for i in range(min(len(a), len(b))) if a[i] != b[i] and i not in ra and i not in rb]
    if x: i = x[0] & ~3; bad[name] = "%s+%#x: stock %s ours %s" % (name, i, a[i:i + 4][::-1].hex(), b[i:i + 4][::-1].hex())
new = [bad[k] for k in bad if k not in allowed]; old = [k for k in allowed if k not in bad]
for s in new: print("  " + s)
for k in old: print("  allowed but equal or gone: " + k)
print("oracle_start_values: %d objects, %d differ, %d allowed" % (n, len(new), len(bad) - len(new)))
sys.exit(1 if new or old or n < 200 else 0)
