#!/usr/bin/env python3
"""check_t31_adr_builtin_2014.py [--mutate]   (openimp #2014, B6-03)
Without a tuning bin tiziano_adr_params_refresh reads the slice 0x11018..0x11bf4 of the bank built into the stock
tx-isp-t31.ko (.data tparams + 0x111c0) through the same ADR_TBIN_OFF_* offsets as a loaded bank.  Checked: the slice
(sha256 of the stock bytes; the bytes themselves when T31_OEM_KO is readable), its start offset, that every read of the
function stays inside it and that the ADR base curve rises (the old offset table read every array 0x34 bytes early)."""
import hashlib, os, re, struct, sys

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 't31')
START, END = 0x11018, 0x11bf4
SHA = '6d2b283f4c53918b0667f1c8921077b65f0002f77847cc2220f5e8c3f717f8eb'


def check(inc, src):
    m = re.search(r'oem_adr_refresh_blob\[(\w+)\][^=]*=((?:\s*"[^"]*")+)\s*;', inc)
    if not m:
        return 'oem_adr_refresh_blob not found'
    blob = bytes(int(x, 16) for x in re.findall(r'\\x([0-9a-f]{2})', m.group(2)))
    if int(m.group(1), 0) != len(blob) or len(blob) != END - START:
        return 'slice size %#x' % len(blob)
    if hashlib.sha256(blob).hexdigest() != SHA:
        return 'slice differs from the stock bank'
    ko = os.environ.get('T31_OEM_KO', '')
    if os.access(ko, os.R_OK):
        try:
            from elftools.elf.elffile import ELFFile
        except ImportError:
            ELFFile = None
        if ELFFile:
            e = ELFFile(open(ko, 'rb'))
            s = e.get_section_by_name('.symtab').get_symbol_by_name('tparams')[0]
            d = e.get_section(s['st_shndx']).data()[s['st_value'] + 0x111c0:][:0x137f0]
            if d[START:END] != blob:
                return 'slice differs from T31_OEM_KO'
    off = {n: int(v, 0) for n, v in re.findall(r'#define (ADR_TBIN_OFF_\w+)\s+(0x[0-9a-f]+)', src)}
    if off.get('ADR_TBIN_OFF_BUILTIN') != START:
        return 'start offset'
    f = re.search(r'\nint tiziano_adr_params_refresh\(void\)\n\{.*?\n\}\n', src, re.S)
    b = re.search(r'\nstatic const uint8_t \*tisp_adr_bank\(void\)\n\{.*?\n\}\n', src, re.S)
    if not f or not b:
        return 'function not found'
    if not re.search(r'if \(bank && tuning_bin_loaded\)\s+return bank;\s+'
                     r'return [^;]*oem_adr_refresh_blob - ADR_TBIN_OFF_BUILTIN\);', b.group(0)):
        return 'bank choice'
    if 'src = tisp_adr_bank();' not in f.group(0):
        return 'refresh does not use tisp_adr_bank'
    reads = re.findall(r'memcpy\(\w+, src \+ (\w+), (0x[0-9a-f]+)\)', f.group(0))
    if len(reads) != 44:
        return '%d bank reads' % len(reads)
    for n, size in reads:
        if not START <= off[n] or off[n] + int(size, 0) > END:
            return '%s outside the slice' % n
    tm = struct.unpack_from('<9I', blob, off['ADR_TBIN_OFF_TM_BASE'] - START)
    if any(b < a for a, b in zip(tm, tm[1:])):
        return 'base curve falls'
    return None


inc = open(os.path.join(D, 'tx_isp_tuning_adr_defaults.inc')).read()
src = open(os.path.join(D, 'tx_isp_tuning.c')).read()
r = check(inc, src)
if r:
    sys.exit('check_t31_adr_builtin_2014: FAIL ' + r)
if '--mutate' in sys.argv:
    muts = [(0, '"\\x28\\x00', '"\\x29\\x00'), (0, '[0x0bdc]', '[0x0ba8]'),
            (1, 'ADR_TBIN_OFF_BUILTIN          0x11018', 'ADR_TBIN_OFF_BUILTIN          0x1104c'),
            (1, '	if (bank && tuning_bin_loaded)\n		return bank;\n	return (const uint8_t *)((uintptr_t)oem_adr',
                '	if (bank)\n		return bank;\n	return (const uint8_t *)((uintptr_t)oem_adr'),
            (1, 'ADR_TBIN_OFF_TM_BASE          0x1157c', 'ADR_TBIN_OFF_TM_BASE          0x11548')]
    for i, a, b in muts:
        t = [inc, src]
        if a not in t[i]:
            sys.exit('mutation text not found: ' + a)
        t[i] = t[i].replace(a, b, 1)
        if not check(*t):
            sys.exit('check_t31_adr_builtin_2014: mutant not caught: ' + b)
    print('check_t31_adr_builtin_2014: %d mutants caught' % len(muts))
print('check_t31_adr_builtin_2014: OK')
