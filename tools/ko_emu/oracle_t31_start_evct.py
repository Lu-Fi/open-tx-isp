#!/usr/bin/env python3
"""oracle_t31_start_evct.py STOCK_T31_KO OUR_T31_TUNING_O    (openimp #2689)

Start values of the exposure (EV << 10) and colour temperature words of CCM and BCSH: the .data words that the stock
tisp_ccm_ev_update / _ct_update and tisp_bcsh_ev_update / _ct_update load first, against our variables.
"""
import struct, sys
from elftools.elf.elffile import ELFFile
STOCK = {"data_9a454": 0x27794, "data_9a450": 0x27790, "bcsh_ev_current": 0x27954, "bcsh_ct_current": 0x27950}
v = ELFFile(open(sys.argv[1], "rb")).get_section_by_name(".data").data(); o = ELFFile(open(sys.argv[2], "rb")); bad = 0
sym = {s.name: s for s in o.get_section_by_name(".symtab").iter_symbols()}
for n, off in STOCK.items():
    if n not in sym: sys.exit("oracle_t31_start_evct: %s missing" % n)
    s = sym[n]; sec = o.get_section(s["st_shndx"]); at = s["st_value"]
    a = struct.unpack_from("<I", v, off)[0]; b = 0 if sec["sh_type"] == "SHT_NOBITS" else struct.unpack_from("<I", sec.data(), at)[0]
    if a != b: bad += 1; print("%s: stock %d ours %d" % (n, a, b))
print("oracle_t31_start_evct: %d mismatches in %d words" % (bad, len(STOCK))); sys.exit(1 if bad else 0)
