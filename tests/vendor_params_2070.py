#!/usr/bin/env python3
"""openimp #2070: every parameter of a stock tx-isp module exists in the open one with the stock permission, so that
/sys/module/tx_isp_tNN/parameters shows it.  The table is the __param section (name, perm word) of the stock modules;
No name is registered twice: sysfs refuses the second one and the module does not load (openimp #2744).
with the modules at hand (VENDOR_KO_DIR, tx-isp-tNN.ko, needs pyelftools) it is read again and compared.
usage: vendor_params_2070.py [--mutate]"""
import glob, os, re, struct, sys
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
CLK5 = 'isp_clkl isp_clkv isp_clka isp_clks isp_clk clkl_name clkv_name clka_name clks_name clk_name print_level'
T3X = 'isp_cache_line atlas_open zeratul_open ivdc_threshold_line ivdc_mem_stride ivdc_mem_line direct_mode ' \
      'isp_ch0_pre_dequeue_time isp_memopt ' + CLK5
STOCK = {
    't10': 'isp_clk',
    't20': 'isp_clk',
    't21': 'isp_clk print_level',
    't23': 'ivdc_threshold_line ivdc_mem_line direct_mode isp_memopt isp_day_night_switch_drop_frame_num isp_ch1_dequeue_delay_time '
           'isp_ch0_pre_dequeue_valid_lines isp_ch0_pre_dequeue_interrupt_process isp_ch0_pre_dequeue_time isp_clka isp_clk clka_name '
           'clk_name print_level',
    't30': 'isp_clk print_level isp_m2_bufs isp_m1_bufs ispscalerwh ispscaler ispcroptl ispcropwh ispcrop ispleft isptop isph ispw',
    't31': 'isp_memopt isp_day_night_switch_drop_frame_num isp_ch1_dequeue_delay_time isp_ch0_pre_dequeue_valid_lines '
           'isp_ch0_pre_dequeue_interrupt_process isp_ch0_pre_dequeue_time isp_clk print_level',
    't32': T3X,     # tx-isp-t32.ko and tx-isp-t33.ko: the same list, one source
    't40': 'isp_dual_buf isp_ch0_pre_dequeue_time isp_memopt isp_clk clk_name print_level',
    't41': 'tx_isp_core_ioctl_mask:644 ivdc_threshold_line ivdc_mem_line direct_mode isp_ch0_pre_dequeue_time isp_memopt isp_clka '
           'isp_clks isp_clk clka_name clks_name clk_name print_level',
}
# stock name -> reason: not (or differently) in the open module on purpose
KNOWN = {('t32', 'print_level'): 0o644}
# in tx-isp-t32.ko only: the shared T32 / T33 source has it for the T32 build alone (openimp #2649)
T32_ONLY = {'streamoff_mode': 0o444}
T32_ONLY_RE = r'#ifndef TX_ISP_T33\n(?:(?!#)[^\n]*\n)*module_param\(streamoff_mode, int, 0444\);\n(?:(?!#)[^\n]*\n)*#endif'


def table(soc):
    return {n.split(':')[0]: int((n.split(':') + ['444'])[1], 8) for n in STOCK[soc].split()}


PARAM = re.compile(r'^[ \t]*module_param(?:_named|_array|_array_named|_cb|_string)?\(\s*(\w+)\s*,[^;]*?,\s*(\w+)\s*\);', re.M)


def ours(text):
    out = {}
    for m in PARAM.finditer(text):
        p = m.group(2)
        out[m.group(1)] = 0o444 if p == 'S_IRUGO' else int(p, 8)
    return out


def check(soc, text):
    have = ours(text)
    err = []
    for n, perm in table(soc).items():
        if n not in have:
            err.append('%s %s: no such parameter' % (soc, n))
        elif have[n] != KNOWN.get((soc, n), perm):
            err.append('%s %s: permission %04o, stock %04o' % (soc, n, have[n], perm))
    if soc in ('t10', 't20'):
        names = [m.group(1) for m in PARAM.finditer(text)]
        err += ['%s %s: registered twice, the module does not load' % (soc, n) for n in sorted(set(names)) if names.count(n) > 1]
    if soc == 't32' and not re.search(T32_ONLY_RE, text):
        err.append('t32 streamoff_mode: not a 0444 parameter of the T32 build alone')
    return err


def read(soc):
    dirs = (soc, 't20') if soc == 't10' else (soc,)     # T10 is built from the T20 firmware unit
    fs = sorted(f for d in dirs for e in ('c', 'inc', 'h') for f in glob.glob(os.path.join(D, d, '*.' + e)) + [x for sub in ('algo', 'core', 'input', 'chan') for x in glob.glob(os.path.join(D, d, sub, '*.' + e))])
    if soc in ('t10', 't20'):   # the SDK units are part of these modules
        fs += sorted(glob.glob(os.path.join(D, 't20', 'sdk', '**', '*.c'), recursive=True))
    return ''.join(open(f, errors='replace').read() for f in fs)


def vendor(path):
    from elftools.elf.elffile import ELFFile
    f = ELFFile(open(path, 'rb'))
    idx = f.get_section_index('__param')
    d = f.get_section(idx).data()
    s = sorted((s['st_value'], s.name[8:]) for s in f.get_section_by_name('.symtab').iter_symbols()
               if s.name.startswith('__param_') and s['st_shndx'] == idx)
    ends = [v for v, _ in s[1:]] + [len(d)]
    # 3.10: name, ops, perm (16 bytes); 4.4: name, mod, ops, perm (20 bytes)
    return {n: struct.unpack_from('<H', d, v + (8 if e - v == 16 else 12))[0] for (v, n), e in zip(s, ends)}


bad = [e for soc in STOCK for e in check(soc, read(soc))]
kd = os.environ.get('VENDOR_KO_DIR', '')
n = 0
for ko_soc in list(STOCK) + ['t33']:
    soc = 't32' if ko_soc == 't33' else ko_soc
    ko = os.path.join(kd, 'tx-isp-%s.ko' % ko_soc)
    if kd and os.path.exists(ko):
        n += 1
        if vendor(ko) != dict(table(soc), **(T32_ONLY if ko_soc == 't32' else {})):
            bad.append('%s: the table is not the __param section of the stock module' % ko_soc)
if bad:
    print('\n'.join(bad))
    print('vendor_params_2070: FAIL')
    sys.exit(1)
if '--mutate' in sys.argv:
    for soc, a, b in (('t30', 'module_param(isp_m1_bufs, int, 0444);', 'module_param(isp_m1_bufs, int, 0);'),
                      ('t41', 'ushort, NULL, 0644);', 'ushort, NULL, 0);'),
                      ('t40', 'module_param(clk_name, charp, 0444);', ''),
                      ('t20', 'module_param(isp_clk, int, S_IRUGO);', 'module_param(isp_clk, int, S_IRUGO);\nmodule_param(isp_clk, int, 0444);'),
                      ('t32', 'module_param(streamoff_mode, int, 0444);', ''),
                      ('t32', '#ifndef TX_ISP_T33\n/* openimp #2649', '/* openimp #2649'),
                      ('t31', 'module_param(isp_memopt, int, S_IRUGO);', 'module_param(isp_memopt, int, 0644);')):
        t = read(soc)
        if a not in t or not check(soc, t.replace(a, b)):
            print('vendor_params_2070: mutant survived: ' + a)
            sys.exit(1)
    print('vendor_params_2070: 7 mutants killed')
print('vendor_params_2070: ok (%d SoCs, %d stock modules read)' % (len(STOCK), n))
