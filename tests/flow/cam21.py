"""cam21.py -- T21: the calls of its library, kernel functions as a structure and night control as on T31 (cam31.py); own registers,
statistics and a shorter format block"""
from cam31 import *

SOC.update(t21=dict(io=T23, sensor='jxf23', w=1920, h=1080, chip={0x0a: 0x0f, 0x0b: 0x23}, addr=0x40, regbytes=1, info=80))


class Dev21(Dev31):
    TABLE = 60          # a smaller table than T31

    def _models(self):
        super()._models(); self.trap('alloc_pages_exact', lambda n, *_: self.alloc(n, 'pages', 4096)); self.trap('free_pages_exact', lambda a, *_: self.free('pages', a))
        self.trap('seq_vprintf', lambda m, f, a, *_: self.seqs.setdefault(m, []).append(self.fmt(f, struct.unpack('<16I', self.e.read(a, 64)))) or 0)


class Cam21(Cam31):
    DEV = Dev21
    FS = dict(FS, fmt=0xc04c56c3, getfmt=0x404c56c4)
    FIFO = 0x246c, 0x2474, 0x247c               # address of a free buffer, of a finished one, bit 0: no finished one left
    STATUS = 0x84
    LINES = {37: [(0x84, 0x88)], 38: [(0x10100, 0x10108)]}
    # 0 frame of channel 0, 16 AE zones, 17 AE histogram, 18 white balance, 19 AF, 20 tone mapping, 21 defog
    ST = 1 << 0 | 0x3f << 16
    ACK = staticmethod(lambda a: a in (ISP + 0x88, ISP + 0x10108, *(ISP + 0x247c + 0x100 * n for n in range(3))))

    def enabled(self, s): return self.rr(0x80) if s == 0x84 else ~self.rr(s + 4) & M

    def fmt(self, w, h, tp=1):
        f = [0] * 19; f[0:5] = tp, w, h, NV12, 4; f[6] = w * h * 3 // 2; f[7] = 8; f[14:17] = 1, w, h; return f

    def expo(self):
        g = lambda r: self.k.sreg.get(r, 0); return max(1, g(1) | g(2) << 8), (1 + (g(0) & 15) / 16) * (1 << (g(0) >> 4))

    def frame(self, f, st):
        k = self.k; b = f & 3; self.wr(0x10100, 1); self.irq(38); self.wr(0x10100, 0); k.run_work()
        for r, d in ((0x72c, 'ae'), (0x73c, 'hist'), (0x83c, 'awb'), (0xe28, 'adr'), (0x1464, 'dfg'), (0x9a8, 'af')): self.dma(r + 4 * b, st[d])
        for r, v in ((0x750, b | b << 4), (0x850, b), (0xe3c, b), (0x1500, b), (0x9bc, b)): self.wr(r, v)
        if self.free[0]: self.ready[0].append(self.free[0].pop(0))
        self.wr(self.STATUS, self.ST); self.irq(37); self.wr(self.STATUS, 0); k.run_work(); self.threads(); k.run_work()

    # the noise filters are set with a block behind a pointer on this chip, not with one value
    SETTINGS = tuple(x[:3] + (x[3].replace(' temper=200 sinter=60', ''),) for x in Cam31.SETTINGS)

    def scene(self, *a): return scene21(*a)


def scene21(q, w, h, lux, ct, it, gain):
    """statistics of one frame: 15 x 15 zones with a fixed relief, colour temperature ct (0 = coloured light, far outside the white area)"""
    Y = min(255.0, lux * it * gain); px = w * h // 4 // 225; x = (min(max(ct, 2000), 9000) - 2000) / 7000; r0, b0 = (.92 - .5 * x, .32 + .5 * x) if ct else (.2, 2.5)
    lim = lambda v, m: max(0, min(m, int(v))); ae = bytearray(4096); awb = bytearray(4096); hist = [0] * 256; zl = []; u = lambda *t: sum(v << s for v, s in t)
    for i in range(225):
        l = lim(Y * (.35 + 1.3 * (i * 37 % 225) / 225) * q.uniform(.96, 1.04), 255); zl.append(l)
        lo = px // 3 if l < 24 else px // 40; hi = px // 2 if l > 225 else px // 60 if l > 120 else 0; mid = px - lo - hi; dk = lo * min(l, 16); br = hi * 245
        ae[i * 16:i * 16 + 16] = u((lim(dk, 0x1fffff), 0), (lim(l * px - dk - br, 0x1fffff), 21), (lim(br, 0x1fffff), 42), (lim(lo, 8191), 63), (lim(hi, 8191), 76)).to_bytes(16, 'little')
        g = px * l; R, G, B = (lim(v * q.uniform(.97, 1.03), 0x1fffff) for v in (g * r0, g, g * b0))
        awb[i * 16:i * 16 + 16] = u((R, 0), (G, 21), (B, 42), (lim(mid, 8191), 63)).to_bytes(16, 'little')
        hist[l] += mid; hist[min(16, l)] += lo; hist[245] += hi
    adr = bytearray(2048); dfg = bytearray(4096); hh = [0] * 520; p = w * h // 4 // 200
    for i in range(20):
        l = zl[i * 225 // 20]; n = [10] * 5; n[min(4, l // 52)] = 200; struct.pack_into('<Q', adr, 8 + i * 8, u((min(0xffffff, l * (w * h // 80) // 16), 0), *((v, 24 + 8 * j) for j, v in enumerate(n))))
    for l in zl: hh[min(511, l * 2)] = min(4095, hh[min(511, l * 2)] + 102)
    for i in range(103): struct.pack_into('<Q', adr, 168 + i * 8, u(*((hh[i * 5 + j], 12 * j) for j in range(5))))
    for i in range(200):
        l = zl[i * 225 // 200]; a = [lim(l * p * k, 0x1fffff) for k in (b0, 1, r0)]; c = [lim(v * .8, 0x1fffff) for v in a]
        dfg[8 + i * 16:24 + i * 16] = u((a[0], 0), (a[1], 21), (a[2], 42), (c[0] & 1, 63), (c[1], 64), (c[2] & 0x7ff, 85), (c[2] >> 11, 96), (c[0] >> 1, 106)).to_bytes(16, 'little')
    return dict(ae=bytes(ae), awb=bytes(awb), adr=bytes(adr), dfg=bytes(dfg), af=bytes(range(1, 65)) * 64, hist=struct.pack('<512I', *hist, *(v // 5 for v in hist))), Y
