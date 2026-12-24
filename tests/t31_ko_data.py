#!/usr/bin/env python3
# t31_ko_data.py <tx-isp-t31.ko> <symbol> [<symbol> ..]   (openimp #2030)
# Prints the initial value of data objects of the stock ko: "<symbol> w0 w1 .." (LE u32, hex), found by symbol name.
# A .bss object prints zeros.  With -a as the first symbol argument: "<symbol> <section offset hex>" instead (memory
# order of objects, openimp #2029).
import struct, sys

d = open(sys.argv[1], 'rb').read()
shoff, = struct.unpack_from('<I', d, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
sh = [struct.unpack_from('<10I', d, shoff + i * shentsize) for i in range(shnum)]
def cstr(tab, o):
    b = tab[4] + o
    return d[b:d.index(b'\0', b)].decode()
names = [cstr(sh[shstrndx], s[0]) for s in sh]
st = sh[names.index('.symtab')]; strtab = sh[st[6]]
syms = {}
for o in range(st[4], st[4] + st[5], 16):
    n, val, size, info, _, shndx = struct.unpack_from('<IIIBBH', d, o)
    if (info & 15) == 1 and 0 < shndx < shnum:
        syms.setdefault(cstr(strtab, n), []).append((val, size, shndx))
addr = sys.argv[2:3] == ['-a']
for name in sys.argv[3 if addr else 2:]:
    if len(syms.get(name, [])) != 1:
        sys.exit('%s: %d data objects' % (name, len(syms.get(name, []))))
    val, size, shndx = syms[name][0]
    if addr:
        print(name, '%x' % val)
        continue
    s = sh[shndx]
    raw = bytes(size) if s[1] == 8 else d[s[4] + val:s[4] + val + size]
    print(name, ' '.join('%x' % w for w in struct.unpack('<%dI' % (size // 4), raw[:size // 4 * 4])))
