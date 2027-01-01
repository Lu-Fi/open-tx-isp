#!/usr/bin/env python3
"""restart.py SOC DIR BIN [--stock]: first start against every later start of one loaded module.

The streamer calls run on the real file nodes with a real sensor driver.  Steps, each on a freshly loaded module:
  stop          stop, start
  kill          the process dies: only the files are closed, in the order of that kernel, then start
  closed-first  a program closes /dev/tx-isp before the frame channel, then start
  night         night mode, stop, start: on T40 / T41 a new session begins in day mode (stock as well) and must look like the
                first one; T23 keeps the mode and must look like it did in night mode before the stop
  night-again   the same and night mode set again (the library does that): like the first night mode
  user          (T41) brightness, contrast, saturation, hue and the colour matrix set, stop, start: like the first start
After each start the registers of the ISP, CSI and VIC and the i2c writes to the sensor must equal those of the first
start.  Allowed differences: restart_known.txt.  --stock = DIR holds the vendor module (link_sensor.sh); the list then
shows what the vendor does, nothing is judged."""
import os, re, struct, sys, time
from session import *

SOC = {
 't40': dict(io=T40, sensor='sc830ai', w=3840, h=2160, chip={0x3107: 0xc1, 0x3108: 0x43}, info=100),
 't41': dict(io=T40, sensor='sc5336', w=2880, h=1620, chip={0x3107: 0xce, 0x3108: 0x50, 0x3040: 1}, info=100),
 't23': dict(io=T23, sensor='sc1a4t', w=1280, h=720, chip={0x3107: 0xda, 0x3108: 0x4d}, info=80)}
NIGHT_STAYS = ('t23',)
WINDOWS = ((0x10020000, 0x4000), (0x10054000, 0x1000), (0x13300000, 0x100000))


# the sensor driver calls these exports of our module; the stock module does not have them
STOCK = {'tx_isp_sinfo_driver_add': lambda *_: 0, 'tx_isp_sinfo_driver_del': lambda *_: 0}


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
        return {0x133e0000: vic, 0x13380000: vic, 0x13300204: idle,      # 0x13380000: T40, T41
                **({0x1331617c + 0x100 * c: empty for c in range(3)} if self.name == 't40' else {})}


class Streamer:
    def __init__(self, soc, d, binf, extra=None):
        c = self.c = SOC[soc]; self.soc = soc; self.io = c['io']
        if not os.path.isfile(binf): raise Missing('tuning bin %s' % binf)
        self.k = Dev(d + '/all.o', offsets(d + '/offs.txt'), dict(chip=c['chip']), name=soc, files={'%s-%s.bin' % (c['sensor'], soc): open(binf, 'rb').read(), 'cmdline': b'mem=64M@0x0 rmem=96M@0x4000000\n'}, extra=extra)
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
        for x in n if self.soc in ('t23', 't32', 't33') else n[::-1]: self.k.close(x)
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
        if f and f[0] == soc: r[f[1], int(f[2], 0)] = f[3].strip()
    return r


def main():
    soc, d, binf = sys.argv[1:4]; stock = '--stock' in sys.argv; t = time.time(); bad = 0; ok = known(soc); used = set()
    h = lambda v: hex(v) if isinstance(v, int) else v and 'dma %#x+%#x' % v[1:]
    from picture import cam
    for step in os.environ.get('STEPS', 'stop kill closed-first night night-again' + ' user' * (soc == 't41')).split():
        s = cam(soc)(soc, d, binf, STOCK if stock else None, ports=False); s.start(); first = s.state()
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
        now = s.state(); quiet = step == 'night-again' and not (now[0].get(0x13300040, 0) ^ first[0].get(0x13300040, 0)) == 0
        if quiet and (step, 0) in ok:            # the request had no effect: everything still has its day value
            used.add((step, 0)); print('%s: %s, start: known (%s)' % (soc, step, ok[step, 0])); continue
        # not a setting: the acknowledge words of the last interrupt, the FIFO state of the model
        for x in now[0], first[0]:
            for a in (0x13340024, 0x133400a4, 0x133400b4, 0x1331617c, 0x1331627c, 0x1331637c): x.pop(a, 0)
        df = [a for a in sorted(set(first[0]) | set(now[0])) if first[0].get(a, 0) != now[0].get(a, 0)]
        keys = {a: next((k for k in ((step, a), ('*', a)) if k in ok), None) for a in df}; used |= set(keys.values()); new = [a for a in df if not keys[a]]
        print('%s: %s, start: %d of %d registers differ, %d allowed%s' % (soc, step, len(df), len(first[0]), len(df) - len(new), ''.join('\n    %s %#x: %s first, %s now' % ('' if stock else 'RED', a, h(first[0].get(a, 0)), h(now[0].get(a, 0))) for a in (df if stock else new)[:16])))
        if now[1] != first[1]: print('%s: RED %s: sensor writes differ: %d first, %d now' % (soc, step, len(first[1]), len(now[1]))); bad = 1
        if s.k.fault: print('%s: RED %s: %s' % (soc, step, s.k.fault)); bad = 1
        bad |= bool(new)
    for k in sorted(set(ok) - used if 'STEPS' not in os.environ else ()): print('%s: RED row of restart_known.txt not needed any more: %s %#x' % ((soc,) + k)); bad = 1
    print('%s: %.0f s' % (soc, time.time() - t)); return 0 if stock else int(bad)


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
