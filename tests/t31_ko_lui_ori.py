#!/usr/bin/env python3
# t31_ko_lui_ori.py <tx-isp-t31.ko> <hi16 hex> <function> ...   (openimp #2015)
# For each stock function (found by symbol name) print "<function> <hi16><imm16>" for every `lui rX,<hi16>` whose next
# instruction is `ori rX,rX,<imm16>`: the 32-bit constant the function builds (e.g. the WDR keep mask of register 0xc).
import struct, sys

d = open(sys.argv[1], 'rb').read()
hi = int(sys.argv[2], 16)
shoff, = struct.unpack_from('<I', d, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
sh = [struct.unpack_from('<10I', d, shoff + i * shentsize) for i in range(shnum)]
def cstr(tab, o):
    b = tab[4] + o
    return d[b:d.index(b'\0', b)].decode()
names = [cstr(sh[shstrndx], s[0]) for s in sh]
ti = names.index('.text'); text = sh[ti]
st = sh[names.index('.symtab')]; strtab = sh[st[6]]
syms = {}
for o in range(st[4], st[4] + st[5], 16):
    n, val, size, info, _, shndx = struct.unpack_from('<IIIBBH', d, o)
    if shndx == ti and (info & 15) == 2:
        syms.setdefault(cstr(strtab, n), []).append((val, size))
for fn in sys.argv[3:]:
    if len(syms.get(fn, [])) != 1:
        sys.exit('%s: function not found' % fn)
    lo, size = syms[fn][0]
    for a in range(lo, lo + size - 4, 4):
        w0, w1 = struct.unpack_from('<II', d, text[4] + a)
        rt = (w0 >> 16) & 31
        if w0 >> 26 == 0xf and (w0 & 0xffff) == hi and w1 >> 26 == 0xd and ((w1 >> 16) & 31) == rt and ((w1 >> 21) & 31) == rt:
            print('%s %04x%04x' % (fn, hi, w1 & 0xffff))
