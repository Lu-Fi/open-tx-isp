#!/usr/bin/env python3
"""t21_builtin_bank.py tx-isp-t21.ko OUT.inc : pack the tuning payloads that are built into the stock tx-isp-t21.ko
(.data tparams_day and tparams_night + 0x6640, 0xed40 bytes each) as driver/t21/tx_isp_t21_builtin_bank.inc
(openimp #2536).  One LZ4 block: day, then night ^ day (common/tx_isp_bankpack.h unpacks it).  Matches of at most 1024 bytes; the
same input always gives the same file."""
import struct, sys
OFF, SIZE = 0x6640, 0xed40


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
        while j >= 0 and i - j < 65536 and tries and bl < 1024:
            m = 4 if bl < 4 else 0
            if not bl or (i + bl < n - 5 and d[j + bl] == d[i + bl]):
                m = 0
                while m < 1024 and i + m < n - 5 and d[j + m] == d[i + m]:
                    m += 1
                if m > bl:
                    bl, bo = m, i - j
            j = prev[j]; tries -= 1
        match[i] = (bl, bo)
    ext = lambda v: 0 if v < 15 else 1 + (v - 15) // 255
    # DP from the end: lit[i] = best cost of a sequence that begins at i with k literals then a match
    for i in range(n - 1, -1, -1):
        c = 1 + (n - i) + ext(n - i); b = (n - i, 0, 0)     # all literals to the end
        for k in range(n - i):
            if k >= 64 and b[1]:                    # past any useful literal run
                break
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


def banks(path):
    """day payload + night payload of the stock module"""
    from elftools.elf.elffile import ELFFile
    e = ELFFile(open(path, 'rb')); t = e.get_section_by_name('.symtab'); r = b''
    for n in ('tparams_day', 'tparams_night'):
        s = t.get_symbol_by_name(n)[0]
        r += e.get_section(s['st_shndx']).data()[s['st_value'] + OFF:][:SIZE]
    return r


if __name__ == '__main__':
    d = banks(sys.argv[1]); d = d[:SIZE] + bytes(a ^ b for a, b in zip(d, d[SIZE:]))
    p = pack(d)
    assert unpack(p, 2 * SIZE) == d
    with open(sys.argv[2], 'w') as f:
        f.write('/* Tuning payloads built into the stock tx-isp-t21.ko (tparams_day, tparams_night ^ day; + 0x6640), packed by\n'
                ' * tools/t21_builtin_bank.py; in place until a tuning bin is loaded (openimp #2536). */\n'
                'static const u8 t21_builtin_bank[%d] __initconst = {\n' % len(p))
        for i in range(0, len(p), 24):
            f.write('\t' + ','.join('%d' % x for x in p[i:i + 24]) + ',\n')
        f.write('};\n')
    print('%d -> %d bytes' % (len(d), len(p)))
