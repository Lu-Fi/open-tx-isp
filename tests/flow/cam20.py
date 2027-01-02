"""cam20.py -- T10 / T20: the ISP is a V4L2 / media device.  The V4L2 core, the media controller, videobuf2 and the platform devices
are the kernel's own object files (kernel.o of the kit, linked behind the module); here is only what lies below them: devices,
char devices, the platform bus, semaphores."""
from cam31 import *
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE

for _s, _n, _w, _h, _a, _c in (('t20', 'jxf23', 1920, 1080, 0x40, {0x0a: 0x0f, 0x0b: 0x23}), ('t10', 'jxh42', 1280, 720, 0x30, {0x0a: 0xa0, 0x0b: 0x42})):
    SOC[_s] = dict(io=T23, sensor=_n, w=_w, h=_h, chip=_c, addr=_a, regbytes=1, info=80)
ALIAS = {'tx-isp': 'v4l-subdev0', 'isp-m0': 'video0', 'framechan0': 'video1', 'framechan1': 'video2', 'framechan2': 'video3'}       # names of the other chips
BLOCKS = ('csi', 'vic', 'core')
ISPMEM = (0x07000000, 0xb00000)               # memory of the noise filter, kernel command line ispmem=11M@...
ETIME = -62
DMASTAT = (0x13380b24, 0x13380ba4, 0x13380c24, 0x13380ca4)


class V4l2:
    """what the kernel objects need from the rest of the kernel"""
    def _models(self):
        super()._models(); T, o = self.trap, self.o; self.refs = {}; self.sleeper = lambda: None
        for n in 'bus_register bus_unregister __class_register class_unregister device_create_file device_remove_file debugfs_create_u32 debugfs_remove fput sg_free_table up_read seq_lseek seq_read'.split(): T(n, lambda *_: 0)
        for n in 'dma_buf_export_named dma_buf_get dma_buf_fd find_vma follow_pfn dma_common_get_sgtable i2c_new_probed_device'.split(): T(n, lambda *_: -22 if n[:4] == 'dma_' else 0)
        T('dev_set_name', lambda d, f, a, b: self.w32(d + o['device.kobj.name'], self.text(self.fmt(f, [a, b] + self.stk(8)))) or 0)
        T('cdev_alloc', lambda *_: self.alloc(256)); T('cdev_init', lambda c, f, *_: self.w32(c + o['cdev.ops'], f) or 0)
        T('cdev_add', lambda c, v, *_: (self.take('cdev', c), self.byno.__setitem__(v, c), 0)[2])

        def cdel(c, *_):
            self.give('cdev', c); self.byno = {v: x for v, x in self.byno.items() if x != c}
            return self.free('kmalloc', c) if c in self.res['kmalloc'] else 0
        T('cdev_del', cdel)

        def dreg(d, *_):
            n = self.cstr(self.r32(d + o['device.kobj.name'])); r = self.twice('device', n, self.res['device'].values())
            if r: return r
            self.refs[d] = 1; self.take('device', d, n); v = self.r32(d + o['device.devt'])
            self.cnode[n] = (self.r32(self.byno[v] + o['cdev.ops']), v); return 0
        T('device_register', dreg); T('get_device', lambda d, *_: (self.refs.__setitem__(d, self.refs[d] + 1) if d in self.refs else None, d)[1])

        def put(d, *_):
            if d not in self.refs: return 0
            self.refs[d] -= 1
            if self.refs[d]: return 0
            del self.refs[d]; c = self.r32(d + o['device.class']); f = self.r32(d + o['device.release']) or c and self.r32(c + o['class.dev_release'])
            return ('jump', f, d) if f else 0
        T('put_device', put)

        def dunreg(d, *_):
            self.cnode.pop(self.res['device'].get(d), 0); self.give('device', d); return put(d)
        T('device_unregister', dunreg)

        def each(bus, start, data, f):
            for p in self.pdevs:
                r = s32(self.nested(f, p + o['platform_device.dev'], data))
                if r: return r
            return 0
        T('bus_for_each_dev', each)

        def down(s, *_):
            a = s + o['semaphore.count']; n = self.r32(a)
            if n: self.w32(a, n - 1); return 0
            self.sleeper(); return ETIME
        T('down_timeout', down); T('up', lambda s, *_: self.w32(s + o['semaphore.count'], self.r32(s + o['semaphore.count']) + 1) or 0)
        T('down_trylock', lambda s, *_: int(down(s) != 0))

        def krealloc(p, n, *_):
            a = self.alloc(n)
            if p: self.e.write(a, self.e.read(p, min(n, self.res['kmalloc'][p]))); self.free('kmalloc', p)
            return a
        T('krealloc', krealloc); T('kstrtou16', lambda p, b, q, *_: self.e.write(q, struct.pack('<H', int(self.cstr(p), b or 0) & 65535)) or 0)
        T('hex_to_bin', lambda c, *_: int(chr(c & 255), 16) if chr(c & 255) in '0123456789abcdefABCDEF' else -1)
        late = lambda ns: lambda t, *_: setattr(self, 'clock', self.clock + t * ns) or 0          # waiting takes time
        T('msleep', late(1000000)); T('usleep_range', late(1000)); T('__udelay', late(1000))
        for n in ('kthread_create_on_node',): T(n, lambda f, d, *_: self.thr(f, d))

    def thr(self, fn, data): a = self.raw(4096); self.threads.append([a, fn, data]); self.take('kthread', a, fn); return a
    def text(self, t): a = self.raw(len(t) + 1, 4); self.put(a, t); return a

    def load(self):
        """the kernel boots (V4L2, media controller, board devices), then the module comes"""
        for k, v in dict(bound={}, clkname={}, clkref=collections.Counter(), rates={}, clk_on={}, pde={}, drvdata={}, refs={}, byno={}, cnode={}, pdevs=[], seqs={}, single={}).items(): setattr(self, k, v)
        for f in ('media_devnode_init', 'videodev_init'):
            if self.call(f): raise Stopped(f + ' fails')
        for b in BLOCKS: self.pdevs.append(self.e.symaddr['tx_isp_%s_platform_device' % b])
        p = self.e.symaddr['tx_isp_platform_device']; self.pdevs.append(p)
        for n, v in zip(('ispmem_base', 'ispmem_size'), ISPMEM): self.w32(self.e.symaddr[n], v)
        for d in self.pdevs: self.w32(d + self.o['platform_device.dev'] + self.o['device.kobj.name'], self.r32(d + self.o['platform_device.name']))
        self.res.clear(); self.res['platform device'][p] = 'tx-isp'; r = s32(self.call('init_module')); self.res['platform device'].pop(p, 0); return r

    # the board keeps its device: it is no property of the module
    def left(self): return {k: v for k, v in super().left().items() if k != 'platform device'}

    def unload(self): self.res['platform device'][self.pdevs[-1]] = 'tx-isp'; return super().unload()


class Load20(V4l2, Session):
    """the module that ships, without a sensor (load.py)"""
    cnode = {}
    def __init__(self, path, offs, name): Session.__init__(self, path, offs, {}, name=name)
    def _models(self):
        super()._models(); self.single = {}
        for n in ('single_open', 'single_open_size', 'single_release', 'seq_printf'): self.trap(n, lambda *_: 0)


class Dev20(V4l2, Dev31):
    TABLE = False
    PY = Dev31.PY + 'refs byno pdevs bank busy'.split()

    def hwmodel(self):
        # core +0x134 bits 0..2: the state the ISP has reached, +0x130: the one it was asked for
        # +0xb24, +0xba4 (full picture), +0xc24, +0xca4 (first scaler): bank in use 8..10, bank before 11..13, busy 16
        self.bank = self.busy = 0; return {0x13380134: lambda v: v & ~7 | struct.unpack('<I', self.e.uc.mem_read(0x13380130, 4))[0] & 7, **{r: lambda v: self.bank | self.writing() << 16 for r in DMASTAT}}

    def writing(self):          # the writer still has to finish its picture for the next self.busy reads
        self.busy -= self.busy > 0; return int(self.busy > 0)

    def node(self, name):
        f, v = self.cnode.get(ALIAS.get(name, name)) or (0, 0)
        if not f: raise Stopped('no device node ' + name)
        return f, v

    def open(self, name):
        fo, v = self.node(name); o = self.o; f = self.raw(512); ino = self.raw(1024); self.w32(f + o['file.f_inode'], ino); self.w32(f + o['file.f_flags'], 0x80 | 2)       # O_NONBLOCK
        self.w32(ino + o['inode.i_rdev'], v); self.w32(ino + o['inode.i_cdev'], self.byno[v]); self.w32(f + o['file.f_op'], fo); d = self.raw(512); q = self.raw(32); self.put(q, ALIAS.get(name, name))
        self.w32(d + o['dentry.d_name.name'], q); self.w32(f + o['file.f_path.dentry'], d); self.w32(d + o['dentry.d_inode'], ino)
        r = s32(self.call(self.r32(fo + o['file_operations.open']), ino, f))
        if r: raise Stopped('open %s returns %d' % (name, r))
        self.fd[name] = (self.r32(f + o['file.f_op']), f, ino)


# The tables of the tuning file follow each other without a gap, so a 16 or 32 bit table can sit at an odd address.  The kernel completes such
# an access (do_ade), Unicorn cannot.  So a table with an odd length gets one byte more in the file, and when the firmware starts the
# length is put right and every table moves to an aligned copy: the same content.  Only for the stock module: ours reads no table at an
# odd address, a read that needs the kernel's help stops the run (openimp #2788).
def even(b, odd, tune={}, fill=1):          # tune: words (16 bit) of a table that get another value; fill=0: the lengths stay
    n = struct.unpack_from('<I', b, 16)[0]; o = 24; r = bytearray(b[:24]); k = c = 0; tab = (0, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3)
    while o < 24 + n - 11:
        p, row, col, w, z = struct.unpack_from('<I4H', b, o); d = b[o + 12:o + 12 + row * col * w]; o += 12 + len(d)
        for j, v in tune.get(k, {}).items(): d = d[:2 * j] + struct.pack('<H', v) + d[2 * j + 2:]
        if len(d) & fill:
            if (row, w) != (1, 1): raise Missing('table %d of the tuning file: %d x %d x %d' % (k, row, col, w))
            odd.add(k); col += 1; d += d[-1:]
        r += struct.pack('<I4H', p, row, col, w, z) + d; k += 1
    r += bytes(-(len(r) - 24) % 4)
    for x, in struct.iter_unpack('<I', r[24:]): c ^= x; c ^= tab[c & 7]
    struct.pack_into('<2I', r, 16, len(r) - 24, c); return bytes(r) + b[24 + n:]


def aligned(k, odd):
    m = k.r32(k.e.symaddr['manager']); j = 0          # the loader: 277 tables for now, by day (+52) and by night (+1160)
    for i in range(277):
        live, day, night = (k.r32(x + 4 * i) for x in (k.e.symaddr['tmp_isp_param'], m + 52, m + 1160))
        if not live or not k.r32(live): continue
        for t, x in ((day, j), (night, j + 1), (live, j)):
            a, row, col, w = struct.unpack('<I3H', k.e.read(t, 10)); n = row * col * w
            if x in odd and not n & 1: n -= 1; k.e.write(t + 6, struct.pack('<H', col - 1))
            if a & 3: c = k.raw(n + 4, 4); k.e.write(c, k.e.read(a, n)); k.w32(t, c)
        j += 2


class Cam20(Cam31):
    BUFS = 3
    TUNE = {}
    last = None, None
    LIMIT = 60_000_000          # us for one call

    def __init__(self, soc, d, binf, extra=None, ports=True):
        self.stock = extra is not None; c = self.c = SOC[soc]; self.soc = soc; self.io = c['io']
        if not os.path.isfile(binf): raise Missing('tuning bin %s' % binf)
        odd = set(); self.k = Dev20(d + '/all.o', offsets(d + '/offs.txt'), dict(chip=c['chip'], regbytes=1), name=soc, files={'%s.bin' % c['sensor']: even(open(binf, 'rb').read(), odd, self.TUNE, int(self.stock)), 'cmdline': b'mem=64M@0x0 rmem=64M@0x4000000\n'}, extra=extra, strict=strict(extra))
        k = self.k; a = k.e.symaddr['apical_init']; run = k.e.uc.emu_start
        deep = [0]

        def start(pc, end, *a, **kw):          # with a count Unicorn looks at every instruction; the outer time limit ends a nested run as well
            deep[0] += 1
            try: return run(pc, end, timeout=0 if deep[0] > 1 else self.LIMIT)
            finally: deep[0] -= 1
        k.e.uc.emu_start = start
        for x in self.TOP, self.TOP | 0xa0000000: k.e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda *_: setattr(self, 'acked', 1), None, x + 4, x + 11)
        for x in (a, a & 0x1fffffff) * self.stock: k.e.uc.hook_add(UC_HOOK_CODE, lambda *_: aligned(k, odd), None, x, x + 3)
        self.k.boot(); self.k.sleeper = lambda: self.slept and self.slept(); self.slept = None
        self.boot_ports(ports)

    def boot_ports(self, on): Cam.boot_ports(self, on)

    def sensor(self):
        k, c, io = self.k, self.c, self.io; n = c['sensor'].encode(); k.open('tx-isp')
        self.io_('tx-isp', io['reg'], raw=struct.pack('<32sI20sIIHHI', n, 1, n, c['addr'], 0, 0, 0, 0).ljust(c['info'], b'\0')); self.io_('tx-isp', io['inp'], 0)

    def fmt(self, w, h, tp=1): return [tp, w, h, NV12] + [0] * 47          # struct v4l2_format

    def chan(self, n=0, w=0, h=0):
        w, h = w or self.c['w'], h or self.c['h']; d = 'framechan%d' % n; self.k.open(d); f = self.fmt(w, h)
        self.io_(d, FS20['crop'], 1, 0, 0, 0, 0)
        if not self.k.ioctl(d, FS20['cap'], bytes(8))[0]: self.io_(d, FS20['scaler'], 0)          # the first channel of the T10 has no scaler
        self.io_(d, FS20['try'], *f); self.io_(d, FS20['fmt'], *f); self.io_(d, FS20['req'], self.BUFS, 1, 2, 0, 0); self.io_(d, FS20['banks'], self.BUFS)
        for i in range(self.BUFS): self.io_(d, FS20['qbuf'], *self.buf(i, n))
        self.io_(d, FS20['on'], 1)

    def buf(self, i, n=0):
        w, h = self.c['w'], self.c['h']; z = w * (h + 15 & ~15) * 3 // 2
        q = [0] * 17; q[0] = i; q[1] = 1; q[2] = z; q[12] = 2; q[13] = 0x4000000 + (4 * n + i) * 0x300000; q[14] = z; return q

    # ---- hardware: the top interrupt (0x13320000, status +0xc) and below it the 16 events of the core (+0xa0) ----
    TOP, CORE, VIC, FRD = 0x13320000, 0x13380000, 0x13300000, 1 << 16
    END, AF, AE, AWB, FULL, WRITER, START, OUT = 0, 2, 3, 4, 5, 6, 7, 13

    def put(self, a, v): self.k.e.uc.mem_write(a, struct.pack('<I', v & M))

    def irq(self, top, *events):
        """one interrupt: top status (bits 0..15 the core, from 16 on the VIC) and the events of the core"""
        k = self.k; n, (h, th, dev) = next(iter(k.res['irq'].items())); pc = k.e.gp + k.o['thread_info.preempt_count']
        if not struct.unpack('<I', k.e.uc.mem_read(self.TOP + 0x14, 4))[0] & top: return          # the source is switched off
        self.acked = 0
        self.put(self.TOP + 0xc, top); self.put(self.CORE + 0xa0, sum(1 << e for e in events)); k.w32(pc, 0x10000)
        r = k.call(h, n, dev, irqs=0); k.w32(pc, 0); self.put(self.TOP + 0xc, 0); self.put(self.CORE + 0xa0, 0)
        if r == 2: k.call(th, n, dev)
        k.run_work(); self.threads()

    def storm(self):
        """a source that is switched off holds the line: nobody takes it back, so the handler must not say it was its own (openimp #1123)"""
        k = self.k; n, (h, th, dev) = next(iter(k.res['irq'].items())); a = k.e.gp + k.o['thread_info.preempt_count']; self.acked = 0
        on = struct.unpack('<I', k.e.uc.mem_read(self.TOP + 0x14, 4))[0]; off = ~on & 0x7fffff; self.put(self.TOP + 0xc, off); k.w32(a, 0x10000); r = k.call(h, n, dev, irqs=0); k.w32(a, 0); self.put(self.TOP + 0xc, 0)
        if off and r and not self.acked: k.bug('interrupt storm: status %#x, enabled %#x, no acknowledge, handler returns %d' % (off, on, r))

    def tick(self, bits=0): self.irq(1, self.START); self.irq(1, self.END)

    def frame(self, f, st):
        """frame start, statistics, the picture is written, frame end"""
        k = self.k; c = self.CORE; b = f % self.BUFS; w = k.e.uc.mem_write; self.irq(self.FRD); self.irq(1, self.START)
        w(c + 0x10000, st['hist']); w(c + 0x8740, st['awb']); w(c + 0x8000, st['ae'])
        for r, v in st['sum'].items(): self.put(c + r, v)
        self.irq(1, self.AE); self.irq(1, self.AWB); self.irq(1, self.AF)
        fr = self.soc == 't10'          # channel 0 of the T10 is the full picture, of the T20 the first scaler
        k.bank = b << 8 | (b - 1) % self.BUFS << 11
        self.irq(1, self.FULL if fr else self.WRITER); self.irq(1, self.END); self.irq(1, self.OUT)
        if 'framechan0' in k.fd:
            r, d = k.ioctl('framechan0', FS20['dqbuf'], struct.pack('<17I', 0, 1, *[0] * 10, 2, *[0] * 4)); self.got = getattr(self, 'got', 0) + (r == 0)
            if r == 0: self.io_('framechan0', FS20['qbuf'], *self.buf(struct.unpack('<I', d[:4])[0]))

    def ctl(self, i, get=0, data=bytes(4)):
        """one control with a pointer to its value, as the library sends it -> (return value, the value)"""
        r, d = self.k.ioctl('isp-m0', 0xc00c56c6, struct.pack('<3I', get, i, self.k.user + 0x100).ljust(0x100, b'\0') + data); return r, d[0x100:]

    def night(self, on):
        r, _ = self.ctl(0x080000e1, data=struct.pack('<I', on))
        if r: raise Stopped('day / night control returns %d' % r)
        self.k.run_work(); self.tick()          # applied at the next frame end

    def state(self):
        """the statistics are input; addresses of buffers are only in the DMA registers 0xb00..0xdff and behind the core"""
        r = {}; d = [bytes(self.k.e.uc.mem_read(*x)) for x in WINDOWS]
        if self.last[0] == d: return dict(self.last[1]), list(self.k.swr)          # most calls change nothing
        for (a, n), x in zip(WINDOWS, d): r.update((a + 4 * i, v) for i, v in enumerate(struct.unpack('<%dI' % (n // 4), x)) if v)
        for a in [a for a in r if 0x13388000 <= a < 0x13388e48 or 0x13390000 <= a < 0x13390400 or a in DMASTAT]: del r[a]
        r.update((a, self.addr(r[a])) for a in range(0x13380b00, 0x13380e00, 4) if a in r); self.last = d, dict(r); return r, list(self.k.swr)

    def late_queue(self):
        """a streamer with two threads ends: the sensor stream is off, one thread still gives a buffer back (openimp #406)"""
        io = self.io
        for x in ('loff', 'unlink', 'off'): self.io_('tx-isp', io[x], 0, 0)
        r, d = self.k.ioctl('framechan0', FS20['dqbuf'], struct.pack('<17I', 0, 1, *[0] * 10, 2, *[0] * 4)); i = struct.unpack('<I', d[:4])[0]
        q = self.buf(i); q[2] = q[14] = self.c['w'] * self.c['h'] * 2          # the stream-off set the format back to 16 bit
        if r or self.k.ioctl('framechan0', FS20['qbuf'], struct.pack('<17I', *q))[0]: raise Stopped('late queue: no buffer came back or it was refused')
        self.k.ioctl('framechan0', FS20['off'], struct.pack('<I', 1)); self.kill()

    def after(self, step=''):
        """pictures after a restart, and an interrupt of a source that is off"""
        q = random.Random(7); self.storm()
        for i in range(2 * self.BUFS):
            if i == self.BUFS: self.setting('table 109 x 1.5'); self.night(1)          # the switch puts the strength into the night table, with interrupts off (openimp #1449)
            self.frame(i, self.scene(q, self.c['w'], self.c['h'], .05, 5000, *self.expo())[0])

    def pictures(self, n):
        q = random.Random(7)
        for i in range(n): self.frame(i, self.scene(q, self.c['w'], self.c['h'], .05, 5000, *self.expo())[0])
        return self.state()[0]

    def val(self, i, v):
        """a control that carries the value itself"""
        r = self.k.ioctl('isp-m0', *((0xc00c56c6, struct.pack('<3I', 0, i, v).ljust(0x200, b'\0')) if i >> 24 == 8 else (0xc008561c, struct.pack('<2I', i, v))))[0]
        if r: raise Stopped('control %#x returns %d' % (i, r))

    def expo(self):
        g = lambda r: self.k.sreg.get(r, 0); return max(1, g(1) | g(2) << 8), (1 + (g(0) & 15) / 16) * (1 << (g(0) >> 4))
    def scene(self, *a): return scene20(*a)


def scene20(q, w, h, lux, ct, it, gain):
    """statistics of one frame: brightness histogram (12 bit number, 4 bit exponent), 15 x 15 zones with R/G and B/G (8 bit fraction) and a count"""
    Y = min(255.0, lux * it * gain); px = w * h // 4 // 225; hist = [0] * 256; awb = []; ae = []
    a, b = ((2800, .9 if w > 1280 else 1, 1.06), (5000, 1.1, .92)) if ct < 5000 else ((5000, 1.1, .92), (6500, 1.2, .84)); x = (ct - a[0]) / (b[0] - a[0]); rg, bg = (a[i] + (b[i] - a[i]) * x for i in (1, 2))      # inside the white area of both tuning files
    if ct < 2000: rg, bg = (3.5, .25) if not ct else (1.83, .55)          # coloured light: far outside the white area, or near the light source of SOURCE_TUNE
    for i in range(225):
        l = max(0, min(255, int(Y * (.35 + 1.3 * (i * 37 % 225) / 225) * q.uniform(.96, 1.04)))); hist[l] += px * 4; p = [0] * 5; p[min(4, l // 52)] = 0xffff
        awb += [int(256 * rg * q.uniform(.97, 1.03)) & 0xfff | (int(256 * bg * q.uniform(.97, 1.03)) & 0xfff) << 16, px if 4 < l < 250 else px // 8]; ae += [p[0] | p[1] << 16, p[3] | p[4] << 16]
    def fl(v):
        e = 0
        while v >> e > 8191: e += 1
        return v if v < 4096 else (e + 1) << 12 | (v >> e) & 4095
    return dict(hist=struct.pack('<256I', *map(fl, hist)), awb=struct.pack('<450I', *awb), ae=struct.pack('<450I', *ae), sum={0x858: int(256 * rg), 0x85c: int(256 * bg), 0x860: 225 * px}), Y


FS20 = dict(FS, fmt=0xc0cc5605, getfmt=0xc0cc5604, crop=0x8014563c, cropcap=0xc02c563a, cap=0xc00856c3, scaler=0x800456c4)
FS20['try'] = 0xc0cc5640
Cam20.FS = FS20
Cam20.ACK = staticmethod(lambda a: a in DMASTAT or a == 0x13320004)          # state of the model, acknowledge word of the interrupt


# numbers of the controls that take a pointer: white balance, exposure, focus, defect pixels, noise, tone, sharpness, frame rate, matrix, statistics
CTL = [0x8000000 + b + i for b, n in ((0, 9), (0x20, 15), (0x40, 3), (0x60, 2), (0x80, 4), (0xa0, 2), (0xc0, 3), (0xe0, 2), (0x100, 1), (0x120, 1), (0x140, 1), (0x160, 3)) for i in range(n)]
# controls with the value itself: brightness, contrast, saturation, flips, mains frequency, white balance, sharpness, colour effect, exposure, scene, and the 23 of this driver
VAL = [(0x980900, 200), (0x980901, 200), (0x980902, 200), (0x980914, 1), (0x980915, 1), (0x980918, 1), (0x98091a, 4000), (0x98091b, 200), (0x98091f, 1), (0x9a0901, 1), (0x9a0902, 50), (0x9a091a, 11), (0x9a0914, 4), (0x9a091c, 1)] + [(0x98e900 + i, v) for i, v in zip(range(23), (100, 130, 1, 1, 0, 15 << 16 | 1, 1, 1, 1, *[1] * 14))]


def _more(s):
    """controls of the tuning node (the library: one envelope with a pointer, or VIDIOC_S_CTRL / G_CTRL with the value)"""
    u = s.k.user + 0x100; env = lambda g, i, d: struct.pack('<3I', g, i, u).ljust(0x100, b'\0') + d.ljust(0x700, b'\0'); w = lambda *v: struct.pack('<%dI' % len(v), *v)
    r = [('set ' + n, 'isp-m0', 0xc00c56c6, env(0, i, d)) for n, i, d in (('night', 0x80000e1, w(1)), ('day', 0x80000e1, w(0)), ('mode 7', 0x80000e1, w(7)), ('fps', 0x80000e0, w(15 << 16 | 1)), ('fps 0', 0x80000e0, w(0)))]
    r += [('get %#x' % i, 'isp-m0', 0xc00c56c6, env(1, i, b'')) for i in CTL if i != 0x8000162] + [('set %#x, %s' % (i, n), 'isp-m0', 0xc00c56c6, env(0, i, d)) for i in CTL if i < 0x80000e0 or i > 0x80000e1 for n, d in (('zeros', b''), ('ones', w(*[1] * 448)))]
    r += [('control %#x' % i, 'isp-m0', 0xc008561c, w(i, v)) for i, v in VAL] + [('read control %#x' % i, 'isp-m0', 0xc008561b, w(i, 0)) for i, _ in VAL]
    return r + [('crop', 'framechan0', FS20['crop'], w(1, 64, 64, 640, 480)), ('crop outside', 'framechan0', FS20['crop'], w(1, 64, 64, 4000, 4000)), ('crop without a size', 'framechan0', FS20['crop'], w(1, 64, 64, 0xffff, 0xffff)), ('crop limits', 'framechan0', FS20['cropcap'], w(1).ljust(44, b'\0')), ('scaler limits', 'framechan1', FS20['cap'], w(0, 0)),
                ('scaler', 'framechan1', FS20['scaler'], w(640 | 360 << 16)), ('scaler too large', 'framechan1', FS20['scaler'], w(4000 | 4000 << 16)), ('try format', 'framechan1', FS20['try'], w(*s.fmt(640, 360))), ('format', 'framechan1', FS20['fmt'], w(*s.fmt(640, 360)))]


# the firmware table of the settings (apical.h system_tab): name, bytes.  The control takes one flag per field, then the table
STAB = [(n, 1) for n in 'freeze manual_exposure manual_ratio manual_time manual_again manual_dgain manual_ispgain manual_sharp manual_unsharp manual_iridix manual_sinter manual_temper manual_awb antiflicker slow_rate manual_saturation'.split()] + [
    ('exposure', 4)] + [(n, 1) for n in 'dark_target bright_target ratio max_ratio'.split()] + [('time', 2), ('max_time', 2)] + [(n, 1) for n in '''again max_again dgain max_dgain ispgain max_ispgain sharp max_sharp min_sharp unsharp max_unsharp min_unsharp
    iridix max_iridix min_iridix sinter max_sinter min_sinter temper max_temper min_temper red blue saturation flicker_hz compensation bad_pixels'''.split()] + [('dis_x', 2), ('dis_y', 2)]


# The white balance we ship (t20_simple_awb=1, docs/BEYOND_VENDOR.md, openimp #1955) is judged by what it does, not by equal numbers.
# Measured 2027-01-01: gains within 2 % of stock in every frame; the colour temperature differs by a few kelvin, and ours
# goes to a new one at once: shading and colour matrix follow up to 20 frames (one second) earlier.
GAINS, CCM, SHADE = range(0x13380300, 0x13380310, 4), range(0x13380480, 0x138004a4, 4), (0x13380394, 0x13380398)


def near(r, a, b, f):
    g = lambda x: x.get(r, 0); mix = lambda x: (x.get(SHADE[0], 0) & 7) * 255 + (x.get(SHADE[1], 0) & 255)          # table (0..2) and how much of the next one
    if r in GAINS: return abs(g(b[f]) - g(a[f])) <= .03 * g(a[f])
    if r in CCM: return g(b[f]) in map(g, a[max(0, f - 15):f + 16])
    if r in SHADE: w = [mix(x) for x in a[max(0, f - 25):f + 26]]; return min(w) - 16 <= mix(b[f]) <= max(w) + 16          # ours takes a new temperature at once, stock walks there in about 20 frames


Cam20.near = staticmethod(near)
# long warm light: the colour matrix changes after 15 frames below the limit and then needs 35 steps
Cam20.SHIPPED = ((.1, 2800, 0),) * 4 + ((.1, 0, 0),) * 2 + ((.1, 6500, 0),)
# a light source of the tuning file outside the axes of the colour temperature table, as in the files of the gc2033, imx335, ov2735b and others (openimp #1954)
Cam20.SOURCE = ((.1, 1000, 0),)
Cam20.SOURCE_TUNE = {216: {2: 125, 3: 480}, 217: {2: 125, 3: 480}}


def setting(s, what):
    """'name=value ...': fields of the settings table; 'table 109 x 1.5': the first strength column of a noise table times a factor, as the library does it"""
    k = s.k
    if what[:5] == 'table':
        _, i, _, f = what.split(); u = k.user + 0x200; get = lambda g, p: s.ctl(0x8000161, g, p)
        r, d = get(1, struct.pack('<6I', int(i), 0, 0, 0, 1, 0)); n, rows, cols, w = struct.unpack('<4I', d[:16]); size = rows * cols * w
        r2, d = k.ioctl('isp-m0', 0xc00c56c6, struct.pack('<3I', 1, 0x8000161, u - 0x100).ljust(0x100, b'\0') + struct.pack('<6I', n, rows, cols, w, 1, u).ljust(0x100 + size, b'\0'))
        v = list(struct.unpack('<%dH' % (rows * cols), d[0x200:0x200 + size])); v[1::cols] = [int(x * float(f)) for x in v[1::cols]]
        r3, _ = k.ioctl('isp-m0', 0xc00c56c6, struct.pack('<3I', 0, 0x8000161, u - 0x100).ljust(0x100, b'\0') + struct.pack('<6I', n, rows, cols, w, 0, u).ljust(0x100, b'\0') + struct.pack('<%dH' % len(v), *v))
        if r or r2 or r3 or w != 2: raise Stopped('noise table: %d %d %d' % (r, r2, r3))
        return
    want = {a: int(b, 0) for a, b in (x.split('=') for x in what.split())}; flags = b''; tab = b''
    for n, z in STAB: flags += bytes([n in want]); tab += bytes(len(tab) % z) + want.pop(n, 0).to_bytes(z, 'little')
    if want: raise Missing('settings %s' % want)
    r, _ = s.ctl(0x800002c, data=tab + flags)
    if r: raise Stopped('settings return %d' % r)


# an exposure by hand, far up and far down; gain limits in the dark; white balance, saturation and brightness by hand; a picture without any white
Cam20.SETTINGS = ((.02, 5000, 0, 'manual_exposure=1 exposure=%d' % (1300 * 64)), (.02, 5000, 0, 'exposure=%d' % (8 * 64)),
    (1e-3, 5000, 0, 'manual_exposure=0 max_again=0 max_ispgain=0'), (1e-3, 5000, 0),
    (1e-3, 5000, 0, 'manual_awb=1 max_again=64 max_ispgain=64 compensation=180 red=200 blue=90 manual_saturation=1 saturation=60'), (.1, 0, 0, 'manual_awb=0 manual_saturation=0 compensation=128'))
Cam20.setting = setting
Cam20.more_calls = _more
