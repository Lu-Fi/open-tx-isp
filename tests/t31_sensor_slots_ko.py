#!/usr/bin/env python3
# t31_sensor_slots_ko.py <tx-isp-t31.ko>   (openimp #2002)
# Reads the slot -> sensor event tables of the stock ko: the jump tables of ispcore_irq_fs_work and
# ispcore_irq_thread_handle (.rodata words that point into the function) and the "lui s0,0x200; addiu s0,s0,N"
# blocks they select.  Prints one line per sender: "<name> e0 e1 e2 e3 e4 e5 e6" (hex, "-" = slot not sent
# by this table) and "logic <event>" for the unconditional LOGIC call of the thread.  Found by symbol name,
# so it works for every build of the ko.
import struct, sys

def main(path):
    d = open(path, 'rb').read()
    shoff, = struct.unpack_from('<I', d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
    sh = [struct.unpack_from('<10I', d, shoff + i * shentsize) for i in range(shnum)]
    strs = sh[shstrndx]
    def sname(o):
        b = strs[4] + o
        return d[b:d.index(b'\0', b)].decode()
    sec = {sname(s[0]): (i, s) for i, s in enumerate(sh)}
    ti, t = sec['.text']; _, ro = sec['.rodata']
    _, st = sec['.symtab']; strtab = sh[st[6]]
    text = d[t[4]:t[4] + t[5]]; rod = d[ro[4]:ro[4] + ro[5]]
    funcs = {}
    for o in range(st[4], st[4] + st[5], 16):
        n, val, size, info, _, shndx = struct.unpack_from('<IIIBBH', d, o)
        if shndx == ti and (info & 15) == 2:
            b = strtab[4] + n
            funcs[d[b:d.index(b'\0', b)].decode()] = (val, size)
    def w(a):
        return struct.unpack_from('<I', text, a)[0]
    def event_at(a):
        # block "lui s0,0x200 ; [b tail] ; addiu s0,s0,N"
        if w(a) != 0x3c100200:
            return None
        for k in (4, 8):
            x = w(a + k)
            if x >> 16 == 0x2610:
                return 0x2000000 + (x & 0xffff)
        return None
    def table(name):
        lo, size = funcs[name]
        run, best = [], []
        for o in range(0, len(rod) - 3, 4):
            v, = struct.unpack_from('<I', rod, o)
            if lo <= v < lo + size:
                run.append(v)
            else:
                if len(run) > len(best):
                    best = run
                run = []
        if len(run) > len(best):
            best = run
        return lo, size, best
    lo, size, tb = table('ispcore_irq_fs_work')
    if len(tb) != 7:
        sys.exit('fs work: jump table has %d entries' % len(tb))
    print('fs', ' '.join('%x' % e if e else '-' for e in map(event_at, tb)))
    lo, size, tb = table('ispcore_irq_thread_handle')
    if len(tb) != 6:
        sys.exit('thread: jump table has %d entries' % len(tb))
    ev = [event_at(a) for a in tb]
    # slot 0 has no table entry: the block after the table jump "jr v0 ; nop"
    jr = [a for a in range(lo, lo + size, 4) if w(a) == 0x00400008 and w(a + 4) == 0]
    if len(jr) != 1:
        sys.exit('thread: table jump not found')
    ev.insert(0, event_at(jr[0] + 8))
    # slot 5 calls the sensor ioctl itself: "lui a1,0x200 ... addiu a1,a1,N" in its block
    a = tb[4]
    for k in range(0, 0x40, 4):
        if w(a + k) == 0x3c050200:
            for j in (4, 8):
                if w(a + k + j) >> 16 == 0x24a5:
                    ev[5] = 0x2000000 + (w(a + k + j) & 0xffff)
            break
    print('thread', ' '.join('%x' % e if e else '-' for e in ev))
    # LOGIC: first "lui a1,0x200 ; addiu a2,sp,16 ; addiu a1,a1,N" before the slot loop
    for a in range(lo, jr[0], 4):
        if w(a) == 0x3c050200:
            for j in (4, 8):
                if w(a + j) >> 16 == 0x24a5:
                    print('logic %x' % (0x2000000 + (w(a + j) & 0xffff)))
                    return
    sys.exit('thread: LOGIC call not found')

main(sys.argv[1])
