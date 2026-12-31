#!/usr/bin/env python3
"""picture.py SOC STOCKDIR DIR BIN [--frames N] [--show]: the same picture through the stock module and through ours.

Both modules are loaded, started by the streamer calls and then get the same frames as hardware input only: statistics in
the DMA buffers the module gave to the ISP, status bits, the interrupt, the threads and work items it wakes.  No function
of a module is called by name, so a value that gets lost or is scaled wrongly on the way from the exposure control to a
block is visible, whoever hands it on.  After each frame every ISP register and every write to the sensor must equal the
stock module; what may differ is listed with its reason in picture_known.txt.
The exposure of the frame comes from what the STOCK module wrote to the sensor, for both sides."""
import random
from restart import *
ISP = 0x13300000


class Cam(Streamer):
    # status word 0: frame done 0, AWB 3, AE zones 4, AE histogram 5, gamma 7, LCE 8, ADR 9, defog 10; word 1: LSC 36, BCSH 52, top 57, AE zones 2 61
    # not raised: TMO 17, its curve is computed with vector instructions the emulator does not have (own oracle)
    ST = (1 << 0 | 1 << 3 | 1 << 4 | 1 << 5 | 1 << 7 | 1 << 8 | 1 << 9 | 1 << 10, 1 << 4 | 1 << 20 | 1 << 25 | 1 << 29, 0)

    def rr(self, r): return struct.unpack('<I', self.k.e.uc.mem_read(ISP + r, 4))[0]
    def wr(self, r, v): self.k.e.uc.mem_write(ISP + r, struct.pack('<I', v & M))
    def dma(self, r, d): self.k.e.uc.mem_write(self.rr(r) & 0x1fffffff, d)

    def threads(self):
        """every kernel thread runs until it waits with nothing to do"""
        k = self.k
        for a, fn, data in list(k.threads):
            n0 = [0, 0]                                   # waits that ended without an event, loop passes
            def stop(*_): n0[1] += 1; return int(n0[0] >= 2 or n0[1] > 200)
            def wait(c, t=1, *_):
                n = k.r32(c)
                if n: k.w32(c, n - 1); n0[0] = 0; return t or 1
                n0[0] += 1; return 0
            k.trap('kthread_should_stop', stop)
            for x in ('wait_for_completion_timeout', 'wait_for_completion_interruptible_timeout'): k.trap(x, wait)
            k.call(fn, data)
            if n0[1] > 200: raise Stopped('thread %s never waits' % k.where(fn))

    def irq(self, n):
        h, th, dev = self.k.res['irq'][n]; r = self.k.call(h, n, dev)
        if r == 2: self.k.call(th, n, dev)

    VIC = 0x13380000; VICIRQ = 38

    def frame(self, f, st):
        k = self.k; b = f & 3
        # frame start: VIC status bit 4 (raw +0x1e0); the module sends the exposure of the last frame to the sensor
        k.e.uc.mem_write(self.VIC + 0x1e0, struct.pack('<I', 0x10)); self.irq(self.VICIRQ); k.e.uc.mem_write(self.VIC + 0x1e0, bytes(4)); k.run_work()
        self.wr(0x19050, b | b << 4); self.wr(0x18050, b); self.wr(0x60, self.rr(0x60) | 2)
        self.dma(0x1902c + 4 * b, st['ae']); self.dma(0x1903c + 4 * b, st['hist']); self.dma(0x1803c + 4 * b, st['awb'])
        for i, v in enumerate(st['rgb']): self.wr(0x180ac + 4 * i, v)
        for i, v in enumerate(st['aes']): self.wr(0x19060 + 4 * i, v)
        for i, v in enumerate(self.ST): self.wr(0x40028 + 0x40 * i, v)
        self.irq(39)
        for i in range(3): self.wr(0x40028 + 0x40 * i, 0)
        k.run_work(); self.threads(); k.run_work()


def expo(s):
    """integration time (lines) and gain in the sensor registers of a SmartSens chip"""
    g = lambda r: s.k.sreg.get(r, 0)
    it = ((g(0x3e00) & 15) << 16 | g(0x3e01) << 8 | g(0x3e02)) >> 4
    return max(1, it), {0: 1, 8: 2, 9: 4, 0xb: 8, 0xf: 16, 0x1f: 32}.get(g(0x3e09), 1) * (g(0x3e06) + 1) * (g(0x3e07) or 128) / 128


def scene(q, w, h, lux, ct, it, gain):
    """statistics of one frame: 15 x 15 zones with a fixed relief, illuminant ct"""
    Y = min(255.0, lux * it * gain); px = w * h // 4 // 225
    z = bytearray(4096); hist = [0] * 256; c1 = min(16383, px // 4)
    for i in range(225):
        l = min(255, max(0, Y * (.4 + 1.2 * (i * 37 % 225) / 225) * q.uniform(.95, 1.05))); s = int(c1 * l) & 0x3fffff
        v = s | s << 22 | s << 44 | c1 << 66 | c1 << 80 | s << 94; z[i * 16:i * 16 + 16] = (v & (1 << 128) - 1).to_bytes(16, 'little'); hist[int(l)] += c1 * 4
    x = (min(max(ct, 2000), 9000) - 2000) / 7000; rg, bg = 1.0 + 1.3 * x, 3.2 - 2.0 * x; o = bytearray(32768); tot = [0, 0, 0]
    for i in range(225):
        l = Y * 4 * (.3 + 1.4 * q.random())
        for b in range(4):
            n = 511 * 4
            for k in range(2):
                c = int(n * (.6 if k == 0 else 1)); G = min(0x3fffff, int(c * l * (.4 + .4 * b) / 4)); R = min(0x3fffff, int(G / rg)); B = min(0x3fffff, int(G / bg))
                struct.pack_into('<4I', o, i * 128 + b * 32 + k * 16, R | (G & 0x3ff) << 22, G >> 10 | (B & 0xfffff) << 12, B >> 20 | G << 2 | (c & 0xff) << 24, c >> 8 & 0x3f)
                if k: tot = [tot[0] + R, tot[1] + G, tot[2] + B]
    return dict(ae=bytes(z), hist=struct.pack('<256I', *[min(0x1fffff, a) for a in hist]) + bytes(1024), awb=bytes(o), rgb=[a & M for a in tot], aes=[int(Y * 1000 * (i + 1)) for i in range(6)]), Y


PHASES = ((3e-2, 5000, 0), (1e-3, 5000, 0), (1e-3, 2800, 0), (3e-2, 7500, 0))      # light, colour temperature, night


def main():
    soc, sd, d, binf = sys.argv[1:5]; n = int(sys.argv[sys.argv.index('--frames') + 1]) if '--frames' in sys.argv else 16; t = time.time(); c = SOC[soc]
    V = Cam(soc, sd, binf, STOCK); O = Cam(soc, d, binf); f = 0
    for s in (V, O): s.start(); s.k.run_work()
    h = lambda v: hex(v) if isinstance(v, int) else v and 'dma%#x+%#x' % v[1:]
    for lux, ct, night in PHASES:
        still = [0, 0]; last = [None, None]; swr = 0
        for i in range(n):
            it, g = expo(V); st, Y = scene(random.Random(7), c['w'], c['h'], lux, ct, it, g)
            for w, s in enumerate((V, O)):
                s.k.swr = []; s.frame(f, st); x = s.state()[0]; still[w] = still[w] + 1 if x == last[w] else 0; last[w] = x
            f += 1; swr += V.k.swr != O.k.swr
        a, b = last; df = [r for r in sorted(set(a) | set(b)) if a.get(r, 0) != b.get(r, 0)]
        print('light %g ct %d night %d: Y %.0f it %d gain %.2f, unchanged for %s frames; sensor writes differ in %d of %d frames; %d registers differ' % (lux, ct, night, Y, it, g, still, swr, n, len(df)))
        for r in df: print('    %05x %s %s' % (r & 0xfffff, h(a.get(r, 0)), h(b.get(r, 0))))
        sys.stdout.flush()
    print('%.0f s' % (time.time() - t), V.k.fault, O.k.fault)


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
