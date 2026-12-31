#!/usr/bin/env python3
"""restart.py SOC DIR BIN [--diff]: first start against every later start of one loaded module.

The streamer calls run on the real file nodes with a real sensor driver: start; stop, start; killed (only the files are
closed), start.  After each start the registers of the ISP, CSI and VIC and the i2c writes to the sensor must equal those
of the first start.  Work in progress (openimp #2682): no day / night step, no compare of the module data, no list of
allowed differences yet."""
import os, re, struct, sys, time
from session import *

SOC = {
 't40': dict(io=T40, sensor='sc830ai', w=3840, h=2160, chip={0x3107: 0xc1, 0x3108: 0x43}, info=100),
 't41': dict(io=T40, sensor='sc5336', w=2880, h=1620, chip={0x3107: 0xce, 0x3108: 0x50, 0x3040: 1}, info=100),
 't23': dict(io=T23, sensor='sc1a4t', w=1280, h=720, chip={0x3107: 0xda, 0x3108: 0x4d}, info=80)}
WINDOWS = ((0x10020000, 0x4000), (0x10054000, 0x1000), (0x13300000, 0x100000))


class Dev(Session):
    def hwmodel(self):
        # VIC +0: the start / unlock bits fall when the block is idle; without an interface type in the CSI (+0x0c)
        # there is no clock from the PHY and the VIC never answers (camera log of openimp #2558: reg0 stays 2)
        def vic(v):
            csi = any(struct.unpack('<I', self.e.uc.mem_read(a, 4))[0] for a in (0x1002300c, 0x1005400c))
            return 0 if v & 6 and csi else v
        return {0x133e0000: vic, 0x13380000: vic}      # second address: T40


class Streamer:
    def __init__(self, soc, d, binf):
        c = self.c = SOC[soc]; self.soc = soc; self.io = c['io']
        if not os.path.isfile(binf): raise Missing('tuning bin %s' % binf)
        self.k = Dev(d + '/all.o', offsets(d + '/offs.txt'), dict(chip=c['chip']), name=soc, files={'%s-%s.bin' % (c['sensor'], soc): open(binf, 'rb').read()})
        self.k.boot()

    def io_(self, node, cmd, *w, raw=None):
        return self.k.must('%s ioctl %#x' % (node, cmd), self.k.ioctl(node, cmd, raw if raw is not None else struct.pack('<%dI' % len(w), *w)))

    def start(self):
        k, c, io = self.k, self.c, self.io; k.swr = []; n = c['sensor'].encode(); k.open('tx-isp')
        self.io_('tx-isp', io['reg'], raw=struct.pack('<32sI20sIIHHI', n, 1, n, 0x30, 0, 0, 0, 0).ljust(c['info'], b'\0'))
        a = (0, 0) if self.soc == 't23' else (1, 0)
        self.io_('tx-isp', io['inp'], *a); k.open('isp-m0')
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

    def release(self):
        c = self.c; n = c['sensor'].encode()
        self.io_('tx-isp', self.io['inp'], *((-1 & M, 0) if self.soc == 't23' else (0, 0)))
        self.io_('tx-isp', self.io['rel'], raw=struct.pack('<32sI20sIIHHI', n, 1, n, 0x30, 0, 0, 0, 0).ljust(c['info'], b'\0'))

    def kill(self):
        for n in list(self.k.fd): self.k.close(n)          # the kernel closes the files, no ioctl runs
        self.k.run_work()

    def state(self):
        k = self.k; r = {}
        for b, n in WINDOWS:
            d = k.e.uc.mem_read(b, n); r.update((b + 4 * i, v) for i, v in enumerate(struct.unpack('<%dI' % (n // 4), d)) if v)
        return r, list(k.swr)


def main():
    soc, d, binf = sys.argv[1:4]; t = time.time(); bad = 0
    s = Streamer(soc, d, binf); s.start(); first = s.state(); print('%s: first start: %d registers set, %d sensor writes, %.0f s' % (soc, len(first[0]), len(first[1]), time.time() - t))
    if len(first[0]) < 300 or not first[1]: print('%s: RED the first start did not reach the hardware (registers / sensor)' % soc); bad = 1
    for name, act in (('stop, start', s.stop), ('killed, start', s.kill)):
        act(); s.start(); now = s.state()
        df = [(hex(a), hex(first[0].get(a, 0)), hex(now[0].get(a, 0))) for a in sorted(set(first[0]) | set(now[0])) if first[0].get(a) != now[0].get(a)]
        print('%s: %s: %d registers differ %s' % (soc, name, len(df), df[:12] if '--diff' in sys.argv or df else ''))
        if now[1] != first[1]: print('%s: %s: sensor writes differ: %d / %d' % (soc, name, len(first[1]), len(now[1]))); bad = 1
        bad |= bool(df)
    if s.k.fault: print('%s: RED %s' % (soc, s.k.fault)); bad = 1
    print('%s: %.0f s' % (soc, time.time() - t)); return bad


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
