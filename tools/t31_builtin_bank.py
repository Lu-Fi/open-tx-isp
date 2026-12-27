#!/usr/bin/env python3
"""t31_builtin_bank.py BANK.bin|tx-isp-t31.ko OUT.inc : pack the 0x137f0-byte tuning bank that is built into the stock
tx-isp-t31.ko (.data tparams + 0x111c0) as driver/t31/tx_isp_tuning_builtin_bank.inc (openimp #2014).
The bank is packed as one LZ4 block (tx_isp_t31_bankpack.h unpacks it).  Optimal parsing, so the same input always gives the same file."""
import struct, sys
SIZE = 0x137f0


def pack(d):
    n = len(d); last = {}
    prev = [0] * n
    for i in range(n - 3):                          # hash chains on 4 bytes
        k = d[i:i + 4]; prev[i] = last.get(k, -1); last[k] = i
    INF = 1 << 60
    # cost[i] = bytes for d[i:] when a new token starts at i; literals run lit
    best = [None] * (n + 1); cost = [INF] * (n + 1); cost[n] = 0
    match = [(0, 0)] * n
    for i in range(n - 12):
        j = prev[i]; bl = bo = 0; tries = 64
        while j >= 0 and i - j < 65536 and tries:
            m = 4 if bl < 4 else 0
            if not bl or (i + bl < n - 5 and d[j + bl] == d[i + bl]):
                m = 0
                while i + m < n - 5 and d[j + m] == d[i + m]:
                    m += 1
                if m > bl:
                    bl, bo = m, i - j
            j = prev[j]; tries -= 1
        match[i] = (bl, bo)
    ext = lambda v: 0 if v < 15 else 1 + (v - 15) // 255
    # DP from the end: lit[i] = best cost of a sequence that begins at i with k literals then a match
    for i in range(n - 1, -1, -1):
        c = 1 + (n - i) + ext(n - i); b = (n - i, 0, 0)     # all literals to the end
        for k in range(0, min(n - i, 300)):
            ml, mo = match[i + k]
            if ml >= 4:
                for l in {ml, min(ml, 18), max(4, ml - 1)}:
                    v = 1 + ext(k) + k + 2 + ext(l - 4) + cost[i + k + l]
                    if v < c:
                        c = v; b = (k, l, mo)
        cost[i] = c; best[i] = b
    out = bytearray(); i = 0

    def ln(v):
        v -= 15
        while v >= 255:
            out.append(255); v -= 255
        out.append(v)
    while i < n:
        k, l, o = best[i]
        out.append(min(k, 15) << 4 | (min(l - 4, 15) if l else 0))
        if k >= 15:
            ln(k)
        out += d[i:i + k]; i += k
        if l:
            out += struct.pack('<H', o)
            if l - 4 >= 15:
                ln(l - 4)
            i += l
    return bytes(out)


def unpack(p, size):
    out = bytearray(); i = 0
    while i < len(p):
        t = p[i]; i += 1; k = t >> 4
        if k == 15:
            while True:
                k += p[i]; i += 1
                if p[i - 1] != 255:
                    break
        out += p[i:i + k]; i += k
        if i >= len(p):
            break
        o = p[i] | p[i + 1] << 8; i += 2; l = t & 15
        if l == 15:
            while True:
                l += p[i]; i += 1
                if p[i - 1] != 255:
                    break
        for _ in range(l + 4):
            out.append(out[-o])
    assert len(out) == size
    return bytes(out)


def bank(path):
    d = open(path, 'rb').read()
    if d[:4] != b'\x7fELF':
        assert len(d) == SIZE; return d
    from elftools.elf.elffile import ELFFile
    e = ELFFile(open(path, 'rb')); s = e.get_section_by_name('.symtab').get_symbol_by_name('tparams')[0]
    return e.get_section(s['st_shndx']).data()[s['st_value'] + 0x111c0:][:SIZE]


if __name__ == '__main__':
    b = bank(sys.argv[1]); p = pack(b)
    assert unpack(p, SIZE) == b
    with open(sys.argv[2], 'w') as f:
        f.write('/* Tuning bank built into the stock tx-isp-t31.ko (.data tparams + 0x111c0), packed by\n'
                ' * tools/t31_builtin_bank.py; used without a tuning bin (openimp #2014). */\n'
                'static const u8 t31_builtin_bank[%d] = {\n' % len(p))
        for i in range(0, len(p), 24):
            f.write('\t' + ','.join('%d' % x for x in p[i:i + 24]) + ',\n')
        f.write('};\n')
    print('%d -> %d bytes' % (len(b), len(p)))
