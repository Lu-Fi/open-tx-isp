"""cam32.py -- T32 and T33 (one register map, one library): the calls of the 2.x library and the picture as these chips give it"""
from picture import *
from unicorn import UC_HOOK_BLOCK, UC_ERR_READ_UNALIGNED, UC_ERR_WRITE_UNALIGNED, UcError

SOC.update(t32=dict(io=T40, sensor='gc4653', w=2560, h=1440, chip={0x3f0: 0x46, 0x3f1: 0x53}, tag='PRJ007', cap=0x32000),
           t33=dict(io=T40, sensor='cv2005', w=1920, h=1080, chip={0x3003: 0x20, 0x3002: 5}, tag='PRJ008', cap=0x25800))


def lenient(k):
    """memcpy of this kernel shares its fault table with copy_from_user: a source that is not mapped reads as zero.  The stock T33
    module copies its LDC parameters from address 0 (tisp_ldc_t33_init)."""
    k.trap('memcpy', lambda d, s, n, *_: (k.e.write(d, k.e.read(s, n) if s >= 4096 else bytes(n)) if n else None, d)[1]); unaligned(k)


def unaligned(k):
    """the kernel completes a word access to an odd address (do_ade in arch/mips/kernel/unaligned.c); the stock T33 module has some.
    Unicorn stops there and loses the program counter, so the start of every block is kept"""
    uc = k.e.uc; blk = [0]; run = uc.emu_start; G = UC_MIPS_REG_0
    uc.hook_add(UC_HOOK_BLOCK, lambda u, a, n, ud: blk.__setitem__(0, a))

    def fix(pc):
        """do the access at pc; the address to go on at, or None when it is aligned or no access"""
        w = k.r32(pc); op = w >> 26; n = {0x21: 2, 0x23: 4, 0x25: 2, 0x29: 2, 0x2b: 4}.get(op); a = (uc.reg_read(G + (w >> 21 & 31)) + ((w & 0xffff) ^ 0x8000) - 0x8000) & M
        if not n or not a % n: return None
        b = k.r32(pc - 4) if pc > blk[0] else 0; o = b >> 26; t = None; s, r = (s32(uc.reg_read(G + (b >> i & 31))) for i in (21, 16)); to = pc + ((b & 0xffff ^ 0x8000) - 0x8000) * 4
        if o in (2, 3): t = pc & 0xf0000000 | (b & 0x3ffffff) << 2                          # the access sits behind a jump or a branch
        elif o == 0 and b & 63 in (8, 9): t = s & M
        elif o in (4, 5, 6, 7, 20, 21, 22, 23): t = to if (s == r, s != r, s <= 0, s > 0)[o & 3] else pc + 4
        elif o == 1: t = to if (s >= 0 if b >> 16 & 1 else s < 0) else pc + 4
        r = G + (w >> 16 & 31)
        if op >= 0x28: k.e.write(a, (uc.reg_read(r) & M).to_bytes(4, 'little')[:n])
        else: uc.reg_write(r, int.from_bytes(k.e.read(a, n), 'little', signed=op == 0x21) & M)
        if t is None: return pc + 4
        g = [(x, uc.reg_read(x)) for x in (*range(G, G + 32), UC_MIPS_REG_HI, UC_MIPS_REG_LO, UC_MIPS_REG_CP0_STATUS)]; uc.context_restore(k.e._ctx0)    # forget the delay slot
        for x, v in g: uc.reg_write(x, v)
        return t

    def start(pc, until, *a, **kw):
        while 1:
            try: return run(pc, until, *a, **kw)
            except UcError as x:
                if x.errno not in (UC_ERR_READ_UNALIGNED, UC_ERR_WRITE_UNALIGNED): raise
                pc = next((p for p in map(fix, range(blk[0], blk[0] + 2048, 4)) if p), None); k.fixed = getattr(k, 'fixed', 0) + 1
    uc.emu_start = start


class Cam32(Cam):
    def __init__(self, soc, d, binf, extra=None, ports=True):
        super().__init__(soc, d, binf, {**(extra or {}), 'kfree': self.kfree}, ports); self.stock = extra is not None; uc = self.k.e.uc
        night = os.path.join(os.path.dirname(binf), 'sensor-night.bin')
        self.bins = [open(f, 'rb').read() for f in (binf, night if soc == 't32' else binf)]
        # the core reset takes the settings of all blocks with it (camera: openimp #393 lost the register lists that way)
        uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, ud: uc.mem_write(ISP + 0x1000, bytes(0x7f000)) if v & 15 else None, None, ISP + 0x24, ISP + 0x27)
        # the ISP (+0x24) and the VICs (+0x80024, +0x81024) report the end of their reset at once; a register list is taken at its trigger
        for r in (0x24, 0x80024, 0x81024): uc.hook_add(UC_HOOK_MEM_READ, lambda u, acc, a, n, v, r: self.wr(r, self.rr(r) & ~15), r, ISP + r, ISP + r + 3)
        if soc == 't33' and self.stock: lenient(self.k)
        if soc == 't33': uc.hook_add(UC_HOOK_MEM_READ, lambda *_: self.wr(0, 1), None, ISP, ISP + 3)      # +0: the reset is over
        for t, w in ((0x22010, 0), (0x22014, 32)): uc.hook_add(UC_HOOK_MEM_READ, lambda u, acc, a, n, v, x: self.lists(*x), (t, w), ISP + t, ISP + t + 3)

    def kfree(self, a, *_):         # private_vfree() of both modules tells vmalloc memory by its address; here both kinds lie in one heap
        k = self.k; return k.free('vmalloc' if a in k.res['vmalloc'] else 'kmalloc', a)

    def lists(self, trig, first):
        """register lists: bit n of the trigger +0x22010 / +0x22014 runs the list in word n / 32 + n of the table at +0x22020.  Word 0 = length, then
        blocks: bit 31 consecutive registers (else all values into one port), bits 18..30 number - 1, bits 0..17 register / 4"""
        t = self.rr(trig); uc = self.k.e.uc; self.wr(trig, 0); rd = lambda a, n: struct.unpack('<%dI' % n, uc.mem_read(a & 0x1fffffff, 4 * n))
        for i in range(32):
            if not t >> i & 1: continue
            a = rd(self.rr(0x22020) + 4 * (first + i), 1)[0]; w = rd(a + 4, rd(a, 1)[0]) if a else (); p = 0
            while p < len(w):
                h = w[p]; n = (h >> 18 & 0x1fff) + 1; r = (h & 0x3ffff) << 2; v = w[p + 1:p + 1 + n]; p += 1 + n
                if h >> 31: uc.mem_write(ISP + r, struct.pack('<%dI' % len(v), *v))
                else: self.burst[r] = len(v) << 32 | zlib.crc32(struct.pack('<%dI' % len(v), *v))
            self.nlist = getattr(self, 'nlist', 0) + 1

    def io32(self, cmd, *w, node='tx-isp', raw=None): return self.io_(node, cmd, *w, raw=raw)[1]

    def bin(self, night, slot):
        """the library reads the tuning file and hands over its address and size"""
        b = self.bins[night]; self.k.e.uc.mem_write(self.mem[slot][1], b)
        csc = night != self.dn; self.dn = night
        self.io32(0xc00454c8, raw=struct.pack('<4I2B2x', self.mem[slot][1], len(b), 0, night, csc, 0))

    def start(self):
        k, c = self.k, self.c; io = self.io32; k.swr = []; self.dn = 0; k.open('tx-isp')
        n = c['sensor'].encode(); self.info = struct.pack('<32sI20sii8x5iHHIIiII', n, 1, n, 0x30, 0, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 25, 1)
        io(0x80745405, raw=self.info); io(0xc00454c9, raw=bytes(880))
        self.mem = [struct.unpack('<3I', io(0x800c543a, 0, 0, c['cap'])) for _ in range(2)]; self.slot = 1; self.bin(0, 1)
        io(0xc0085404, 1, 0)
        for get, put, a in ((0x800c5439, 0x800c5438, 0x5c00000), (0x800c5410, 0x800c540f, 0x6000000)):
            z = struct.unpack('<3I', io(get, 0, 0, 0))[2]
            if z: io(put, 0, a, z)
        k.open('isp-m0')
        for x in (0x80085403, 0x80085407, 0x80085409, 0xc008540b): io(x, 1, 0)
        k.open('framechan0'); w, h = c['w'], c['h']
        io(0xc0045483, 1, w, h, 0, 4, 0, 0, 8, *[0] * 21, node='framechan0'); io(0xc0145485, 2, 1, 2, 0, 0, node='framechan0')
        for i in range(2):
            y = 0x4000000 + i * 0x800000; n = w * (h if self.soc == 't33' else h + 15 & ~15); q = [0] * 24; q[0] = i; q[1] = 1; q[12] = 2; q[13] = y; q[14] = n * 3 // 2
            q[16] = y + n; q[17] = w; q[18] = 1; q[19] = h << 16 | w; io(0xc0605487, *q, node='framechan0')
        io(0xc0045489, 1, node='framechan0'); k.run_work()

    def stop(self):
        io = self.io32; k = self.k; io(0xc004548a, 1, node='framechan0'); k.close('framechan0')
        for x in (0x80085403, 0xc008540c, 0x8008540a, 0x80085408): io(x, 0, 0)
        k.close('isp-m0'); io(0xc0085404, 0, 0); io(0x80745406, raw=self.info)
        for a in self.mem[::-1]: io(0x800c543b, a[0], 0, 0)
        k.close('tx-isp')

    def night(self, on): self.slot ^= 1; self.bin(on, self.slot); self.k.run_work(); self.threads()
