"""cam31.py -- T31: the calls of the 1.x library (V4L2 numbers), and the kernel functions that arrive as a structure"""
from picture import *
import copy

SOC.update(t31=dict(io=T23, sensor='sc4336p', w=2560, h=1440, chip={0x3107: 0x9c, 0x3108: 0x42}, info=80))
FS = dict(fmt=0xc07056c3, getfmt=0x407056c4, req=0xc0145608, query=0xc0445609, qbuf=0xc044560f, dqbuf=0xc0445611, on=0x80045612, off=0x80045613, wait=0x400456bf, banks=0x800456c5)
NV12 = 0x3231564e


class Dev31(Dev):
    """the stock module calls the kernel through the table of get_driver_common_interfaces(); offsets: kernel header (offs.c)"""
    PRE = 'jz_driver_common_interfaces.'
    TABLE = 90           # so many functions at least

    def _models(self):
        super()._models(); T, o = self.trap, self.o; zero = lambda *_: 0
        drv = o['platform_device.dev']; self.seqs = {}
        T('platform_set_drvdata', lambda p, v, *_: self.drvdata.__setitem__(p + drv, v) or 0); T('platform_get_drvdata', lambda p, *_: self.drvdata.get(p + drv, 0))
        region, release = (self.e.hle[n] for n in ('__request_region', '__release_region'))
        def shift(h):           # (start, n, name) -> (parent, start, n, name)
            def f(e):
                a = [e.get_reg(x) for x in ARGS]
                for r, v in zip(ARGS, [0] + a[:3]): e.uc.reg_write(r, v)
                return h(e)
            return f
        self.e.hle['request_mem_region'] = shift(region); self.e.hle['release_mem_region'] = shift(release)
        for n in 'spin_lock_init raw_mutex_init init_waitqueue_head wake_up wake_up_all spin_unlock_irqrestore set_fs init_completion gpio_set_debounce jzgpio_ctrl_pull sock_release request_module nlmsg_new nlmsg_put'.split(): T(n, zero)
        T('spin_lock_irqsave', lambda l, f, *_: self.w32(f, 0) or 0); T('init_completion', lambda c, *_: self.w32(c, 0) or 0); T('get_fs', lambda *_: 0x7fffffff)
        T('i2c_get_clientdata', lambda c, *_: self.drvdata.get(c + o['i2c_client.dev'], 0)); T('i2c_set_clientdata', lambda c, v, *_: self.drvdata.__setitem__(c + o['i2c_client.dev'], v) or 0)
        def wait_ev(q, f, d, *_): return 0 if self.nested(f, d) else -512          # nobody else runs here: a signal ends the sleep
        T('wait_event_interruptible', wait_ev)
        def run(fn, data, *_): a = self.raw(4096); self.threads.append([a, fn, data]); self.take('kthread', a, fn); return a
        T('kthread_run', run); T('kmalloc', lambda n, *_: self.alloc(n))
        T('getrawmonotonic', self.ts); T('get_init_net', lambda *_: self.e._stub('init_net')); T('get_isp_priv_mem', lambda p, n, *_: self.w32(p, 0) or self.w32(n, 0) or 0)
        def user(d, q, n, *_):           # -> bytes not copied
            try: self.e.write(d, self.e.read(q, n)) if n else None; return 0
            except Exception: return n
        for n in 'copy_to_user copy_from_user _copy_to_user _copy_from_user __copy_from_user __copy_to_user'.split(): T(n, user)
        self.e.hle['__copy_user'] = lambda e: (e.uc.reg_write(ARGS[2], user(*[e.get_reg(x) for x in ARGS[:3]])), (e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1)))[1]
        def nl(*_): a = self.raw(1024); self.take('netlink socket', a); return a
        T('netlink_kernel_create', nl); T('sock_release', lambda *_: self.res['netlink socket'].clear() or 0)
        fops = {}; self.cnode = {}          # the tuning node of ours is a char device, of stock a misc device
        T('cdev_init', lambda c, f, *_: fops.__setitem__(c, f) or 0); add = lambda c, v, *_: (self.take('cdev', c), self.cnode.__setitem__(v, (fops[c], c)), 0)[2]; T('cdev_add', add)
        def create(c, p, v, d): n = self.fmt(self.stk(1)[0], self.stk(8, 20)); self.twice('class device', n, self.res['class device'].values()); self.take('class device', (c, v), n); self.cnode[n] = self.cnode.get(v, (0, 0)); return self.raw(1024)
        T('device_create', create)
        T('vfs_write', lambda f, b, n, p: n); T('vfs_llseek', self.seek)
        T('seq_printf', lambda m, f, a, b: self.seqs.setdefault(m, []).append(self.fmt(f, [a, b] + self.stk(24))) or 0)
        T('single_open_size', lambda f, show, d, n: self.single.__setitem__(f, (show, d)) or 0); T('single_open', lambda f, show, d, *_: self.single.__setitem__(f, (show, d)) or 0)
        T('single_release', lambda i, f, *_: self.single.pop(f, 0) and 0); T('seq_read', zero); T('seq_lseek', zero); self.single = {}

    def node(self, name): return self.cnode[name] if self.cnode.get(name, (0,))[0] else super().node(name)

    def ts(self, p, *_): self.clock += 1000; self.e.write(p, struct.pack('<2I', self.clock // 10**9, self.clock % 10**9)); return 0

    def seek(self, f, hi, lo, hi2):          # loff_t in a2:a3, whence on the stack
        h = self.res['open file'].get(f)
        if h is None: return -9
        h[1] = {0: 0, 1: h[1], 2: len(h[0])}[self.stk(1)[0]] + s32(lo); self.e.uc.reg_write(UC_MIPS_REG_V1, 0); return h[1]

    # ---- one state, many calls ----
    PY = 'ptr freed quar res who pending threads clock seq fault bound clkname clkref rates clk_on pde drvdata fd seqs single cnode sreg swr nchr i2cdrv client'.split()
    IO = ((0x10000000, 0x80000), (ISPPHYS, ISPSZ))

    def snap(self):
        r = lambda a, n: (a, bytes(self.e.uc.mem_read(a, n)))
        return [r(b, len(d)) for b, d in self.img] + [r(ARENA & 0x1fffffff, self.ptr - ARENA)] + [r(*x) for x in self.IO], {n: copy.deepcopy(getattr(self, n)) for n in self.PY if hasattr(self, n)}

    def restore(self, s):
        m = self.e.uc.mem_write; m(ARENA & 0x1fffffff, bytes(max(0, self.ptr - ARENA)))
        for a, d in s[0]: m(a, d)
        for n, v in s[1].items(): setattr(self, n, copy.deepcopy(v))
        self.unknown.clear(); self.log = []; self.guard()

    def outcome(self, f, *a):
        """a call that may sleep (a signal ends the sleep) or fail -> value, or the text of an oops"""
        flags = self.e.gp + 8; self.w32(flags, 0); wake = lambda *_: self.w32(flags, 2) or 0
        for n in ('schedule', 'schedule_timeout'): self.trap(n, wake)
        try: r = f(*a)
        except Stopped as x: r = 'OOPS ' + str(x)[:300]
        self.w32(flags, 0)
        if self.fault: r = 'OOPS ' + self.fault[:300]; self.fault = None
        return r

    def reset(self):
        super().reset(); self.seqs = {}; self.single = {}; n = 0
        for k, off in self.o.items():
            if not k.startswith(self.PRE): continue
            m = k[len(self.PRE):].removeprefix('priv_'); n += 1
            self.w32(self.common + off, self.e._stub('printk') if m[:5] == 'flags' else self.e._stub(m))
            if m[:5] != 'flags' and m not in self.e.hle: self.trap(m, self._nomodel(m))
        if n < self.TABLE: raise Missing('the function table of the kernel (txx-funcs.h) in %s' % self.name)

    def read_proc(self, name):
        """cat of a proc file: open, show, release.  -> text"""
        a, v = next((a, v) for a, v in self.res['proc node'].items() if v[0] == name); f = self.raw(512); ino = self.raw(1024); self.pde[ino] = v[3]; fo = v[2]
        r = s32(self.call(self.r32(fo + self.o['file_operations.open']), ino, f))
        if r: return 'open returns %d' % r
        if f not in self.single: return ''
        show, d = self.single[f]; m = self.raw(256); self.w32(m + self.o.get('seq_file.private', 0), d); self.call(show, m, d)
        t = ''.join(self.seqs.pop(m, [])); self.call(self.r32(fo + self.o['file_operations.release']), ino, f); return t


class Cam31(Cam):
    DEV = Dev31
    PORTS = {}
    BUFS = 3
    SELECT, NONE = (0, 0), (-1 & M, 0)            # argument of the input selection: first sensor, no sensor

    def __init__(self, soc, d, binf, extra=None, ports=True):
        self.stock = extra is not None; c = self.c = SOC[soc]; self.soc = soc; self.io = c['io']
        if not os.path.isfile(binf): raise Missing('tuning bin %s' % binf)
        self.k = self.DEV(d + '/all.o', offsets(d + '/offs.txt'), dict(chip=c['chip'], regbytes=c.get('regbytes', 2)), name=soc, files={'%s-%s.bin' % (c['sensor'], soc): open(binf, 'rb').read(), 'cmdline': b'mem=64M@0x0 rmem=64M@0x4000000\n'}, extra=extra, strict=strict(extra))
        self.k.boot(); self.boot_ports(ports)

    def info(self):
        n = self.c['sensor'].encode(); return struct.pack('<32sI20sIIHHI', n, 1, n, self.c.get('addr', 0x30), 0, 0, 0, 0).ljust(self.c['info'], b'\0')

    def sensor(self):
        """the sensor is registered and selected, the library hands over the buffer for the temporal denoise"""
        k, io = self.k, self.io; k.open('tx-isp')
        self.io_('tx-isp', io['reg'], raw=self.info())
        self.io_('tx-isp', io['inp'], *self.SELECT); n = struct.unpack('<2I', self.io_('tx-isp', 0x800856d5, 0, 0)[1])[1]
        if n: self.io_('tx-isp', 0x800856d4, 0x6000000, n)

    def fmt(self, w, h, tp=1):
        f = [0] * 28; f[0:4] = tp, w, h, NV12; f[6] = w * h * 3 // 2; f[7] = 8; f[19:21] = w, h; return f

    def chan(self, n=0, w=0, h=0):
        k = self.k; w, h = w or self.c['w'], h or self.c['h']; d = 'framechan%d' % n; k.open(d); f = self.fmt(w, h)
        self.io_(d, self.FS['fmt'], *f); self.io_(d, self.FS['req'], self.BUFS, 1, 2, 0, 0); self.io_(d, self.FS['banks'], self.BUFS)
        for i in range(self.BUFS): self.io_(d, self.FS['qbuf'], *self.buf(i, n))
        self.io_(d, self.FS['on'], 1)

    def buf(self, i, n=0):
        w, h = self.c['w'], self.c['h']; z = w * (h + 15 & ~15) * 3 // 2
        q = [0] * 17; q[0] = i; q[1] = 1; q[12] = 2; q[13] = 0x4000000 + (4 * n + i) * 0x600000; q[14] = z; return q

    def start(self, night=0):
        k, io = self.k, self.io; k.swr = []; self.sensor(); k.open('isp-m0')
        for x in ('on', 'link', 'lon'): self.io_('tx-isp', io[x], 0, 0)
        self.chan(); k.run_work(); self.threads()

    def stop(self):
        k, io = self.k, self.io; self.io_('framechan0', self.FS['off'], 1); k.close('framechan0')
        for x in ('loff', 'unlink', 'off'): self.io_('tx-isp', io[x], 0, 0)
        k.close('isp-m0'); self.release(); k.close('tx-isp'); k.run_work()

    def release(self):
        self.io_('tx-isp', self.io['inp'], *self.NONE)
        self.io_('tx-isp', self.io['rel'], raw=self.info())

    # ---- hardware: frame addresses, statistics, interrupts ----
    # scaler channel n at 0x9900 + 0x100 * n: +0x6c takes the address of a free buffer, +0x74 gives the address of a finished
    # one, +0x7c bit 0: no finished frame left (the interrupt handler reads until then)
    STATUS, VIC, IRQ = 0xb4, 0x133e0000, 37
    LINES = {37: [(0xb4, 0xb8)], 38: [(0xe01e0, 0xe01f0), (0xe01e4, 0xe01f4)]}
    def enabled(self, s): return self.rr(0xb0) if s == 0xb4 else super().enabled(s)
    FIFO = 0x996c, 0x9974, 0x997c

    def boot_ports(self, on):
        super().boot_ports(on); self.free = [[], [], []]; self.ready = [[], [], []]; k = self.k; uc = k.e.uc; free, done, empty = self.FIFO
        for n in range(3):
            uc.hook_add(UC_HOOK_MEM_WRITE, lambda u, acc, a, z, v, n: self.free[n].append(v & M), n, ISP + free + 0x100 * n, ISP + free + 3 + 0x100 * n)
            k.poll[ISP + empty + 0x100 * n] = lambda v, n=n: v & ~1 | (not self.ready[n])
            k.poll[ISP + done + 0x100 * n] = lambda v, n=n: self.ready[n].pop(0) if self.ready[n] else v
        k.hook_polls()

    # interrupt numbers of the ISP with statistics or a frame: 0 frame of channel 0, 12 frame start, 13 a frame through the scaler, 18 tone mapping, 20 defog, 26 / 27 AE, 30 white balance, 31 AF
    ST = 1 << 0 | 1 << 12 | 1 << 13 | 1 << 18 | 1 << 20 | 1 << 26 | 1 << 27 | 1 << 30

    def tick(self, bits=1):
        """an interrupt without statistics"""
        self.wr(self.STATUS, bits); self.irq(self.IRQ); self.wr(self.STATUS, 0); self.k.run_work(); self.threads()

    def frame(self, f, st):
        k = self.k; b = f & 3
        k.e.uc.mem_write(self.VIC + 0x1e0, struct.pack('<I', 1)); self.irq(38); k.e.uc.mem_write(self.VIC + 0x1e0, bytes(4)); k.run_work()
        for r, d in ((0xa02c + 4 * b, 'ae'), (0xb03c + 4 * b, 'awb'), (0x4494 + 4 * b, 'adr'), (0x5b84 + 4 * b, 'dfg')): self.dma(r, st[d])
        k.e.uc.mem_write((self.rr(0xa02c) & 0x1fffffff) + 0x4000 + b * 0x800, st['hist'])
        for r, v in ((0xa050, b | b << 4), (0xa850, b | b << 4), (0xb050, b), (0x44b0, self.rr(0x4494 + 4 * b)), (0x5ba4, self.rr(0x5b84 + 4 * b))): self.wr(r, v)
        if self.free[0]: self.ready[0].append(self.free[0].pop(0))
        self.wr(self.STATUS, self.ST); self.irq(self.IRQ); self.wr(self.STATUS, 0); k.run_work(); self.threads(); k.run_work()

    def mode(self, on): return 0xc00c56c6, struct.pack('<3I', 0, 0x080000e1, on)

    def night(self, on):
        r, _ = self.k.ioctl('isp-m0', *self.mode(on))
        if r: raise Stopped('day / night control returns %d' % r)
        self.k.run_work(); self.tick(1 << 12); self.tick(1)          # applied by the next frame

    # the library sends one value, or a pointer to the exposure {by hand, unit, lines} and the white balance {by hand, red, blue}
    VALUE = dict(bright=0x980900, contrast=0x980901, sat=0x980902, sharp=0x98091b, comp=0x8000023, max_again=0x8000028, max_dgain=0x8000029, temper=0x8000085, sinter=0x8000086, drc=0x80000a2)

    SETTINGS = ((.02, 5000, 0, 'it=1,0,300'), (.02, 5000, 0, 'it=1,0,40'), (1e-3, 5000, 0, 'it=0,0,0 max_again=0 max_dgain=0 wb=1,400,300'),
        (1e-3, 5000, 0, 'max_again=160 max_dgain=32 comp=180 wb=1,200,500 sat=60 bright=170 contrast=150 sharp=180'), (.02, 0, 0, 'wb=0,0,0 sat=128 comp=128 bright=128 contrast=128 sharp=128 temper=200 sinter=60'))

    SHIPPED = ((.004, 5000, 0), (.004, 2800, 1), (.02, 5000, 0))          # 60 pictures each: the exposure of stock needs that long

    def setting(self, what):
        for n, v in (x.split('=') for x in what.split()):
            i, d = {'it': (0x8000025, '<2IH'), 'wb': (0x8000004, '<I2H')}.get(n, (self.VALUE.get(n), None)); v = [int(x, 0) for x in v.split(',')]
            if not i: raise Missing('setting ' + n)
            cmd, a = self.mode(0); a = bytearray(a); struct.pack_into('<2I', a, 4, i, self.k.user + 0x100 if d else v[0]); r, _ = self.k.ioctl('isp-m0', cmd, bytes(a).ljust(0x100, b'\0') + (struct.pack(d, *v) if d else b''))
            if r: raise Stopped('setting %s returns %d' % (n, r))
        self.k.run_work(); self.threads()

    def scene(self, *a): return scene31(*a)


def scene31(q, w, h, lux, ct, it, gain):
    """statistics of one frame: 15 x 15 zones with a fixed relief, colour temperature ct"""
    Y = min(255.0, lux * it * gain); px = w * h // 4 // 225; x = (min(max(ct, 2000), 9000) - 2000) / 7000; r0, b0 = (.92 - .5 * x, .32 + .5 * x) if ct else (.2, 2.5)          # no light: coloured, far outside the white area
    lim = lambda v, m: max(0, min(m, int(v))); ae = bytearray(4096); awb = bytearray(4096); hist = [0] * 512; zl = []
    for i in range(225):
        l = lim(Y * (.35 + 1.3 * (i * 37 % 225) / 225) * q.uniform(.96, 1.04), 255); zl.append(l); g = px * l
        R, G, B = (lim(v, 0x1fffff) for v in (g * r0 * q.uniform(.97, 1.03), g, g * b0 * q.uniform(.97, 1.03))); dk = px * (l < 4); br = px * (l > 250); hist[l] += px * 4
        ae[i * 16:i * 16 + 16] = (R | G << 21 | B << 42 | min(dk, 8191) << 63 | min(br, 8191) << 76 | (G // 2) << 89).to_bytes(16, 'little')
        awb[i * 16:i * 16 + 16] = (R | G << 21 | B << 42 | (G // 4) << 63 | min(px - dk - br, 8191) << 84).to_bytes(16, 'little')
    adr = bytearray(4096); dfg = bytearray(4096); hh = [0] * 513
    for i in range(48):
        l = zl[(i // 8 * 30 + i % 8 * 15 // 8) % 225]; p = w * h // 48; n = [p // 20] * 5; n[min(4, l // 52)] += p // 2; n = [min(65535, v) for v in n]
        struct.pack_into('<I6H', adr, i * 16, min(0xfffffff, l * p // 4), n[4], 0, *n[:4])
    for l in zl: hh[min(511, l * 2)] += px * 4
    for i in range(0, 512, 3): struct.pack_into('<Q', adr, 0x308 + i // 3 * 8, sum(min(0x1fffff, v) << 21 * j for j, v in enumerate(hh[i:i + 3])))
    for i in range(180):
        l = zl[i * 225 // 180]; p = w * h // 720; B, G, R = (lim(l * p * k, 0xffffff) for k in (b0, 1, r0)); n = [0, 0, 0]; n[min(2, l // 86)] = min(65535, p)
        struct.pack_into('<4I', dfg, 8 + i * 16, B | (G & 255) << 24, G >> 8 | (R & 0xfff) << 16, n[0] | n[1] << 16, n[2] | R >> 12 << 16)
    return dict(ae=bytes(ae), awb=bytes(awb), hist=struct.pack('<512I', *(min(0x1fffff, v) for v in hist)), adr=bytes(adr), dfg=bytes(dfg)), Y


def _more(s):
    """calls of /dev/tx-isp and the tuning node that only this library has"""
    P = lambda *w: struct.pack('<%dI' % len(w), *w); t = lambda n, c, *w: (n, 'tx-isp', c, P(*w)); m = lambda n, i, d, v: (n, 'isp-m0', 0xc00c56c6, P(d, i, v))
    r = [t('denoise buffer size', 0x800856d5, 0, 0), t('denoise buffer', 0x800856d4, 0x6000000, 0x800000), t('denoise buffer too small', 0x800856d4, 0x6000000, 64), t('WDR buffer size', 0x800856d7, 0, 0), t('WDR buffer', 0x800856d6, 0x7000000, 0x800000),
         t('WDR on', 0x800456d8, 0), t('WDR off', 0x800456d9, 0), t('AE library off', 0x800456de, 0), t('AWB library off', 0xc00456e4, 0), ('read sensor register', 'tx-isp', 0xc0385650, bytes(56)), t('frame drop', 0xc00456e7, 0), t('GPIO state', 0xc00456e9, 0)]
    r += [m('set ' + n, i, 0, v) for n, i, v in (('night', 0x80000e1, 1), ('day', 0x80000e1, 0), ('brightness', 0x980900, 200), ('contrast', 0x980901, 200), ('saturation', 0x980902, 200), ('sharpness', 0x98091b, 200), ('fps', 0x80000e0, 15 << 16 | 1), ('flip', 0x980915, 1), ('anti flicker', 0x980918, 1), ('unknown', 0x8ffffff, 1))]
    return r + [m('get ' + n, i, 1, 0) for n, i in (('mode', 0x80000e1), ('brightness', 0x980900), ('fps', 0x80000e0), ('AE luma', 0x8000033), ('total gain', 0x8000027), ('unknown', 0x8ffffff))]


Cam31.more_calls = _more; Cam31.FS = FS
Cam31.ACK = staticmethod(lambda a: a in (ISP + 0xb8, 0x133e01f0, 0x133e01f4, *(ISP + 0x997c + 0x100 * n for n in range(3))))           # acknowledge words and the state of the model's FIFO, no setting
