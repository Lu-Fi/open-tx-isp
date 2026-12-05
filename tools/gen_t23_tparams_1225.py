#!/usr/bin/env python3
# usage: gen_t23_tparams_1225.py <vendor tx-isp-t23.ko> <driver/t23/tx_isp_t23_core.c> [--apply]
# T23 tparams built-in defaults 0x4000..0x130ff + directory pointer patches from
# the vendor ko (openimp #1225, same method as gen_t21_tparams_1204.py for #1204).
# Without --apply: checks that the source already matches the vendor (rc 0/1).
import re, struct, sys
from elftools.elf.elffile import ELFFile
ko, src = sys.argv[1], sys.argv[2]
END = 0x13100            # T23_TPARAMS_ACTIVE_OFFSET: the IQ bank replaces the rest
e = ELFFile(open(ko, 'rb')); st = e.get_section_by_name('.symtab')
sym = next(s for s in st.iter_symbols() if s.name == 'tparams')
data = e.get_section_by_name('.data').data()
rel = e.get_section_by_name('.rel.data'); rst = e.get_section(rel['sh_link'])
b = sym['st_value']; raw = bytearray(data[b:b + END]); patches = []
for r in rel.iter_relocations():
    o = r['r_offset'] - b
    if 0 <= o < END:
        t = rst.get_symbol(r['r_info_sym']).name
        assert t == 'tparams', t
        patches.append((o, struct.unpack_from('<I', data, r['r_offset'])[0]))
        raw[o:o + 4] = b'\0\0\0\0'
patches.sort()
line = lambda o, a: '    *(const void **)((char *)tparams + 0x%x) = (const void *)((char *)((char *)&tparams + 0x%x));' % (o, a)
s = open(src).read()
m = re.search(r'tparams_prefix_init\[(0x[0-9a-fA-F]+)\] __initconst = \{(.*?)\n\};', s, re.S)
ours = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', m.group(2)))
if '--apply' not in sys.argv:
    ok = ours == bytes(raw) and all(line(o, a) in s for o, a in patches)
    print('t23 tparams 0..0x%x vendor-equal:' % END, ok, '(%d pointer patches)' % len(patches))
    sys.exit(0 if ok else 1)
assert ours == bytes(raw[:len(ours)]), 'existing prefix differs from the vendor'
rows = ''.join('\n    ' + ', '.join('0x%02x' % x for x in raw[i:i + 16]) + ','
               for i in range(len(ours), END, 16))
s = s[:m.start(1)] + '0x%x' % END + s[m.end(1):m.end(2)] + rows + s[m.end(2):]
last = None
for o, a in patches:
    if line(o, a) in s:
        last = line(o, a)
new = '\n'.join(line(o, a) for o, a in patches if line(o, a) not in s)
i = s.index(last) + len(last)
s = s[:i] + '\n' + new + s[i:]
open(src, 'w').write(s)
print('applied: %d bytes, %d new pointer patches' % (END - len(ours), new.count('\n') + 1))
