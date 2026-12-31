#!/usr/bin/env python3
"""picture.py SOC STOCKDIR DIR BIN [--frames N] [--show]: the same picture through the stock module and through ours.

Both modules are loaded, started by the streamer calls and then get the same frames as hardware input only: statistics in
the DMA buffers the module gave to the ISP, status bits, the interrupt, the threads and work items it wakes.  No function
of a module is called by name, so a value that gets lost or is scaled wrongly on the way from the exposure control to a
block is visible, whoever hands it on.  After each frame every ISP register and every write to the sensor must equal the
stock module; what may differ is listed with its reason in picture_known.txt.
The brightness of a frame follows from the exposure the same module wrote to the sensor before, so both control loops are
closed."""
import random
from restart import *
ISP = 0x13300000


class Cam(Streamer):
    # status word 0: frame done 0, AWB 3, AE zones 4, AE histogram 5, gamma 7, LCE 8, ADR 9, defog 10; word 1: LSC 36, frame done for the tuning node 50, BCSH 52, top 57, AE zones 2 61
    # not raised: TMO 17, and its statistics stay empty: both modules compute its curve with vector instructions the
    # emulator does not have (own oracle)
    ST = (1 << 0 | 1 << 3 | 1 << 4 | 1 << 5 | 1 << 7 | 1 << 8 | 1 << 9 | 1 << 10, 1 << 4 | 1 << 18 | 1 << 20 | 1 << 25 | 1 << 29, 0)

    def __init__(self, soc, d, binf, extra=None): self.stock = extra is not None; super().__init__(soc, d, binf, extra)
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

    def night(self, on):
        """the running mode control of the library: envelope {channel, get, id, pointer to the value} on the tuning node"""
        # stock sleeps in the call until a frame interrupt has applied the mode: the ISP goes on while the caller sleeps
        done = [0]
        def tick(call):          # frame done without statistics: a frame with statistics would give this side one step more
            done[0] = 1; h, _, dev = self.k.res['irq'][39]
            for a, v in zip(self.WORDS, (1 << 0, 1 << 18, 0)): self.wr(a, v)
            call(h, 39, dev)
            for a in self.WORDS: self.wr(a, 0)
        def sleep(t, *_):
            if not done[0]: tick(self.k.nested)
            return 0                                      # the condition is passed by value: the caller sleeps the full time
        self.k.trap('schedule_timeout', sleep)
        u = self.k.user; r, _ = self.k.ioctl('isp-m0', 0xc0105435, struct.pack('<4I', 0, 0, 0x08000071, u + 0x100).ljust(0x100, b'\0') + struct.pack('<I', on))
        # stock 0x923c copies its condition before it waits, so it always reports a timeout (-145) after the switch
        if r and not (r == -145 and self.stock): raise Stopped('day / night control returns %d' % r)
        if not done[0]: tick(self.k.call)                     # ours does not sleep: the same interrupt after the call
        self.k.run_work(); self.threads()

    WORDS = (0x40028, 0x400a8, 0x400b8)          # raw status of callback slots 0..31, 32..63, 64..; +0x40068 holds errors
    VIC = 0x13380000; VICIRQ = 38

    def frame(self, f, st):
        k = self.k; b = f & 3
        # frame start: VIC status bit 4 (raw +0x1e0); the module sends the exposure of the last frame to the sensor
        k.e.uc.mem_write(self.VIC + 0x1e0, struct.pack('<I', 0x10)); self.irq(self.VICIRQ); k.e.uc.mem_write(self.VIC + 0x1e0, bytes(4)); k.run_work()
        self.wr(0x19050, b | b << 4); self.wr(0x18050, b); self.wr(0x60, self.rr(0x60) | 2)
        self.dma(0x1902c + 4 * b, st['ae']); self.dma(0x1903c + 4 * b, st['hist']); self.dma(0x1803c + 4 * b, st['awb'])
        for x in range(4): self.dma(0xc290 + 4 * x, st['lce'])
        for i, v in enumerate(st['rgb']): self.wr(0x180ac + 4 * i, v)
        for i, v in enumerate(st['aes']): self.wr(0x19060 + 4 * i, v)
        for a, v in zip(self.WORDS, self.ST): self.wr(a, v)
        self.irq(39)
        for a in self.WORDS: self.wr(a, 0)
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
    def ill(c): x = (min(max(c, 2000), 9000) - 2000) / 7000; return 1.0 + 1.3 * x, 3.2 - 2.0 * x
    o = bytearray(32768); tot = [0, 0, 0]
    for i in range(225):
        # mixed light: the darker half of the zones has another colour, so the brightness weights decide the result
        l = Y * 4 * (.3 + 1.4 * q.random()); rg, bg = ill(ct if l > Y * 4 else ct + 3000 if ct < 5000 else ct - 2500)
        for b in range(4):
            n = 511 * 4
            for k in range(2):
                c = int(n * (.6 if k == 0 else 1)); G = min(0x3fffff, int(c * l * (.4 + .4 * b) / 4)); R = min(0x3fffff, int(G / rg)); B = min(0x3fffff, int(G / bg))
                struct.pack_into('<4I', o, i * 128 + b * 32 + k * 16, R | (G & 0x3ff) << 22, G >> 10 | (B & 0xfffff) << 12, B >> 20 | G << 2 | (c & 0xff) << 24, c >> 8 & 0x3f)
                if k: tot = [tot[0] + R, tot[1] + G, tot[2] + B]
    # local contrast: 32 bit histogram words
    lce = struct.pack('<I', 2000) * 512
    return dict(lce=lce, ae=bytes(z), hist=struct.pack('<256I', *[min(0x1fffff, a) for a in hist]) + bytes(1024), awb=bytes(o), rgb=[a & M for a in tot], aes=[int(Y * 1000 * (i + 1)) for i in range(6)]), Y


# switches of ours that go beyond the vendor on purpose, set to the vendor's behaviour for the comparison (docs/BEYOND_VENDOR.md)
VENDOR_MODE = {'t41': {'t41_ae_speed_mode': 0}}
# light, colour temperature, night.  The first switch happens at a constant gain (bright, gain 1): a block that is reloaded
# with a wrong gain keeps the wrong values until the gain moves
PHASES = ((.3, 5000, 0), (.3, 5000, 1), (.3, 2800, 1), (1e-3, 2800, 1), (1e-3, 6500, 0))
LAG, STREAK = 3, 5      # ours may be up to 3 frames ahead or behind; 5 frames in a row outside of that is a wrong value


# TOP register bit -> registers of the block it bypasses; the stock dispatchers (0x1dc14, 0x1de00) skip a bypassed block, its
# registers have no effect on the picture then
BYPASS = {'t41': {9: (0xb000, 0xb100)}}


# state of a block that keeps the values it was given: (name, how to find it in the stock module, our symbol, index, bytes)
# 'bss+N' = pointer table at that offset of the stock .bss; the layout is the vendor's on both sides
STATE = {'t41': (('awb', 16004, 'awb_info', 1, 0xf54c),)}


def block_state(s, soc):
    k = s.k; out = {}
    for name, off, sym, i, n in STATE.get(soc, ()):
        if s.stock: base = next(b for x, b in k.e.secbase.items() if k.e.elf.get_section(x).name == '.bss') | KSEG0; p = k.r32(base + off)
        else: p = k.r32(k.e.symaddr[sym])
        out[name] = k.e.read(k.r32(p + 4 * i), n)
    return out


def visible(st, soc):
    top = st.get(ISP + 0x40, 0); off = [x for b, x in BYPASS.get(soc, {}).items() if top >> b & 1]
    return {r: v for r, v in st.items() if not any(ISP + a <= r < ISP + z for a, z in off)}


def wrong(a, b):
    """registers whose value in b is none of a's values around the same frame, STREAK frames in a row: {reg: (first frame, stock, ours)}"""
    out = {}; n = len(b)
    for r in sorted(set().union(*a, *b)):
        va = [x.get(r, 0) for x in a]; k = 0
        for f in range(n):
            k = 0 if b[f].get(r, 0) in va[max(0, f - LAG):f + LAG + 1] else k + 1
            if k == STREAK: out[r] = (f - STREAK + 1, va[f], b[f].get(r, 0)); break
    return out


def main():
    soc, sd, d, binf = sys.argv[1:5]; n = int(sys.argv[sys.argv.index('--frames') + 1]) if '--frames' in sys.argv else 12; t = time.time(); c = SOC[soc]
    V = Cam(soc, sd, binf, STOCK); O = Cam(soc, d, binf); f = swr = 0; hist = [[], []]; dn = 0; exps = []; mem = [[], []]
    for n_, v in VENDOR_MODE.get(soc, {}).items(): O.k.w32(O.k.e.symaddr[n_], v)
    for s in (V, O): s.start(); s.k.run_work()
    h = lambda v: hex(v) if isinstance(v, int) else 'dma%#x+%#x' % v[1:]
    for lux, ct, night in eval(os.environ['PHASES']) if os.environ.get('PHASES') else PHASES:
        if night != dn: dn = night; V.night(dn); O.night(dn)
        for i in range(n):
            for w, s in enumerate((V, O)):       # each side sees the brightness its own exposure makes: a closed loop
                it, g = expo(s); st, Y = scene(random.Random(7), c['w'], c['h'], lux, ct, it, g); s.k.swr = []; s.frame(f, st); hist[w].append(visible(s.state()[0], soc)); mem[w].append(block_state(s, soc))
            f += 1; swr += V.k.swr != O.k.swr; exps.append((expo(V), expo(O)))
        print('frame %d: light %g ct %d night %d: Y %.0f it %d gain %.2f; sensor writes differed in %d frames' % (f, lux, ct, night, Y, it, g, swr), flush=True)
    if '--save' in sys.argv: import pickle; pickle.dump(hist + [exps, mem], open(sys.argv[sys.argv.index('--save') + 1], 'wb'))
    for r, (f0, x, y) in wrong(*hist).items(): print('    %05x from frame %d: stock %s ours %s' % (r & 0xfffff, f0, h(x), h(y)))
    print('%.0f s' % (time.time() - t), V.k.fault, O.k.fault)


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
