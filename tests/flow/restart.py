#!/usr/bin/env python3
"""restart.py SOC DIR BIN [--stock]: first start against every later start of one loaded module.

The streamer calls run on the real file nodes with a real sensor driver.  Steps, each on a freshly loaded module:
  stop          stop, start
  kill          the process dies: only the files are closed, in the order of that kernel, then start
  closed-first  a program closes /dev/tx-isp before the frame channel, then start
  late-queue    (T10, T20) one thread gives a buffer back after the sensor stream is off, then the process ends, start
  night         night mode, stop, start: on T40 / T41 a new session begins in day mode (stock as well) and must look like the
                first one; T23 keeps the mode and must look like it did in night mode before the stop
  night-again   the same and night mode set again (the library does that): like the first night mode
  user          (T41) brightness, contrast, saturation, hue and the colour matrix set, stop, start: like the first start
T10, T20, T21 and T31 also run the stock module through the same steps (pair).  After each start the registers of the ISP, CSI and VIC and the i2c writes to the sensor must equal those of the first
start.  Allowed differences: restart_known.txt.  --stock = DIR holds the vendor module (link_sensor.sh); the list then
shows what the vendor does, nothing is judged."""
import fnmatch, os, random, re, struct, sys, time
from session import *

SOC = {
 't40': dict(io=T40, sensor='sc830ai', w=3840, h=2160, chip={0x3107: 0xc1, 0x3108: 0x43}, info=100),
 't41': dict(io=T40, sensor='sc5336', w=2880, h=1620, chip={0x3107: 0xce, 0x3108: 0x50, 0x3040: 1}, info=100),
 't23': dict(io=T23, sensor='sc1a4t', w=1280, h=720, chip={0x3107: 0xda, 0x3108: 0x4d}, info=80)}
# beyond vendor (docs/BEYOND_VENDOR.md, openimp #2733): night mode stays on over a restart, so that a streamer that
# restarts at night shows no day picture; stock starts every session in day mode
NIGHT_STAYS = ('t21', 't23', 't31')
WINDOWS = ((0x10020000, 0x4000), (0x10054000, 0x1000), (0x13300000, 0x100000))


# the sensor driver calls these exports of our module; the stock module does not have them
STOCK = {'tx_isp_sinfo_' + n: lambda *_: 0 for n in ('driver_add', 'driver_del', 'sensor_bind', 'sensor_unbind')}


class Dev(Session):
    def hwmodel(self):
        # VIC +0: the start / unlock bits fall when the block is idle; without an interface type in the CSI (+0x0c)
        # there is no clock from the PHY and the VIC never answers (camera log of openimp #2558: reg0 stays 2)
        def vic(v):
            csi = any(struct.unpack('<I', self.e.uc.mem_read(a, 4))[0] for a in (0x1002300c, 0x1005400c))
            return 0 if v & 6 and csi else v
        # ISP +0x200 bit 0 asks the core to stop, +0x204 bit 0 says it has; the stock stream-off waits for it without a limit
        idle = lambda v: struct.unpack('<I', self.e.uc.mem_read(0x13300200, 4))[0] & 1
        # T40 +0x1617c: FIFO of the finished frame addresses of a scaler channel (bits 8..11 entries, bit 0 empty; the stock
        # interrupt handler reads until bit 0 is set).  There is no picture data here, so it is empty
        empty = lambda v: v & ~0xf00 | 1
        return {0x13100000: lambda v: v & ~1,          # T32 / T33: the soft reset of the IVDC (direct mode) is done at once
                0x133e0000: vic, 0x13380000: vic, 0x13300204: idle,      # 0x13380000: T40, T41
                **({0x1331617c + 0x100 * c: empty for c in range(3)} if self.name == 't40' else {})}


def strict(extra): return 'tx_isp_sinfo_driver_add' not in (extra or {}) or 'STOCK_STRICT' in os.environ          # the stock modules break the rules of kmod.py themselves


class Streamer:
    def __init__(self, soc, d, binf, extra=None):
        c = self.c = SOC[soc]; self.soc = soc; self.io = c['io']
        if not os.path.isfile(binf): raise Missing('tuning bin %s' % binf)
        self.k = Dev(d + '/all.o', offsets(d + '/offs.txt'), dict(chip=c['chip']), name=soc, files={'%s-%s.bin' % (c['sensor'], soc): open(binf, 'rb').read(), 'cmdline': b'mem=64M@0x0 rmem=96M@0x4000000\n'}, extra=extra, strict=strict(extra))
        self.k.boot()

    def io_(self, node, cmd, *w, raw=None):
        return self.k.must('%s ioctl %#x' % (node, cmd), self.k.ioctl(node, cmd, raw if raw is not None else struct.pack('<%dI' % len(w), *w)))

    def start(self):
        k, c, io = self.k, self.c, self.io; k.swr = []; n = c['sensor'].encode(); k.open('tx-isp')
        self.io_('tx-isp', io['reg'], raw=struct.pack('<32sI20sIIHHI', n, 1, n, 0x30, 0, 0, 0, 0).ljust(c['info'], b'\0'))
        a = (0, 0) if self.soc == 't23' else (1, 0)
        self.io_('tx-isp', io['inp'], *a)
        if self.soc != 't23':       # the library asks for the size of the temporal denoise buffer and hands one over
            n = struct.unpack('<3I', self.io_('tx-isp', 0x800c5410, 0, 0, 0)[1])[2]
            if n: self.io_('tx-isp', 0x800c540f, 0, 0x6000000, n)
        k.open('isp-m0')
        for x in ('on', 'link', 'lon'): self.io_('tx-isp', io[x], *a)
        if self.soc != 't23':
            k.open('framechan0'); w, h = c['w'], c['h']
            f = [1, w, h, 0, 4, 0, 0, 8, 0, 0, 0, 0, 0] + [0] * 16
            self.io_('framechan0', 0xc0705451 if self.soc == 't40' else 0xc0745451, *f[:28 if self.soc == 't40' else 29])
            self.io_('framechan0', 0xc0145453, 2, 1, 2, 0, 0)
            for i in range(2):
                q = [0] * 17; q[0] = i; q[1] = 1; q[12] = 2; q[13] = 0x4000000 + i * 0x1000000; q[14] = w * (h + 15 & ~15) * 3 // 2; self.io_('framechan0', 0xc0445455, *q)
            self.io_('framechan0', 0xc0045457, 1)
        k.run_work()

    def stop(self):
        k, io = self.k, self.io; a = (0, 0)
        if self.soc != 't23': self.io_('framechan0', 0xc0045458, 1); k.close('framechan0')
        for x in ('loff', 'unlink', 'off'): self.io_('tx-isp', io[x], *a)
        k.close('isp-m0'); self.release(); k.close('tx-isp')

    def user(self):
        """user values of the picture controls; the stock module answers -1 to the matrix and takes it (openimp #2153)"""
        k = self.k; u = k.user; a = self.state()[0]; ccm = struct.pack('<4B9I', 1, 1, 0, 0, 30000, 20000, 15536, 9000, 50000, 6536, 5000, 10000, 50536)
        for i in 0x08000092, 0x08000094, 0x08000095, 0x08000081, 0x08000080:
            k.ioctl('isp-m0', 0xc0105435, struct.pack('<4I', 0, 0, i, u + 0x100).ljust(0x100, b'\0') + (ccm if i == 0x08000080 else struct.pack('<I', 255)))
        k.run_work(); b = self.state()[0]
        if not self.stock and not all(any(a.get(r + n, 0) != b.get(r + n, 0) for n in range(0, z, 4)) for r, z in ((0x13311000, 0x100), (0x1330b000, 0x40))): raise Stopped('the picture controls did not reach the hardware')

    def release(self):
        c = self.c; n = c['sensor'].encode()
        self.io_('tx-isp', self.io['inp'], *((-1 & M, 0) if self.soc == 't23' else (0, 0)))
        self.io_('tx-isp', self.io['rel'], raw=struct.pack('<32sI20sIIHHI', n, 1, n, 0x30, 0, 0, 0, 0).ljust(c['info'], b'\0'))

    def kill(self):
        # a dying process: no ioctl runs, the kernel releases the files.  task_work_run() of 3.10 reverses the list
        # (first opened, first released), 4.4 does not (last opened, first released)
        n = list(self.k.fd)
        for x in n if self.soc in ('t10', 't20', 't23', 't31', 't32', 't33') else n[::-1]: self.k.close(x)
        self.k.run_work()

    def closed_first(self):
        n = list(self.k.fd); n.sort(key=lambda x: x != 'tx-isp')
        for x in n: self.k.close(x)
        self.k.run_work()

    def state(self):
        k = self.k; r = {}
        for b, n in WINDOWS:
            d = k.e.uc.mem_read(b, n); r.update((b + 4 * i, self.addr(v)) for i, v in enumerate(struct.unpack('<%dI' % (n // 4), d)) if v)
        return r, list(k.swr)

    def addr(self, v):
        """a DMA address is compared as (size of its buffer, offset): the allocator may hand out equal
        buffers in another order.  The hardware takes aligned parts only, anything else is a number"""
        if v < 0x1000000: return v
        return next((('dma', n, v - (a & 0x1fffffff)) for t in ('dma', 'kmalloc', 'pages') for a, n in self.k.res[t].items() if a & 0x1fffffff <= v < (a & 0x1fffffff) + n and not (v - a) & 0x3ff), v)


def known(soc):
    r = {}
    for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'restart_known.txt')):
        f = l.split(None, 3)
        if f and f[0] == soc: r[f[1], f[2] if f[1][:5] == 'table' else int(f[2], 0)] = f[3].strip()
    return r


def objects(s):
    """the data objects of a module by name: (address, size)"""
    e = s.k.e.elf; d = {}
    for y in e.get_section_by_name('.symtab').iter_symbols():
        if y['st_info']['type'] == 'STT_OBJECT' and y['st_size'] >= 4 and isinstance(y['st_shndx'], int) and e.get_section(y['st_shndx'])['sh_flags'] & 1 and y.name in s.k.e.symaddr: d.setdefault(y.name, (s.k.e.symaddr[y.name], y['st_size']))
    return d


EXPO = {0x3e00, 0x3e01, 0x3e02, 0x3e06, 0x3e07, 0x3e09, 0x3631, 0x3632, 0x3636}          # exposure and the gain dependent settings of the sc4336p
# the steps of one loaded pair; a step in brackets is not compared
PAIR = (('mode', ('start', 'night', 'night again', 'day')), ('stream', ('start', 'stop', 'start', 'kill', 'start', 'closed first', 'start')), ('night', ('(start)', '(night)', '(stop)', '(start)', 'night')))


# T10, T20: the start after a night against the stock module, not against the first start
PAIR20 = PAIR[:2] + (('night', ('(start)', '(night)', 'stop', 'start', 'night')),)


def pair(soc, sd, d, binf):
    """stock module and ours through the same calls: registers, writes to the sensor and the tables of the blocks (data
    objects with the same name and size in both modules; words that hold an address are left out) after every step"""
    from picture import picture_cam as cam, KSEG0
    ok = known(soc); used = set(); bad = 0; ptr = lambda v: v >> 24 in (0x80, 0x81, 0x88, 0xa1, 0x10, 0x70, 0x8e) or 0x1000000 <= v < 0x4000000
    off = lambda v: v if isinstance(v, int) else ('dma', v[2])
    for run, steps in PAIR if soc in ('t21', 't31') else PAIR20:
        V, O = cam(soc)(soc, sd, binf, STOCK, ports=False), cam(soc)(soc, d, binf, ports=False); a, b = objects(V), objects(O)
        same = [n for n in sorted(a) if n in b and a[n][1] == b[n][1]]; words = sum(a[n][1] // 4 for n in same)
        for step in steps:
            what = step.strip('()')
            for s in V, O:
                if what[:5] == 'night' or what == 'day': s.night(what != 'day')
                else: getattr(s, what.replace(' ', '_'))()
            if what != step: continue
            x, y = V.state(), O.state(); idle = step in ('stop', 'kill', 'closed first'); new = []; kinds = ('pair-idle',) * idle + ('pair-' + run, 'pair')
            for r in sorted({*x[0], *y[0]}):
                v, o = off(x[0].get(r, 0)), off(y[0].get(r, 0))
                if v == o or V.ACK(r): continue
                if idle and (isinstance(v, tuple) or isinstance(o, tuple)): continue      # stock gives its buffers back at the stop, the registers keep the addresses
                k = next(((t, r) for t in kinds if (t, r) in ok), None); used.add(k)
                if not k: new.append('%#x: stock %s, ours %s' % (r, v if isinstance(v, tuple) else hex(v), o if isinstance(o, tuple) else hex(o)))
            for n in same if not idle else ():
                p, q = V.k.e.read(*a[n]), O.k.e.read(*b[n])
                if p == q: continue
                i = next((i for i in range(0, len(p) & ~3, 4) if p[i:i + 4] != q[i:i + 4] and not ptr(struct.unpack_from('<I', p, i)[0]) and not ptr(struct.unpack_from('<I', q, i)[0])), None)
                if i is None: continue
                k = next((k for k in ok if k[0] in ('table', 'table-' + run) and fnmatch.fnmatchcase(n, k[1])), None); used.add(k)
                if not k: new.append('table %s+%#x of %d: stock %s, ours %s' % (n, i, len(p), p[i:i + 4].hex(), q[i:i + 4].hex()))
            # ours sends the exposure of the last session before the stream-on, which is the last write (docs/BEYOND_VENDOR.md)
            n = len(x[1]); early = y[1][n - 1:-1]
            if step == 'start' and not (n > 80 and y[1][:n - 1] + y[1][-1:] == x[1] and {r for r, _ in early} <= EXPO): new.append('writes to the sensor: stock %d, ours %d' % (len(x[1]), len(y[1])))
            print('%s: with stock, %s, %s: %d registers, %d tables with %d words, %d wrong%s' % (soc, run, step, len(x[0]), len(same), words, len(new), ''.join('\n    RED ' + n for n in new[:40]))); bad |= bool(new)
        for s in V, O:
            if s.k.fault: print('%s: RED with stock: %s' % (soc, s.k.fault)); bad = 1
    for k in ok:
        if (k[0][:4] == 'pair' or k[0][:5] == 'table') and k not in used: print('%s: RED row of restart_known.txt not needed any more: %s %s' % ((soc,) + k)); bad = 1
    return bad


def main():
    soc, d, binf = sys.argv[1:4]; stock = '--stock' in sys.argv; t = time.time(); bad = 0; ok = known(soc); used = set()
    h = lambda v: hex(v) if isinstance(v, int) else v and 'dma %#x+%#x' % v[1:]
    from picture import picture_cam as cam
    for step in os.environ.get('STEPS', 'stop kill closed-first' + (' late-queue' if soc in ('t10', 't20') else ' night night-again') + ' user' * (soc == 't41')).split():
        s = cam(soc)(soc, d, binf, STOCK if stock else None, ports=False); s.start(); first = s.state()
        if step == 'late-queue': s.frame(0, s.scene(random.Random(7), s.c['w'], s.c['h'], .05, 5000, *s.expo())[0])
        if step[:5] == 'night':
            s.night(1); night = s.state()[0]
            if soc in NIGHT_STAYS or step == 'night-again': first = (night, first[1])
        if len(first[0]) < 300 or not first[1]: print('%s: RED the first start did not reach the hardware (%d registers, %d sensor writes)' % (soc, len(first[0]), len(first[1]))); return 1
        try:
            if step == 'user': s.user()
            getattr(s, 'stop' if step[:5] == 'night' or step == 'user' else step.replace('-', '_'))()
            s.start(); w = s.k.swr
            if step == 'night-again': s.night(1); s.k.swr = w
        except Stopped as x:
            k = (step, 0); used.add(k)
            print('%s: %s, start: %s %s' % (soc, step, 'known (%s):' % ok[k] if k in ok else 'RED', x)); bad |= k not in ok; continue
        now = s.state()
        if soc in ('t10', 't20') or step[:5] != 'night' and step != 'user':
            try: s.after(step)
            except Stopped as x: s.k.bug(str(x))
        if step == 'late-queue':         # pictures ran before the stop, so this start goes on from their exposure: only the faults count
            print('%s: %s, start, %d pictures: %s' % (soc, step, 2 * s.BUFS, 'RED ' + s.k.fault if s.k.fault else 'no fault')); bad |= bool(s.k.fault); continue
        quiet = step == 'night-again' and not (now[0].get(0x13300040, 0) ^ first[0].get(0x13300040, 0)) == 0
        if quiet and (step, 0) in ok:            # the request had no effect: everything still has its day value
            used.add((step, 0)); print('%s: %s, start: known (%s)' % (soc, step, ok[step, 0])); continue
        # not a setting: the acknowledge words of the last interrupt, the FIFO state of the model
        for x in now[0], first[0]:
            for a in (0x13340024, 0x133400a4, 0x133400b4, 0x1331617c, 0x1331627c, 0x1331637c) + {'t31': (0x133000b8, 0x133e01f0, 0x133e01f4), 't21': (0x13300088, 0x1330247c, 0x13310108)}.get(soc, ()): x.pop(a, 0)
        df = [a for a in sorted(set(first[0]) | set(now[0])) if first[0].get(a, 0) != now[0].get(a, 0)]
        keys = {a: next((k for k in ((step, a), ('*', a)) if k in ok), None) for a in df}; used |= set(keys.values()); new = [a for a in df if not keys[a]]
        print('%s: %s, start: %d of %d registers differ, %d allowed%s' % (soc, step, len(df), len(first[0]), len(df) - len(new), ''.join('\n    %s %#x: %s first, %s now' % ('' if stock else 'RED', a, h(first[0].get(a, 0)), h(now[0].get(a, 0))) for a in (df if stock else new)[:16])))
        if now[1] != first[1]: print('%s: RED %s: sensor writes differ: %d first, %d now' % (soc, step, len(first[1]), len(now[1]))); bad = 1
        if s.k.fault: print('\n'.join('%s: RED %s: %s' % (soc, step, x) for x in s.k.faults())); bad = 1
        bad |= bool(new)
    for k in sorted({k for k in ok if k[0][:4] != 'pair' and k[0][:5] != 'table'} - used if 'STEPS' not in os.environ else ()): print('%s: RED row of restart_known.txt not needed any more: %s %#x' % ((soc,) + k)); bad = 1
    if soc in ('t10', 't20', 't21', 't31') and not stock and 'STEPS' not in os.environ: bad |= pair(soc, sys.argv[4] if len(sys.argv) > 4 else os.path.join(d, '..', 'stock'), d, binf)
    print('%s: %.0f s' % (soc, time.time() - t)); return 0 if stock else int(bad)


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
