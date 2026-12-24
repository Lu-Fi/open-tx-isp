#!/usr/bin/env python3
# t31_ko_relocs.py <tx-isp-t31.ko> <function>   (openimp #2027)
# Prints the symbols the function's relocations name, in address order, one per line (HI16 / LO16 pairs once):
# which objects and callees a stock function touches.  Found by symbol name.
import struct, sys

d = open(sys.argv[1], 'rb').read()
shoff, = struct.unpack_from('<I', d, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
sh = [struct.unpack_from('<10I', d, shoff + i * shentsize) for i in range(shnum)]
def cstr(tab, o):
    b = tab[4] + o
    return d[b:d.index(b'\0', b)].decode()
names = [cstr(sh[shstrndx], s[0]) for s in sh]
ti = names.index('.text')
st = sh[names.index('.symtab')]; strtab = sh[st[6]]
syms = []
for o in range(st[4], st[4] + st[5], 16):
    n, val, size, info, _, shndx = struct.unpack_from('<IIIBBH', d, o)
    syms.append((cstr(strtab, n), val, size, info, shndx))
f = [s for s in syms if s[0] == sys.argv[2] and s[4] == ti and (s[3] & 15) == 2]
if len(f) != 1:
    sys.exit('%s: function not found' % sys.argv[2])
lo, size = f[0][1], f[0][2]
out = []
for s in sh:
    if s[1] == 9 and s[7] == ti:
        for o in range(s[4], s[4] + s[5], 8):
            off, info = struct.unpack_from('<II', d, o)
            if lo <= off < lo + size:
                out.append((off, syms[info >> 8][0] or names[syms[info >> 8][4]]))
last = None
for off, name in sorted(out):
    if name != last:
        print(name)
    last = name
