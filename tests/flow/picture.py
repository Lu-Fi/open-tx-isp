#!/usr/bin/env python3
"""picture.py SOC STOCKDIR DIR BIN [--frames N] [--show]: the same picture through the stock module and through ours.

Both modules are loaded, started by the streamer calls and then get the same frames as hardware input only: statistics in
the DMA buffers the module gave to the ISP, status bits, the interrupt, the threads and work items it wakes.  No function
of a module is called by name, so a value that gets lost or is scaled wrongly on the way from the exposure control to a
block is visible, whoever hands it on.  After each frame every ISP register and every write to the sensor must equal the
stock module; what may differ is listed with its reason in picture_known.txt.
The brightness of a frame follows from the exposure the same module wrote to the sensor before, so both control loops are
closed."""
import math, random, zlib
from unicorn import UC_HOOK_MEM_WRITE
from restart import *
ISP = 0x13300000


class Cam(Streamer):
    # status word 0: frame done 0, AWB 3, AE zones 4, AE histogram 5, gamma 7, LCE 8, ADR 9, defog 10; word 1: LSC 36, frame done for the tuning node 50, BCSH 52, top 57, AE zones 2 61
    # not raised: TMO 17, and its statistics stay empty: both modules compute its curve with vector instructions the
    # emulator does not have (own oracle)
    ST = (1 << 0 | 1 << 3 | 1 << 4 | 1 << 5 | 1 << 7 | 1 << 8 | 1 << 9 | 1 << 10, 1 << 4 | 1 << 18 | 1 << 20 | 1 << 25 | 1 << 29, 0)

    def __init__(self, soc, d, binf, extra=None, ports=True): self.stock = extra is not None; super().__init__(soc, d, binf, extra); self.boot_ports(ports)
    PORTS = {'t41': (0x50024, 0x50304), 't40': (0x50024, 0x50304)}

    def boot_ports(self, on):
        self.fifo = []
        if self.soc == 't40':       # the FIFO of the finished pictures of output 0: state, luma address, chroma address (takes the entry out)
            k = self.k; k.poll.update({ISP + 0x1617c: lambda v: v & ~0xf01 | (0x100 if self.fifo else 1), ISP + 0x16174: lambda v: self.fifo[0] if self.fifo else v,
                                       ISP + 0x1618c: lambda v: self.fifo.pop(0) + self.c['w'] * self.c['h'] if self.fifo else v}); k.hook_polls()
        self.port = {p: [] for p in self.PORTS.get(self.soc, ()) if on}; self.burst = {}
        for p in self.port: self.k.e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, l: l.append(v & M), self.port[p], ISP + p, ISP + p + 3)
        # the control word in front of the port starts an upload with 0x101: only the last complete one counts
        for p in self.port: self.k.e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, l: l.clear() if v == 0x101 else None, self.port[p], ISP + p - 4, ISP + p - 1)

    def state(self):
        """a data port counts with the whole sequence written since the last frame, not with its last word"""
        r, w = super().state()
        for p, l in self.port.items():
            if l: self.burst[p] = (len(l) << 32 | zlib.crc32(struct.pack('<%dI' % len(l), *l))); l.clear()
        r.update((ISP + p, self.burst.get(p, 0)) for p in {**self.port, **self.burst})
        return r, w

    def rr(self, r): return struct.unpack('<I', self.k.e.uc.mem_read(ISP + r, 4))[0]
    def wr(self, r, v): self.k.e.uc.mem_write(ISP + r, struct.pack('<I', v & M))
    def dma(self, r, d):
        a = self.rr(r) & 0x1fffffff; x = next((x for x in self.k.quar if a < (x[0] & 0x1fffffff) + x[1] and a + len(d) > x[0] & 0x1fffffff), None)
        if x: self.k.bug('the ISP writes into freed memory: register %#x, %s block of %d bytes, given back by %s' % (r, x[2], x[1], x[3]))
        self.k.e.uc.mem_write(a, d)

    def poke(self, n, v):
        """a switch of the module, by its symbol"""
        y = self.k.e.elf.get_section_by_name('.symtab').get_symbol_by_name(n); self.k.e.write(self.k.e.symaddr[n], struct.pack('<I', v & M)[:y[0]['st_size'] if y else 4])

    NO_TIMEOUT = False

    def threads(self):
        """every kernel thread runs until it waits with nothing to do"""
        k = self.k
        for a, fn, data in list(k.threads):
            n0 = [0, 0]                                   # sleeps, checks.  Nothing else runs meanwhile, so a sleep means: no work left
            def stop(*_): n0[1] += 1; return int(n0[0] >= 2 or n0[1] > 400)
            def sleep(t=0, *_): n0[0] += 1; return t if self.NO_TIMEOUT else 0
            def wait(c, t=1, *_):
                n = k.r32(c)
                if n: k.w32(c, n - 1); return t or 1
                return sleep()
            self.slept = sleep
            if self.soc == 't23': k.trap('msleep', sleep)          # its fast start thread polls for the sensor
            k.trap('kthread_should_stop', stop); k.trap('schedule_timeout', sleep); k.trap('schedule', sleep)
            for x in ('wait_for_completion_timeout', 'wait_for_completion_interruptible_timeout'): k.trap(x, wait)
            k.call(fn, data)
            if n0[1] > 400: raise Stopped('thread %s never waits' % k.where(fn))

    def irq(self, n):
        h, th, dev = self.k.res['irq'][n]; r = self.k.call(h, n, dev, irqs=0)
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
        if self.soc in ('t23', 't31'):                                 # {count (0 = set), id, value, sensor}; T31 without the sensor
            r, _ = self.k.ioctl('isp-m0', *((0xc00c56c6, struct.pack('<3I', 0, 0x080000e1, on)) if self.soc == 't31' else (0xc01056c6, struct.pack('<4I', 0, 0x080000e1, on, 0))))
            if r: raise Stopped('day / night control returns %d' % r)
            self.k.run_work(); return
        u = self.k.user; r, _ = self.k.ioctl('isp-m0', 0xc0105435, struct.pack('<4I', 0, 0, 0x08000071, u + 0x100).ljust(0x100, b'\0') + struct.pack('<I', on))
        # stock 0x923c copies its condition before it waits, so it always reports a timeout (-145) after the switch
        if r and not (r == -145 and self.stock): raise Stopped('day / night control returns %d' % r)
        if not done[0]: tick(self.k.call)                     # ours does not sleep: the same interrupt after the call
        self.k.run_work(); self.threads()

    def start(self, *a):
        super().start(*a)
        if self.soc != 't40' or not self.port: return
        for c, w, h in (1, 1920, 1080), (2, 640, 2160):       # two more outputs: one smaller, one with a scaled width only
            n = 'framechan%d' % c; self.k.open(n); f = [1, w, h, 0, 4, 0, 0, 8, 0] + [0] * 9 + [1, w, h] + [0] * 7; size = w * (h + 15 & ~15) * 3 // 2
            self.io_(n, 0xc0705451, *f); self.io_(n, 0xc0145453, 2, 1, 2, 0, 0)
            for i in range(2):
                q = [0] * 17; q[0] = i; q[1] = 1; q[12] = 2; q[13] = 0x1000000 * c + 0x800000 * i; q[14] = size; self.io_(n, 0xc0445455, *q)
            self.io_(n, 0xc0045457, 1)
        self.k.run_work()

    def control(self, i, v, *data):
        """T40: {input, set, control, value or pointer to the data}"""
        r, _ = self.k.ioctl('isp-m0', 0xc0105435, struct.pack('<4I', 0, 0, i, self.k.user + 0x100 if data else v).ljust(0x100, b'\0') + struct.pack('<%dI' % len(data), *data))
        if r: raise Stopped('control %#x returns %d' % (i, r))
        self.k.run_work(); self.threads()

    # settings by hand, as the library sends them.  VALUE: control with one value; EXPO: words of the exposure block (read, changed, set)
    VALUE = dict(hue=0x08000081, bright=0x08000092, sharp=0x08000093, sat=0x08000094, contrast=0x08000095)
    EXPO = {n: i for i, n in enumerate('unit ae it_on again_on dgain_on isp_on it again dgain isp min_it_on min_again_on min_dgain_on min_isp_on max_it_on max_again_on max_dgain_on max_isp_on min_it min_again min_dgain min_isp max_it max_again max_dgain max_isp'.split())}
    RATIO = dict(sinter=0, temper=1, drc=2, dpc=3, defog=4)

    # exposure by hand, twice; gain limits in the dark and white balance by hand; picture controls and higher limits; coloured light without any white
    SETTINGS = ((.1, 5000, 0, 'it_on=1 it=300'), (.1, 5000, 0, 'it_on=1 it=40'), (1e-3, 5000, 0, 'it_on=0 max_again_on=1 max_again=1024 max_dgain_on=1 max_dgain=1024 max_isp_on=1 max_isp=1024 wb=1 red=400 blue=300'),
        (1e-3, 5000, 0, 'max_again=8192 max_isp=2048 red=200 blue=500 sat=60 bright=170 contrast=150 sharp=180 hue=100'), (.02, 0, 0, 'wb=0 sat=128 bright=128 contrast=128 sharp=128 hue=128 temper_on=1 temper=200 sinter_on=1 sinter=60'))

    # with the settings of the image (part shipped): bright, dark, warm at night, back.  Some control loops are ours there and take other steps,
    # so what counts is the value they reach
    SHIPPED = ((.01, 5000, 0), (.01, 2800, 1), (.05, 6500, 0))
    near = None

    def block(self, i, n, words=None):
        """read or set a block of n words behind a pointer"""
        u = self.k.user + 0x100; r, d = self.k.ioctl('isp-m0', 0xc0105467 if self.NO_TIMEOUT else 0xc0105435, struct.pack('<4I', 0, int(words is None), i, u).ljust(0x100, b'\0') + struct.pack('<%dI' % n, *(words or [0] * n)))
        if r: raise Stopped('%s: %s control %#x returns %d: %s' % ('stock' if self.stock else 'ours', 'read' if words is None else 'set', i, r, [x[1][:90] for x in self.k.log if x[0] == 'printk'][-3:]))
        return list(struct.unpack_from('<%dI' % n, d, 0x100))

    def setting(self, what):
        v = {a: int(b, 0) for a, b in (x.split('=') for x in what.split())}; part = lambda t: {t[a]: v.pop(a) for a in list(v) if a in t}
        for i, x in part(self.VALUE).items(): self.block(i, 1, [x])
        for i, n, t in ((0x08000023, 55, self.EXPO), (0x08000010, 24, dict(wb=0, red=1, blue=2)), (0x080000a4, 32, {**{'%s_on' % a: 2 * b for a, b in self.RATIO.items()}, **{a: 2 * b + 1 for a, b in self.RATIO.items()}})):
            new = part(t)
            if new: w = self.block(i, n); [w.__setitem__(a, b) for a, b in new.items()]; self.block(i, n, w)
        if v: raise Missing('settings %s' % v)
        self.k.run_work(); self.threads()

    def rate(self, fps): self.control(0x08000070, fps << 16 | 1)
    def flicker(self, hz): self.control(0x08000026, 0, int(hz > 0), hz or 50)          # anti-flicker {1 = fixed, mains frequency} or {0 = off}

    # interrupt number -> (status word, word that takes bits back)
    LINES = {39: [(a, a - 4) for a in (0x40028, 0x40038, 0x40068, 0x400a8, 0x400b8)], 38: [(a, a + 16) for a in (0x801e0, 0x801e4)]}

    def enabled(self, s): return self.rr(s - 8) if s & 15 == 8 else ~self.rr(s + 8) & M          # the cores have a word with the sources that are on, the VIC one with those that are off

    def storm(self):
        """every source of every interrupt line, one status word at a time, also those that are switched off: the handler takes all bits
        back or says it was not its own.  Else the line stays up and the CPU never leaves the handler (openimp #1123, #393)"""
        k = self.k; took = {}; clr = {c: s for l in self.LINES.values() for s, c in l}
        for c in clr:
            for b in (0, 0x80000000, 0xa0000000) if k.STRICT else (): k.e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, n, v, c: took.__setitem__(c, took.get(c, 0) | v & M), c, ISP + c | b, (ISP + c | b) + 3)
        for n in k.res['irq'] if k.STRICT else ():
            for s, c in self.LINES.get(n, []) + [(0, 0)]:
                on = self.enabled(s) if s else 0
                for bits in {on, ~on & M} - {0} if s else (0,):
                    h, th, dev = k.res['irq'][n]; took.clear(); s and self.wr(s, bits); r = k.call(h, n, dev, irqs=0); s and self.wr(s, 0); got = took.get(c, 0) & bits
                    if r and not got or bits == on and got != on: k.bug('interrupt storm: interrupt %d, status %#x = %#x (%s), taken back %#x, the handler returns %d' % (n, s, bits, 'on' if bits and bits == on else 'off', got, r))
                    if r == 2 and th: k.call(th, n, dev)
                    k.run_work(); self.threads()

    def after(self, step='stop'):
        """pictures after a restart, by day and then by night; once an interrupt from every source"""
        q = random.Random(7)
        for i in range(6):
            if i == 3: self.night(1)
            self.frame(i, self.scene(q, self.c['w'], self.c['h'], .05, 5000, *self.expo())[0]); self.done()
        if step == 'stop': self.storm()

    def done(self): pass
    def expo(self): return expo(self)
    def scene(self, *a): return scene(*a)

    WORDS = (0x40028, 0x400a8, 0x400b8)          # raw status of callback slots 0..31, 32..63, 64..; +0x40068 holds errors
    VIC = 0x13380000; VICIRQ = 38

    def frame(self, f, st):
        k = self.k; b = f & 3
        if self.soc == 't40': k.tick(8)
        # frame start: VIC status bit 4 (raw +0x1e0); the module sends the exposure of the last frame to the sensor
        k.e.uc.mem_write(self.VIC + 0x1e0, struct.pack('<I', 0x10)); self.irq(self.VICIRQ); k.e.uc.mem_write(self.VIC + 0x1e0, bytes(4)); k.run_work()
        self.wr(0x19050, b | b << 4); self.wr(0x18050, b); self.wr(0x60, self.rr(0x60) | 2)
        self.dma(0x1902c + 4 * b, st['ae']); self.dma(0x1903c + 4 * b, st['hist']); self.dma(0x1803c + 4 * b, st['awb'])
        self.dma(0x9514 + 4 * b, st['adr']); self.wr(0x9540, self.rr(0x9514 + 4 * b))
        for x in range(4): self.dma(0xc290 + 4 * x, st['lce'])
        for i, v in enumerate(st['rgb']): self.wr(0x180ac + 4 * i, v)
        for i, v in enumerate(st['aes']): self.wr(0x19060 + 4 * i, v)
        for a, v in zip(self.WORDS, self.ST): self.wr(a, v)
        if self.soc == 't40': self.fifo.append(0x4000000)
        self.irq(39)
        for a in self.WORDS: self.wr(a, 0)
        k.run_work(); self.threads(); k.run_work()


def cam(soc):
    if soc == 't31': from cam31 import Cam31; return Cam31
    if soc == 't21': from cam21 import Cam21; return Cam21
    if soc in ('t10', 't20'): from cam20 import Cam20; return Cam20
    if soc not in ('t32', 't33'): return Cam
    from cam32 import Cam32; return Cam32


def picture_cam(soc):
    if soc == 't23': from cam23 import Cam23; return Cam23          # restart.py drives our T23 module without a frame channel
    return cam(soc)


def expo(s):
    """integration time (lines) and gain in the sensor registers of a SmartSens chip"""
    g = lambda r: s.k.sreg.get(r, 0)
    it = ((g(0x3e00) & 15) << 16 | g(0x3e01) << 8 | g(0x3e02)) >> 4
    return max(1, it), {0: 1, 8: 2, 9: 4, 0xb: 8, 0xf: 16, 0x1f: 32}.get(g(0x3e09) & 31, 1) * (g(0x3e06) + 1) * (g(0x3e07) or 128) / 128


def adr_stat(q, w, h, y):
    """tone statistics: 24 tiles with a 20 step histogram of 18 bit counts, mean and maximum, then a 512 step histogram"""
    def hist(n, tot):
        v = [math.exp(-min(700, ((b - y * n) / (n * .2)) ** 2)) * q.uniform(.8, 1.2) for b in range(n)]; t = sum(v) or 1; return [int(tot * x / t) for x in v]
    o = bytearray(4096); area = max(5120, w * h // 4) // 24
    for z in range(24):
        n = 0
        for i, v in enumerate(hist(20, min(area, (1 << 18) - 1))): n |= v << 18 * i
        a = min(3800, int(4095 * y * (.7 + z / 40))); n |= a << 360 | min(4095, a + 200) << 372
        o[64 + z * 56:64 + z * 56 + 48] = (n & (1 << 384) - 1).to_bytes(48, 'little'); struct.pack_into('<2I', o, z * 56 + 56, area * a & 0x1fffffff, area * min(4095, a + 100) & 0x1fffffff)
    for i, v in enumerate(hist(512, min(area * 24, (1 << 21) - 1))):
        k = 0x548 + i // 3 * 8; struct.pack_into('<Q', o, k, struct.unpack_from('<Q', o, k)[0] | v << 21 * (i % 3))
    return bytes(o)


def scene(q, w, h, lux, ct, it, gain):
    """statistics of one frame: 15 x 15 zones with a fixed relief, illuminant ct"""
    Y = min(255.0, lux * it * gain); px = w * h // 4 // 225
    z = bytearray(4096); hist = [0] * 256; c1 = min(16383, px // 4)
    for i in range(225):
        l = min(255, max(0, Y * (.4 + 1.2 * (i * 37 % 225) / 225) * q.uniform(.95, 1.05))); s = int(c1 * l) & 0x3fffff
        v = s | s << 22 | s << 44 | c1 << 66 | c1 << 80 | s << 94; z[i * 16:i * 16 + 16] = (v & (1 << 128) - 1).to_bytes(16, 'little'); hist[int(l)] += c1 * 4
    def ill(c):
        if c <= 0: return 4.5, .3          # coloured light, far outside the white area
        x = (min(max(c, 2000), 9000) - 2000) / 7000; return 1.0 + 1.3 * x, 3.2 - 2.0 * x
    o = bytearray(32768); tot = [0, 0, 0]
    for i in range(225):
        # mixed light: the darker half of the zones has another colour, so the brightness weights decide the result
        l = Y * 4 * (.3 + 1.4 * q.random()); rg, bg = ill(ct if l > Y * 4 or not ct else ct + 3000 if ct < 5000 else ct - 2500)
        for b in range(4):
            n = 511 * 4
            for k in range(2):
                c = int(n * (.6 if k == 0 else 1)); G = min(0x3fffff, int(c * l * (.4 + .4 * b) / 4)); R = min(0x3fffff, int(G / rg)); B = min(0x3fffff, int(G / bg))
                struct.pack_into('<4I', o, i * 128 + b * 32 + k * 16, R | (G & 0x3ff) << 22, G >> 10 | (B & 0xfffff) << 12, B >> 20 | G << 2 | (c & 0xff) << 24, c >> 8 & 0x3f)
                if k: tot = [tot[0] + R, tot[1] + G, tot[2] + B]
    # local contrast: 32 bit histogram words
    lce = struct.pack('<I', 2000) * 512
    return dict(adr=adr_stat(q, w, h, Y / 255), lce=lce, ae=bytes(z), hist=struct.pack('<256I', *[min(0x1fffff, a) for a in hist]) + bytes(1024), awb=bytes(o), rgb=[a & M for a in tot], aes=[int(Y * 1000 * (i + 1)) for i in range(6)]), Y


# switches of ours that go beyond the vendor on purpose, set to the vendor's behaviour for the comparison (docs/BEYOND_VENDOR.md)
VENDOR_MODE = {'t21': {'ct_event_thresh': 0, 'awb_lux_hyst': 0, 'awb_ir_freeze': 0, 't21_ae_session_keep': 0}, 't31': {'ae_speed': 0}, 't41': {'t41_ae_speed_mode': 0, 't41_awb_dim': 0}, 't40': {}, 't32': {'t32_csc_bin_mode': 1}, 't20': {'t20_simple_awb': 0}, 't10': {'t20_simple_awb': 0}}
# light, colour temperature, night.  The first switch happens at a constant gain (bright, gain 1): a block that is reloaded
# with a wrong gain keeps the wrong values until the gain moves
PHASES = ((.1, 5000, 0), (.1, 5000, 1), (.1, 2800, 1), (1e-3, 2800, 1), (1e-3, 6500, 0))
# T23: smaller steps, so that no picture is black: then ours holds the white balance and stock goes to its start values (docs/BEYOND_VENDOR.md, openimp #1906)
SCENES = {'t23': ((.02, 5000, 0), (.02, 5000, 1), (.02, 2800, 1), (.004, 2800, 1), (.001, 6500, 0))}
SCENES['t31'] = SCENES['t21'] = SCENES['t23']
# Ours hands on the exposure that was just sent, stock the one that is effective: up to 3 frames earlier (docs/BEYOND_VENDOR.md,
# openimp #2156).  So a value of ours is right when stock has it in the same frame, one before or up to three later.
BEFORE, AFTER = 1, 3
# T40: ours hands a new gain to the blocks in the work of every third finished picture (frame_3a_interval), stock waits longer.  So
# while the gain moves ours has a value between two of stock: (before, after, how far beside the values between them)
# T31: the two exposures may stand one or two steps of the tables apart (TIE)
# T23: the filters of tone mapping and lens shading start one picture earlier than in stock
WINDOW = {'t40': (1, 7, 0), 't23': (1, 3, 0), 't31': (1, 3, 2)}
# T31: ours steps one picture earlier and both stop in the dead zone of the control, one step of the sensor gain (3 %) apart.
# T40: both exposure loops round differently (one line of the sensor, one step of its gain table).  A difference up to this part
# of the exposure is no finding and both sides then see the same brightness; a larger one is, and each sees its own
TIE = {'t40': .02, 't31': .04}
# frames before the comparison (number, light, colour temperature): the T40 AE starts at the exposure the sensor really has,
# stock at its own start value, 1.8 times as much (docs/BEYOND_VENDOR.md, openimp #2591)
# T32 / T33: both hold the values of the init for a different number of frames at the first start (stock 7, ours 1 or 2)
WARMUP = {'t32': (12, .1, 5000), 't33': (18, .1, 5000)}
# T40 / T23: dark, warm light, then the first scene, so that both loops of both sides come from the same side: (frames, light, colour temperature)
START = {'t40': ((14, 1e-6, 5000), (8, .1, 2800), (14, .1, 5000)), 't23': ((8, 1e-6, 5000), (20, .02, 2800), (26, .02, 5000))}
START['t31'] = START['t23']
STREAK = 3              # wrong for so many frames in a row after a change
END = 4                 # and none of the last frames of a scene may be wrong


# TOP register (+0x40) bit -> registers of the block it bypasses.  The stock dispatchers (0x1d8e8 gain, 0x1dc14 EV, 0x1de00
# colour temperature) skip a bypassed block; its registers have no effect on the picture then
BYPASS = {'t41': {1: ((0x3000, 0x3100), (0x50020, 0x50028)), 9: ((0xb000, 0xb100),), 19: ((0x1c000, 0x1c100),), 22: ((0xf000, 0xf300), (0x1e000, 0x1e200))}}      # LSC, CCM, CDNS, TMO
BYPASS['t23'] = {9: ((0x5000, 0x5100),), 13: ((0x70000, 0x79000),), 16: ((0x8000, 0x8100),)}         # CCM, CLM, BCSH (stock 0x1619c)
TOP = {'t23': 0xc}
BYPASS['t40'] = {0: ((0x2000, 0x2100),), 19: ((0x1c000, 0x1c100),)}      # BLC, CDNS (stock 0x1bc60)
# bits of a register without a function: a camera reads another value back than the stock module writes (openimp #2126)
UNUSED = {'t40': {0x40: 0x80000000, 0x48: 0x70000000}}
# state of a block that keeps the values it was given: name, pointer table in the stock .bss, our symbol, index, bytes
STATE = {'t41': (('awb', 16004, 'awb_info', 1, 0xf54c),)}
# with all of these TOP bits set the stock gain dispatcher (0x1dab4) does not hand the gain to the block: (block, word, bits)
STATE_OFF = {'t41': (('awb', 0xea9c, 0x44),)}


def block_state(s, soc):
    k = s.k; out = {}
    for name, off, sym, i, n in STATE.get(soc, ()):
        if s.stock: p = k.r32((next(b for x, b in k.e.secbase.items() if k.e.elf.get_section(x).name == '.bss') | KSEG0) + off)
        else: p = k.r32(k.e.symaddr[sym])
        d = bytearray(k.e.read(k.r32(p + 4 * i), n))
        for b, o, bits in STATE_OFF.get(soc, ()):
            if b == name and s.rr(0x40) & bits == bits: d[o:o + 4] = bytes(4)
        out[name] = bytes(d)
    return out


def visible(st, soc):
    top = st.get(ISP + TOP.get(soc, 0x40), 0); off = [x for b, xs in BYPASS.get(soc, {}).items() if top >> b & 1 for x in xs]
    for r, m in UNUSED.get(soc, {}).items(): st[ISP + r] = st.get(ISP + r, 0) & ~m
    return {r: v for r, v in st.items() if not any(ISP + a <= r < ISP + z for a, z in off)}


def between(v, l, d=0):
    """v lies between the values of l in every field, or up to d outside; the fields of a register have 6, 8, 10, 12 or 16 bits"""
    if not all(isinstance(x, int) for x in (v, *l)): return False
    for w in 6, 8, 10, 12, 16:
        f = [[x >> i & (1 << w) - 1 for i in range(0, 32, w)] for x in (v, *l)]
        if all(min(c[1:]) - d <= c[0] <= max(c[1:]) + d for c in zip(*f)): return True
    return False


def close(v, l, d):
    """every field (12 or 16 bits) of the register is at most d away from one value of l"""
    return isinstance(v, int) and any(isinstance(x, int) and any(all(abs((v >> i & (1 << w) - 1) - (x >> i & (1 << w) - 1)) <= d for i in range(0, 32, w)) for w in (12, 16)) for x in l)


def judge(a, b, n, before=BEFORE, after=AFTER, mid=None, near={}, right=None):
    # near = {register: how far each field may be away}
    """a, b = lists of {key: value} per frame, n = frames per scene.  -> {key: (kind, frame, stock, ours)}"""
    out = {}
    for r in sorted(set().union(*a, *b), key=str):
        va = [x.get(r, 0) for x in a]; vb = [x.get(r, 0) for x in b]
        if va == vb: continue
        d = mid and mid * (len(set(va)) > 1)          # a register that never moves has no step to be away
        for p in range(0, len(va), n):
            k = 0; last = p + n - after          # the frames behind it have no complete window
            for f in range(p, last):
                l = va[max(p - before, f - before, 0):f + after + 1]; k = 0 if vb[f] in l or mid is not None and between(vb[f], l, d) or right and right(r, a, b, f) or r in near and close(vb[f], l, near[r]) else k + 1
                if k and f == last - 1 and k >= min(END, n - after): out[r] = ('settled', f, va[f], vb[f])
                elif k == STREAK: out.setdefault(r, ('change', f - k + 1, va[f - k + 1], vb[f - k + 1]))
    return out


def roughly(r, a, b, f):
    """part shipped: every field of 8, 10, 12 or 16 bits within 4 % or 4 steps of stock"""
    v, w = b[f].get(r, 0), a[f].get(r, 0)
    if not isinstance(v, int) or not isinstance(w, int): return False
    def far(x, y, m): return min(x - y & m, y - x & m) > max(4, .04 * y)          # a field may have a sign
    return any(not any(far(v >> i & m, w >> i & m, m) for i in range(0, 32, n)) for n, m in ((n, (1 << n) - 1) for n in (8, 10, 12, 16)))


def words(a, b, name):
    """state blocks as {(name, offset): value} per frame, only the words that ever differ in the same frame"""
    n = len(a[0][name]) // 4; x = [struct.unpack('<%dI' % n, m[name][:4 * n]) for m in a]; y = [struct.unpack('<%dI' % n, m[name][:4 * n]) for m in b]
    ks = [j for j in range(n) if any(p[j] != q[j] for p, q in zip(x, y))]
    return [{(name, 4 * j): p[j] for j in ks} for p in x], [{(name, 4 * j): p[j] for j in ks} for p in y]


KNOWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'picture_known.txt')


def known(soc):          # rows with soc = t32:settings or t41:shipped only count for that part
    r = []
    for l in open(KNOWN):
        f = l.split(None, 3)
        if not f or f[0] != soc or f[1] == 'exposure': continue
        if f[1].startswith('state:'): nm, o = f[1][6:].split('+'); r.append(((nm, int(o, 16)), None, f[2], f[1]))
        else: x, y = (int(v, 16) - ISP * (len(v) > 7) for v in f[1].split('-')); r.append((x, y, f[2], f[1]))
    return r


def night_start(soc, C, sd, d, binf, ok):
    """T32, T33: the first start at night.  -> 1 when a register differs once the exposure is settled"""
    c = SOC[soc]; r = []; wn, lux, ct = WARMUP[soc]
    for s in (C(soc, sd, binf, STOCK), C(soc, d, binf)):
        for n_, v in VENDOR_MODE.get(soc, {}).items() if not s.stock else (): s.poke(n_, v)
        s.start(1); s.k.run_work()
        for i in range(wn): it, g = s.expo(); s.frame(i, s.scene(random.Random(7), c['w'], c['h'], lux, ct, it, g)[0]); s.done()
        r.append(visible(s.state()[0], soc))
    diff = [x for x in sorted({*r[0], *r[1]}) if r[0].get(x, 0) != r[1].get(x, 0) and not any(a[1] is not None and a[0] <= x - ISP <= a[1] for a in ok)]
    for x in diff[:20]: print('%s: RED %05x after a start at night: stock %s, ours %s' % (soc, x - ISP, r[0].get(x, 0), r[1].get(x, 0)))
    print('%s: start at night: %d registers, %d wrong' % (soc, len(r[0]), len(diff))); return int(bool(diff))


def ladder(O, C, soc, d, binf):
    """T40: with anti-flicker for 50 Hz the exposure is a multiple of 10 ms, when the streamer sets no frame rate (O, the module of
    the comparison) and when it sets one before the stream, which then reaches the sensor.  Ours only: stock is wrong after every
    set rate (docs/BEYOND_VENDOR.md).  -> 1 when it is not"""
    bad = 0; c = SOC[soc]; g = lambda r: s.k.sreg.get(r, 0); vts = lambda: g(0x320e) << 8 | g(0x320f); s = O; line = vts() * 15 / 100
    for fps in 0, 10:
        if fps:
            s = C(soc, d, binf); op = s.k.open
            def node(n): op(n); n == 'isp-m0' and s.rate(fps)
            s.k.open = node; s.start(); s.k.run_work()
        for i in range(12):
            if i == 1: s.flicker(50)
            it, gain = s.expo(); s.frame(i, s.scene(random.Random(7), c['w'], c['h'], .05, 5000, it, gain)[0])
        it = s.expo()[0] / 2; n = round(it / line); ok = n >= 1 and abs(it - n * line) <= n and (not fps or abs(vts() * fps / 100 - line) < 1)      # the sensor counts half lines
        bad |= not ok; print('%s: %santi-flicker 50 Hz, %s: %d lines, 10 ms = %.1f lines, %d lines in a frame' % (soc, '' if ok else 'RED ', '%d fps set before the stream' % fps if fps else 'no frame rate set', it, line, vts()))
    return bad


def main():
    soc, sd, d, binf = sys.argv[1:5]; arg = lambda k, dv: type(dv)(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else dv
    n = arg('--frames', 16); t = time.time(); C = picture_cam(soc); c = SOC[soc]; bad = 0
    if n < AFTER + 2 * END: print('%s: RED %d frames per scene are too few' % (soc, n)); return 1
    source = '--source' in sys.argv; ship = source or '--shipped' in sys.argv          # with our own switches, judged by the result (T10, T20: Cam20.near); source: with the other tuning file
    hand = '--settings' in sys.argv          # settings by hand, a part of its own except on T10, T20
    if source: C.TUNE = C.SOURCE_TUNE
    V = C(soc, sd, binf, STOCK); O = C(soc, d, binf); f = swr = dn = 0; hist = [[], []]; mem = [[], []]; exps = []
    for n_, v in VENDOR_MODE.get(soc, {}).items() if not ship else (): O.poke(n_, v)
    for x in filter(None, os.environ.get('POKE', '').split(',')): O.poke(x.split('=')[0], int(x.split('=')[1], 0))
    for s in (V, O): s.start(); s.k.run_work()
    h = lambda v: hex(v) if isinstance(v, int) else 'dma%#x+%#x' % v[1:]
    scenes = eval(os.environ['PHASES']) if os.environ.get('PHASES') else C.SOURCE if source else C.SHIPPED if ship else SCENES.get(soc, PHASES)[:1 if hand else None] + (C.SETTINGS if hand or soc in ('t10', 't20') else ())
    wn, lux, ct = WARMUP.get(soc, (0, 0, 0))
    start = [x[1:] for x in START.get(soc, ((wn, lux, ct),)) for _ in range(x[0])]; wn = len(start)
    for i, (l, t_) in enumerate(start):
        if soc == 't40' and i == 2: V.flicker(0); O.flicker(0)
        for s in (V, O): it, g = s.expo(); s.frame(i, s.scene(random.Random(7), c['w'], c['h'], l, t_, it, g)[0])
    if wn: print('%s: exposure after the first %d frames: stock %d x %.2f, ours %d x %.2f' % ((soc, wn) + V.expo() + O.expo()), flush=True)
    for lux, ct, night, *do in scenes:
        for what in do:          # user settings in front of the scene
            for s in (V, O): s.setting(what)
        if night != dn: dn = night; V.night(dn); O.night(dn)
        for i in range(n):
            if i == n // 2 and C.NO_TIMEOUT:          # T32, T33: the same tuning bin again (openimp #2704); in the last scene one with a wrong checksum (#2701)
                last = f >= n * (len(scenes) - 1)
                if last: print('%s: picture %d: a tuning bin with a wrong checksum; stock starts its white balance again here, ours keeps it (openimp #2701, #2755)' % (soc, f))
                if f < n or last: [s.night(1 - dn, True) if last else s.night(dn) for s in (V, O)]
            ex = [V.expo(), O.expo()]; ev = [a * b for a, b in ex]; near = abs(ev[1] / ev[0] - 1) <= TIE.get(soc, 0); ex[1] = ex[not near]
            for w, s in enumerate((V, O)):       # each side sees the brightness its own exposure makes: a closed loop
                it, g = ex[w]; st, Y = s.scene(random.Random(7), c['w'], c['h'], lux, ct, it, g); s.k.swr = []; s.frame(f, st); s.done(); hist[w].append(visible(s.state()[0], soc)); mem[w].append(block_state(s, soc))
            f += 1; swr += not near if soc in TIE else V.k.swr != O.k.swr; exps.append((V.expo(), O.expo()))
        print('%s: light %g, %d K, %s: brightness %.0f, exposure %d lines gain %.2f' % (soc, lux, ct, 'night' if night else 'day', Y, it, g), *do, flush=True)
    if '--save' in sys.argv: import pickle; pickle.dump(hist + [exps, mem], open(arg('--save', ''), 'wb'))
    # the picture must have moved, or equal means nothing
    moved = len({r for x in hist[0] for r in x if x[r] != hist[0][0].get(r)}); gains = len({e[0] for e in exps})
    if moved < (10 if source else 30 if ship or hand else 50 if soc == 't33' else 100) or gains < (3 if ship or hand else 10): print('%s: RED the scenes moved only %d stock registers and %d exposures' % (soc, moved, gains)); bad = 1
    free = sum(int(l.split()[2]) for l in open(KNOWN) if l.startswith((soc + ':settings' if hand else soc) + ' exposure '))      # frames that may differ
    if (swr > free or free and not swr) and not (ship and not C.near): print('%s: RED exposure sent to the sensor differs in %d of %d frames, listed %d' % (soc, swr, f, free)); bad = 1
    win = WINDOW.get(soc, (BEFORE, AFTER)); own = known(soc + ':settings') if hand else known(soc + ':shipped') if ship else known(soc); ok = own + known(soc) * (hand or ship); used = set(); new = []
    near = {ISP + r: (int(k[2][5:]), k) for k in ok if k[2][:5] == 'near:' for r in range(k[0], k[1] + 1, 4)}; exact = judge(*hist, n, *win); res = judge(*hist, n, *win, near={r: v[0] for r, v in near.items()}, right=(C.near or roughly) if ship else None)
    if ship and not C.near: res = {r: v for r, v in res.items() if v[0] == 'settled'}
    used |= {near[r][1] for r in exact if r in near and r not in res}
    for name in mem[0][0] if not ship else ():
        res.update({k: v for k, v in judge(*words(*mem, name), n, *win).items() if v[0] == 'settled'})
    for r, (kind, f0, x, y) in res.items():
        reg = r - ISP if isinstance(r, int) else r
        k = next((e for e in ok if (e[0] == reg if e[1] is None else isinstance(reg, int) and e[0] <= reg <= e[1])), None)
        if k: used.add(k)
        if not k or k[2][:5] == 'near:' or k[2] == 'change' and kind == 'settled': new.append((reg, kind, f0, x, y))
    for reg, kind, f0, x, y in new[:40]:
        print('%s: RED %s %s from frame %d (scene %d): stock %s, ours %s' % (soc, '%05x' % reg if isinstance(reg, int) else 'state %s+%#x' % reg, kind, f0, f0 // n + 1, h(x), h(y)))
    if len(new) > 40: print('%s: RED and %d more' % (soc, len(new) - 40))
    for k in own:
        if k not in used and not os.environ.get('PHASES'): print('%s: RED row of picture_known.txt not needed any more: %s' % (soc, k[3])); bad = 1
    if soc == 't40' and not ship and not hand: bad |= ladder(O, C, soc, d, binf)
    if C.NO_TIMEOUT and not ship and not hand: bad |= night_start(soc, C, sd, d, binf, ok)
    for s in (V, O):
        if s.k.fault: print('%s: RED %s' % (soc, s.k.fault)); bad = 1
    print('%s: %d frames, %d stock registers moved, %d values wrong, %d rows of the list used, %.0f s' % (soc, f, moved, len(new), len(used), time.time() - t))
    return int(bool(bad or new))


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
