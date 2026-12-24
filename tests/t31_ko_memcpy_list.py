#!/usr/bin/env python3
# t31_ko_memcpy_list.py <tx-isp-t31.ko> <function>   (openimp #2004)
# Lists the memcpy(dst, tparams + off, size) calls of one function of the stock ko, in call order:
#   "<dst symbol or '-'> <off hex, relative to tparams> <size>"
# Registers a0..a2 are followed through lui / addiu with their HI16 / LO16 relocations (delay slots included).
# The function is found by symbol name, so every build of the ko works.
import struct, sys

def main(path, fname):
    d = open(path, 'rb').read()
    shoff, = struct.unpack_from('<I', d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
    sh = [struct.unpack_from('<10I', d, shoff + i * shentsize) for i in range(shnum)]
    def cstr(tab, o):
        b = tab[4] + o
        return d[b:d.index(b'\0', b)].decode()
    names = [cstr(sh[shstrndx], s[0]) for s in sh]
    ti = names.index('.text'); t = sh[ti]
    st = sh[names.index('.symtab')]; strtab = sh[st[6]]
    syms = []
    for o in range(st[4], st[4] + st[5], 16):
        n, val, size, info, _, shndx = struct.unpack_from('<IIIBBH', d, o)
        syms.append((cstr(strtab, n), val, size, info, shndx))
    f = [s for s in syms if s[0] == fname and s[4] == ti and (s[3] & 15) == 2]
    if len(f) != 1:
        sys.exit('%s: function not found' % fname)
    lo, size = f[0][1], f[0][2]
    rel = {}
    for i, s in enumerate(sh):
        if s[1] == 9 and s[7] == ti:		# SHT_REL for .text
            for o in range(s[4], s[4] + s[5], 8):
                off, info = struct.unpack_from('<II', d, o)
                if lo <= off < lo + size:
                    rel[off] = (info & 0xff, syms[info >> 8][0])
    text = d[t[4]:t[4] + t[5]]
    reg = {}
    def step(a):
        w, = struct.unpack_from('<I', text, a)
        op, rs, rt, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xffff
        r = rel.get(a)
        if op == 0x0f:				# lui
            reg[rt] = (r[1] if r and r[0] == 5 else None, imm << 16)
        elif op == 0x09:			# addiu
            simm = imm - 0x10000 if imm & 0x8000 else imm
            if rs == 0:
                reg[rt] = (None, simm)
            elif r and r[0] == 6 and rs in reg:
                reg[rt] = (r[1], reg[rs][1] + simm)
            elif rs in reg and reg[rs][0] is None and rs != 29:
                reg[rt] = (None, reg[rs][1] + simm)
            else:
                reg[rt] = ('-', 0)
        elif op == 0 and (w & 0x3f) == 0x25:	# or / move
            rd = (w >> 11) & 31
            src = rs if rt == 0 else None
            reg[rd] = reg.get(src, ('-', 0)) if src is not None else ('-', 0)
        return w
    a = lo
    callee = {}
    while a < lo + size:
        w = step(a)
        if w & 0xfc1fffff == 0x0000f809:	# jalr rs
            rs = (w >> 21) & 31
            tgt = reg.get(rs, (None, 0))[0]
            step(a + 4)				# delay slot
            if tgt == 'memcpy' and reg.get(5, (None, 0))[0] == 'tparams':
                dst = reg.get(4, ('-', 0))[0] or '-'
                print(dst, '%x' % reg[5][1], reg.get(6, (None, -1))[1])
            a += 8
            continue
        a += 4

main(sys.argv[1], sys.argv[2])
