# openimp #1294: run the vendor jz_isp_ccm (tx-isp-t23.ko 0x230f8) in Unicorn on generated states and write
#   t23_ccm_1294_cases.txt   (inputs)   and   t23_ccm_1294_vendor.txt   (vendor results, frozen oracle).
# Usage: python3 t23_ccm_1294_gen.py <tx-isp-t23.ko>   (needs unicorn + pyelftools; not part of make check)
import sys, re, struct, random
from elftools.elf.elffile import ELFFile
from unicorn import *
from unicorn.mips_const import *
elf = ELFFile(open(sys.argv[1], 'rb'))
text = bytearray(elf.get_section_by_name('.text').data())
rel = elf.get_section_by_name('.rel.text'); sym = elf.get_section_by_name('.symtab')
FN, END = 0x230f8, 0x232f8
BASES = {}
def base_of(name):
    if name == '.data': return 0x10000000
    if name == '.bss': return 0x20000000
    if name not in BASES: BASES[name] = 0x30000000 + 0x10000 * (len(BASES) + 1)
    return BASES[name]
for r in rel.iter_relocations():
    o = r['r_offset']
    if not (FN <= o < END): continue
    t = r['r_info_type']
    if t not in (5, 6): continue
    nm = sym.get_symbol(r['r_info_sym']).name or elf.get_section(sym.get_symbol(r['r_info_sym'])['st_shndx']).name
    if t == 5:
        w = struct.unpack_from('<I', text, o)[0]
        struct.pack_into('<I', text, o, (w & 0xffff0000) | ((w & 0xffff) + (base_of(nm) >> 16)))
STUB = {v: k for k, v in BASES.items()}
mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
mu.mem_map(0, (len(text) + 0xfff) & ~0xfff); mu.mem_write(0, bytes(text))
mu.mem_map(0x10000000, 0x100000); mu.mem_map(0x20000000, 0x100000)
for b in BASES.values(): mu.mem_map(b, 0x1000)
mu.mem_map(0x7f000000, 0x10000)
LIST_EV, LIST_SAT = 0x20080000, 0x20081000
calls = []
def hook(uc, addr, size, ud):
    nm = STUB.get(addr)
    if nm is None: return
    a0 = uc.reg_read(UC_MIPS_REG_A0); a1 = uc.reg_read(UC_MIPS_REG_A1); a2 = uc.reg_read(UC_MIPS_REG_A2)
    short = {'jz_isp_ccm_parameter_convert': 'C', 'tiziano_ct_ccm_interpolation': 'I(%d,%d)' % (a0, a1),
             'cm_control': 'M(%d)' % a1, 'jz_isp_ccm_para2reg': 'P', 'tiziano_ccm_lut_parameter': 'L'}[nm]
    calls.append(short)
    uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
for b in BASES.values(): mu.hook_add(UC_HOOK_CODE, hook, None, b, b)
def w32(a, v): mu.mem_write(a, struct.pack('<I', v & 0xffffffff))
def r32(a): return struct.unpack('<I', mu.mem_read(a, 4))[0]
DATA_EV, BSS_REAL = 0x10000000 + 0x2bbd0, 0x20000000 + 0x10154
CT_NOW, CT_OLD = base_of('ccm_ct_value_now'), base_of('ccm_ct_value_old')
EVL, SATL = base_of('cm_ev_list_now'), base_of('cm_sat_list_now')
rnd = random.Random(1294)
cases = []
for n in range(4000):
    flag = rnd.choice([0, 0, 1])
    ev_list = sorted(rnd.choice([rnd.randrange(0, 2000), rnd.randrange(0, 200)]) for _ in range(9))
    if n % 5 == 0: ev_list[rnd.randrange(1, 9)] = ev_list[rnd.randrange(0, 8)]; ev_list.sort()
    sat_list = [rnd.randrange(0, 400) for _ in range(9)]
    ev_raw = rnd.randrange(0, 2200) << 10 | rnd.randrange(0, 1024)
    thr_c = rnd.choice([0, 3, 40, 300])
    last_ev = rnd.randrange(0, 2200)
    cto = rnd.randrange(0, 9000)
    ctn = rnd.randrange(0, 9000)
    if n % 4 == 0: last_ev = max(0, (ev_raw >> 10) + rnd.choice([-1, 1]) * thr_c)    # EV delta == threshold (tie)
    if n % 3 == 0: cto = ctn + rnd.choice([-100, 100, -99, 101])                   # CT delta around the 100 gate
    cases.append([flag, last_ev, thr_c, rnd.randrange(0, 1000), rnd.randrange(0, 400),
                  ev_raw, ctn, max(cto, 0)] + ev_list + sat_list)
with open('t23_ccm_1294_cases.txt', 'w') as fc, open('t23_ccm_1294_vendor.txt', 'w') as fv:
    for c in cases:
        flag, last_ev, thr, ctp, satp, ev_raw, ctn, cto = c[:8]
        for i in range(9): w32(LIST_EV + 4 * i, c[8 + i]); w32(LIST_SAT + 4 * i, c[17 + i])
        w32(EVL, LIST_EV); w32(SATL, LIST_SAT)
        w32(DATA_EV, ev_raw); w32(CT_NOW, ctn); w32(CT_OLD, cto)
        for k, v in enumerate([flag, last_ev, thr, 0, ctp, satp]): w32(BSS_REAL + 4 * k, v)
        calls.clear()
        mu.reg_write(UC_MIPS_REG_SP, 0x7f008000); mu.reg_write(UC_MIPS_REG_RA, 0x7f000000)
        mu.emu_start(FN, 0x7f000000, count=2000)
        fc.write(' '.join(map(str, c)) + '\n')
        fv.write('%d %d %d %s\n' % (r32(BSS_REAL + 20), r32(BSS_REAL), r32(BSS_REAL + 16), ','.join(calls)))
print('ok', len(cases))
