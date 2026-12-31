#!/usr/bin/env python3
"""oracle_t31_start_evct.py STOCK_T31_KO OUR_T31_TUNING_O    (openimp #2689)

Start values of the exposure (EV << 10) and colour temperature words of CCM and BCSH: the .data words that the stock
tisp_ccm_ev_update / _ct_update and tisp_bcsh_ev_update / _ct_update load first, against our variables.
"""
import struct, sys
from elftools.elf.elffile import ELFFile
STOCK = {"data_9a454": "tisp_ccm_ev_update", "data_9a450": "tisp_ccm_ct_update",
         "bcsh_ev_current": "tisp_bcsh_ev_update", "bcsh_ct_current": "tisp_bcsh_ct_update"}
v = ELFFile(open(sys.argv[1], "rb")); o = ELFFile(open(sys.argv[2], "rb")); bad = 0
def first_data_word(fn):
    """value of the first .data word that the stock function loads (HI16 / LO16 pair, any build of the module)"""
    st = v.get_section_by_name(".symtab"); f = [x for x in st.iter_symbols() if x.name == fn][0]
    sec = v.get_section(f["st_shndx"]); di = v.get_section_index(".data"); code = sec.data(); hi = None
    for r in sorted(v.get_section_by_name(".rel" + sec.name).iter_relocations(), key=lambda r: r["r_offset"]):
        if not f["st_value"] <= r["r_offset"] < f["st_value"] + f["st_size"] or st.get_symbol(r["r_info_sym"])["st_shndx"] != di: continue
        w = struct.unpack_from("<I", code, r["r_offset"])[0] & 0xffff
        if r["r_info_type"] == 5: hi = w
        elif r["r_info_type"] == 6 and hi is not None:
            return struct.unpack_from("<I", v.get_section(di).data(), (hi << 16) + w - (w >> 15 << 16))[0]
    sys.exit("oracle_t31_start_evct: no .data word in %s" % fn)
sym = {s.name: s for s in o.get_section_by_name(".symtab").iter_symbols()}
for n, fn in STOCK.items():
    if n not in sym: sys.exit("oracle_t31_start_evct: %s missing" % n)
    s = sym[n]; sec = o.get_section(s["st_shndx"]); at = s["st_value"]
    a = first_data_word(fn); b = 0 if sec["sh_type"] == "SHT_NOBITS" else struct.unpack_from("<I", sec.data(), at)[0]
    if a != b: bad += 1; print("%s: stock %d ours %d" % (n, a, b))
print("oracle_t31_start_evct: %d mismatches in %d words" % (bad, len(STOCK))); sys.exit(1 if bad else 0)
