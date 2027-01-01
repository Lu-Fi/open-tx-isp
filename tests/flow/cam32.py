"""cam32.py -- T32 and T33 (one register map, one library): the calls of the 2.x library and the picture as these chips give it"""
from picture import *
import ctypes, subprocess, tempfile, mxu2_uc
from unicorn import UC_HOOK_CODE, UC_ERR_READ_UNALIGNED, UC_ERR_WRITE_UNALIGNED, UcError

SOC.update(t32=dict(io=T40, sensor='gc4653', w=2560, h=1440, chip={0x3f0: 0x46, 0x3f1: 0x53}, tag='PRJ007', cap=0x32000),
           t33=dict(io=T40, sensor='cv2005', w=1920, h=1080, chip={0x3003: 0x20, 0x3002: 5}, tag='PRJ008', cap=0x25800))


# memcpy and memset as MIPS code: the T32 module of ours copies single words 37000 times a frame.  memcpy of this kernel shares its fault
# table with copy_from_user, so a source that is not mapped reads as zero: the stock T33 module copies its LDC parameters from address 0
# (tisp_ldc_t33_init).  beqz n; if src < 4096 clear; words if both are aligned, else bytes; memset at +31 words
Kseg0.code = struct.pack('<39I',
    0x10c00016, 0x00801025, 0x2ca81000, 0x15000015, 0x00854025, 0x01064025, 0x31080003, 0x15000009, 0x00000000, 0x8ca80000, 0x24a50004, 0x24c6fffc,
    0xac880000, 0x14c0fffb, 0x24840004, 0x03e00008, 0x00000000, 0x90a80000, 0x24a50001, 0x24c6ffff, 0xa0880000, 0x14c0fffb, 0x24840001, 0x03e00008,
    0x00000000, 0xa0800000, 0x24c6ffff, 0x14c0fffd, 0x24840001, 0x03e00008, 0x00000000, 0x10c00005, 0x00801025, 0xa0850000, 0x24c6ffff, 0x14c0fffd,
    0x24840001, 0x03e00008, 0x00000000)
Kseg0.native = {'memcpy': NATIVE, 'memset': NATIVE + 4 * 31}


def clib(so=[]):
    """mxhook.c, compiled once"""
    import unicorn.unicorn_py3.unicorn as uu
    if not so:
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(['cc', '-O2', '-shared', '-fPIC', '-o', d + '/h.so', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mxhook.c')], check=True); so += [ctypes.CDLL(d + '/h.so'), uu.uclib.uc_hook_add]
        for n in ('reg_read', 'reg_write', 'mem_read', 'mem_write', 'emu_stop'): ctypes.c_void_p.in_dll(so[0], n).value = ctypes.cast(getattr(uu.uclib, 'uc_' + n), ctypes.c_void_p).value
        ctypes.c_int.in_dll(so[0], 'R0').value = UC_MIPS_REG_0
    return so[0]


def chook(uc, kind, f, data, a, b):
    clib(); h = ctypes.c_size_t(); r = clib.__defaults__[0][1](uc._uch, ctypes.byref(h), kind, ctypes.cast(f, ctypes.c_void_p), ctypes.cast(data, ctypes.c_void_p), ctypes.c_uint64(a), ctypes.c_uint64(b))
    if r: raise Missing('uc_hook_add returns %d' % r)
    return h


class Fast(mxu2_uc.Mxu2):
    """MXU2 with the C hook of mxhook.c: a table with one entry per code word"""
    K = 'NONE OP3 SHI AND OR BSEL SHUF Z MF MT REPI INSF LI LOAD STORE LOADX STOREX SRLRI MINU BAD'.split()
    O3 = 'ADD SUB MUL MADD DIVU ADDSS ADDUU SUBSS SUBUU SUBSA SUBUA CEQ CLTS CLTU CLEU SLL SRA SRL SRLR'.split()
    ONE = dict(ANDV='AND', ORV='OR', BSELV='BSEL', SHUFV='SHUF', MFCPU='MF', MTCPUS='MT', MTCPUU='MT', REPI='REPI', INSFMXU='INSF', LI='LI', LU1Q='LOAD', SU1Q='STORE', LU1QX='LOADX', SU1QX='STOREX', SRLRI='SRLRI', MINU='MINU')

    def ent(self, a):
        w = struct.unpack('<I', self.e.read(a, 4))[0]; c = mxu2_uc.decode(w); k = self.K.index
        if not c: return (k('BAD'),) + (0,) * 7 if mxu2_uc.looks_mxu2(w) else None
        n, f, es = c; op = 0; kind = self.ONE.get(n)
        if n in self.O3: kind, op = 'OP3', self.O3.index(n)
        elif n in ('SLLI', 'SRAI', 'SRLI', 'SRARI'): kind, op = 'SHI', ('SLLI', 'SRAI', 'SRLI', 'SRARI').index(n)
        elif n in ('CEQZ', 'CNEZ', 'CLTZ'): kind, op = 'Z', ('CEQZ', 'CNEZ', 'CLTZ').index(n)
        elif n == 'MTCPUS': op = 1
        o = f.get('offset', 0)
        return k(kind or 'BAD'), op, es, f.get('vrd', f.get('rd', 0)), f.get('base', f.get('vrs', f.get('rs', 0))), f.get('index', f.get('vrt', 0)), f.get('vrr', 0), o - 0x400 if o & 0x200 else f.get('imm', o)

    def __init__(self, e):
        self.e = e; uc = e.uc; lib = clib()
        text = [(b, z['sh_size'] & ~3) for i, b in e.secbase.items() for z in (e.elf.get_section(i),) if z['sh_flags'] & 4 and z['sh_size']]
        lo = min(b for b, _ in text); n = max(b + z for b, z in text) - lo >> 2; self.tab = (ctypes.c_int32 * (8 * n))(); hot = []
        for b, z in text:
            for i, w in enumerate(struct.unpack('<%dI' % (z // 4), e.read(b, z))):
                if mxu2_uc.looks_mxu2(w): hot.append(b + 4 * i)
        for a in hot: i = (a - lo) * 2; self.tab[i:i + 8] = self.ent(a); e.write(a, bytes(4))
        uc.ctl_flush_tb()
        self.mod = ctypes.create_string_buffer(16 + 528 + 8 + 16); ctypes.memmove(self.mod, struct.pack('<QII', ctypes.addressof(self.tab), lo, n), 16); self.hh = []
        first = last = None
        for a in hot + [None]:
            if first is not None and (a is None or a > last + 4096):
                for k in (0, KSEG0):
                    self.hh.append(chook(uc, UC_HOOK_CODE, lib.hook, self.mod, first | k, last + 3 | k))
                first = None
            if first is None: first = a
            last = a

    n = property(lambda self: struct.unpack_from('<Q', self.mod, 16 + 528)[0])


def unaligned(k):
    """the kernel completes a word access to an odd address (do_ade in arch/mips/kernel/unaligned.c); the stock T33 module has some.
    Unicorn stops there and loses the program counter, so a hook keeps the address of every instruction"""
    uc = k.e.uc; blk = (ctypes.c_uint32 * 1)(); run = uc.emu_start; G = UC_MIPS_REG_0
    k.blk = chook(uc, UC_HOOK_CODE, clib().block, blk, 1, 0)

    def fix(pc):
        """do the access at pc; the address to go on at, or None when it is aligned or no access"""
        w = k.r32(pc); op = w >> 26; n = {0x21: 2, 0x23: 4, 0x25: 2, 0x29: 2, 0x2b: 4}.get(op); a = (uc.reg_read(G + (w >> 21 & 31)) + ((w & 0xffff) ^ 0x8000) - 0x8000) & M
        if not n or not a % n: return None
        b = k.r32(pc - 4); o = b >> 26; t = None; s, r = (s32(uc.reg_read(G + (b >> i & 31))) for i in (21, 16)); to = pc + ((b & 0xffff ^ 0x8000) - 0x8000) * 4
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
                pc = fix(blk[0]); k.fixed = getattr(k, 'fixed', 0) + 1
                if pc is None: raise
    uc.emu_start = start


class Cam32(Cam):
    NO_TIMEOUT = True           # a thread that waits for the frame start with a limit of 200 ms is never that late: the exposure must not go out between two frames

    def __init__(self, soc, d, binf, extra=None, ports=True):
        super().__init__(soc, d, binf, {**(extra or {}), 'kfree': self.kfree}, ports); self.stock = extra is not None; uc = self.k.e.uc
        night = os.path.join(os.path.dirname(binf), 'sensor-night.bin')
        self.bins = [open(f, 'rb').read() for f in (binf, night if soc == 't32' else binf)]
        self.mx = Fast(self.k.e)
        # the core reset takes the settings of all blocks with it (camera: openimp #393 lost the register lists that way)
        uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, ud: uc.mem_write(ISP + 0x1000, bytes(0x7f000)) if v & 15 else None, None, ISP + 0x24, ISP + 0x27)
        # the ISP (+0x24) and the VICs (+0x80024, +0x81024) report the end of their reset at once; a register list is taken at its trigger
        for r in (0x24, 0x80024, 0x81024): uc.hook_add(UC_HOOK_MEM_READ, lambda u, acc, a, n, v, r: self.wr(r, self.rr(r) & ~15), r, ISP + r, ISP + r + 3)
        if soc == 't33' and self.stock: unaligned(self.k)
        if soc == 't33': uc.hook_add(UC_HOOK_MEM_READ, lambda *_: self.wr(0, 1), None, ISP, ISP + 3)      # +0: the reset is over
        for t, w in ((0x22010, 0), (0x22014, 32)): uc.hook_add(UC_HOOK_MEM_READ, lambda u, acc, a, n, v, x: self.lists(*x), (t, w), ISP + t, ISP + t + 3)
        # a write starts lists and stops none: what an earlier write started has run (stock starts list after list without a wait as well)
        for t, w in ((0x22010, 0), (0x22014, 32)): uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, x: self.lists(*x), (t, w), ISP + t, ISP + t + 3)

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
                if r == 0x32024: v = v[:1728]        # lens shading mesh: stock T32 sends its whole buffer of 3456 words, ours the 1728 of this picture size
                if h >> 31: uc.mem_write(ISP + r, struct.pack('<%dI' % len(v), *v))
                else: self.burst[r] = len(v) << 32 | zlib.crc32(struct.pack('<%dI' % len(v), *v))
            self.nlist = getattr(self, 'nlist', 0) + 1

    def io32(self, cmd, *w, node='tx-isp', raw=None): return self.io_(node, cmd, *w, raw=raw)[1]

    def bin(self, night, slot, damaged=False):
        """the library reads the tuning file and hands over its address and size"""
        b = self.bins[night]
        if damaged: b = bytearray(b); b[5000:30000] = bytes(x ^ (not i % 7) for i, x in enumerate(b[5000:30000])); b = bytes(b)
        self.k.e.uc.mem_write(self.mem[slot][1], b)
        csc = night != self.dn; self.dn = night
        self.io32(0xc00454c8, raw=struct.pack('<4I2B2x', self.mem[slot][1], len(b), 0, night, csc, 0))

    def start(self, night=0):
        k, c = self.k, self.c; io = self.io32; k.swr = []; self.dn = 0; k.open('tx-isp')
        n = c['sensor'].encode(); self.info = struct.pack('<32sI20sii8x5iHHIIiII', n, 1, n, 0x30, 0, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 25, 1)
        io(0x80745405, raw=self.info); io(0xc00454c9, raw=bytes(880))
        self.mem = [struct.unpack('<3I', io(0x800c543a, 0, 0, c['cap'])) for _ in range(2)]; self.slot = 1; self.bin(night, 1)
        io(0xc0085404, 1, 0)
        soc_ipc = self.soc == 't33'
        for get, put, a in ((0x800c5439, 0x800c5438, 0x5c00000), (0x800c5410, 0x800c540f, 0x6000000)):
            z = struct.unpack('<3I', io(get, 0, 0, 0))[2]
            if z or soc_ipc and put == 0x800c5438: io(put, 0, a if z else 0, z)       # the T33 library hands the IPC memory over also when it needs none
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

    def night(self, on, damaged=False): self.slot ^= 1; self.bin(on, self.slot, damaged); self.k.run_work(); self.threads()

    # interrupt status: word 0 (+0x30028) frame end 0, AWB 3, AE zones 4, AE histogram 5, LCE 8, TMO 9, defog 10, LSF 30; word 1 (+0x300a8) the
    # frame-end callbacks of the blocks, 32 + n in irq_func_cb of the stock module: MSCA 33, LSC 36, GIB 40, CCM 45, gamma 46, CSC 48, BCSH 52, top 57
    WORDS = (0x30028, 0x300a8, 0x300b8); VIC = 0x13380000
    ST0 = sum(1 << b for b in (0, 3, 4, 5, 8, 9, 10, 30))
    ST1 = dict(t32=sum(1 << b - 32 for b in (33, 36, 40, 45, 46, 48, 52, 57)), t33=sum(1 << b - 32 for b in (33, 36, 38, 39, 40, 42, 43, 45, 46, 47, 48, 50, 51, 52, 53, 54, 55, 56, 57)))
    # registers that hold the address of a buffer of the module: compared as the offset in it, the two modules allocate in other sizes
    PTR = [a for x, y in ((0x5078, 1), (0x70e0, 1), (0x7100, 4), (0xa210, 4), (0xa230, 1), (0xc090, 4), (0xc0a4, 1), (0x16078, 4), (0x17068, 8), (0x18108, 4), (0x22020, 1), (0x24018, 2), (0x2504c, 2), (0x25068, 2)) for a in range(x, x + 4 * y, 4)]
    PORTS = {}
    LINES = {37: [(a, a - 4) for a in range(0x30028, 0x300e0, 16) if a & 0xf0 in (0x20, 0x30, 0x60, 0xa0, 0xb0, 0xc0, 0xd0)], 38: [(a + b, a + b + 16) for b in (0x80000, 0x81000) for a in (0x1e0, 0x1e4)]}

    def state(self):
        r, w = Streamer.state(self); k = self.k
        for a, v in list(r.items()):
            if isinstance(v, tuple): r[a] = self.rr(a - ISP)
        for a in self.PTR:
            v = self.rr(a); b = next((v - (b & 0x1fffffff) for t in ('kmalloc', 'dma', 'pages') for b, n in k.res[t].items() if not v & 7 and b & 0x1fffffff <= v < (b & 0x1fffffff) + n), None)
            if b is not None: r[ISP + a] = ('dma', 0, b)
        # lens shading mesh of the T33: the ISP reads it from memory (+0x5078); under the register of the T32 mesh port
        if self.soc == 't33': r[ISP + 0x32024] = zlib.crc32(k.e.uc.mem_read(self.rr(0x5078), 0x6000))
        r.update((ISP + p, v) for p, v in self.burst.items()); return r, w

    def expo(self):
        """integration time (lines) and gain in the sensor registers"""
        g = lambda r: self.k.sreg.get(r, 0)
        if self.soc == 't32': return max(1, g(0x202) << 8 | g(0x203)), max(1, (g(0x2b8) << 6 | g(0x2b9)) / 64)
        return max(1, (g(0x301d) << 8 | g(0x301c)) - (g(0x304a) << 16 | g(0x3049) << 8 | g(0x3048))), 10 ** (g(0x3118) * .3 / 20)

    def scene(self, q, w, h, lux, ct, it, gain):
        """one frame as the statistics of the blocks: 15 x 15 zones with a fixed relief, illuminant ct"""
        flat = self.soc == 't33'; Y = min(255.0, lux * it * gain); c = min(16383, w * h // 4 // 225); hist = [0] * 256; out = {}
        ae = bytearray(4096); awb = bytearray(0x7400 if flat else 0x7000)
        for i in range(225):
            l = min(255, max(0, Y * (.4 + 1.2 * (i * 37 % 225) / 225) * q.uniform(.95, 1.05))); s = int(c * l) & 0x3fffff; hist[int(l)] += c * 4; lo, hi = c * (l < 30), c * (l > 230)
            if flat: struct.pack_into('<3I2H', ae, 8 + 16 * i, s, s, s, lo, hi)
            else: ae[8 + 16 * i:24 + 16 * i] = (s | s << 22 | s << 44 | lo << 66 | hi << 80 | s << 94).to_bytes(16, 'little')
        hs = struct.pack('<256I', *(min(0xffffff, x) for x in hist)); hs = struct.pack('<2I', 0, 0) + hs if flat else hs
        ill = lambda c: ((min(max(c, 2000), 9000) - 2000) / 7000 * 1.3 + 1, 3.2 - (min(max(c, 2000), 9000) - 2000) / 3500) if c else (4.5, .3)
        for y in range(15):
            for x in range(15):
                l = Y * 4 * (.3 + 1.4 * q.random()); a, b = ill(ct if l > Y * 4 or not ct else ct + 3000 if ct < 5000 else ct - 2500); cn = int(c * .6)      # mixed light: the darker half of the zones has another colour
                G = min(0x3fffff, int(c * l)); v = [min(0x3fffff, int(G / a)), G, min(0x3fffff, int(G / b))]; p = [int(k * .6) for k in v]
                if flat: struct.pack_into('<6I2H', awb, 8 + y * 424 + x * 28, *v, *p, c, cn)
                else:       # 26 words for 4 zones: 5 sums of 22 and 14 bits for all quads, the same for the white ones; the last count in the gap behind them
                    n = 0
                    for k, (z, bits) in enumerate(zip((*v, G // 4, c, *p, p[1] // 4, cn), (22, 22, 22, 22, 14) * 2)): n |= z << (0, 22, 44, 66, 88, 102, 124, 146, 168, 190)[k]
                    o = 4 * (2 + y * (3 * 26 + 3 * 6 + 2) + (x >> 2) * 26 + (x & 3) * 6); t = n >> 192; awb[o:o + 24] = (n & (1 << 192) - 1).to_bytes(24, 'little')
                    j = (24, 18, 13, 7)[x & 3] if x < 12 else {12: 18, 13: 12, 14: 7}[x]; sh = 16 * (x & 1); m = struct.unpack_from('<I', awb, o + 4 * j)[0]
                    struct.pack_into('<I', awb, o + 4 * j, m & ~(0xfff << sh) | t << sh)
        g = bytes().join(struct.pack('<2I', (a := min(0x1fffff, int(c * Y * (.5 + i / 180)))) | (a & 0x7ff) << 21, a >> 11 | a << 10) for i in range(180))
        lce = struct.pack('<I', 500 | 700 << 16) * (144 * 8 * 8) + struct.pack('<I', int(min(0xffffff, c * Y))) * ((0x9900 - 0x9000) // 4)
        return dict(ae=bytes(ae), hist=hs, awb=bytes(awb), defog=g.ljust(2048, b'\0'), lce=lce, tmo=adr_stat(q, w, h, Y / 255)), Y

    def bank(self, r, b, d):
        """the hardware fills buffer b of 4; the others hold black, so a module that reads the wrong one is noticed"""
        for i in range(4):
            if self.rr(r + 4 * i): self.dma(r + 4 * i, d if i == b else bytes(len(d)))

    def frame(self, f, st):
        k = self.k; b = f & 3; h = b + 1 & 3; k.clock += 40_000_000
        for n in ('jiffies', 'jiffies_64'):       # 40 ms have passed
            if n in getattr(k.e, 'kdata', {}): a = k.e.kdata[n]; k.w32(a, k.r32(a) + 4)
        self.wr(0x801e0, 0x10); self.wr(0x8020c, 0); self.irq(38); self.wr(0x801e0, 0); k.run_work(); self.threads()
        self.bank(0x17068, b, st['ae']); self.bank(0x17078, h, st['hist']); self.wr(0x1708c, b << 4 | h)
        self.bank(0x16078, b, st['awb']); self.wr(0x1608c, b)
        self.bank(0xa210, b, st['defog']); self.wr(0xa230, self.rr(0xa210 + 4 * b)); self.bank(0xc090, b, st['lce'][:0x9900 if self.soc == 't32' else 0x4d08]); self.wr(0xc088, b)
        if self.soc == 't32': self.bank(0x7100, b, st['tmo']); self.wr(0x7118, b)
        for a, v in zip(self.WORDS, (self.ST0, self.ST1[self.soc], 0)): self.wr(a, v)
        self.irq(37)
        for a in self.WORDS: self.wr(a, 0)
        self.threads(); k.run_work()       # the AE thread is a real-time one: it runs before the work items of the same interrupt

    def done(self):
        for t, w in ((0x22010, 0), (0x22014, 32)): self.lists(t, w)
