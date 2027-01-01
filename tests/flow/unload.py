#!/usr/bin/env python3
"""unload.py SOC DIR BIN [--stock]: the clocks at rmmod (openimp #2732)

Loads the module, runs no / one / three streams, unloads the sensor driver and the module.  The clocks behave like the ones
of the 3.10 kernel: every clk_get is a handle of its own, a handle counts once, clk_put of a handle that is on takes its
count but leaves the gate open.  Red: a gate that is still open at the end, a register access to a block (ISP and VIC need
cgu_isp and isp, CSI needs csi) after its clock went off, another switch-off order than stock (csi, isp, cgu_isp)."""
import sys
from unicorn.mips_const import UC_MIPS_REG_PC
from restart import *
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE

BLOCKS = ((0x13300000, 0x100000, ('isp', 'cgu_isp')), (0x10022000, 0x2000, ('csi',)))


class Clocks:
    def __init__(self, k):
        self.k = k; self.n = {}; self.h = {}; self.count = {}; self.open = {}; self.off = []; self.late = []; self.seen = set()
        T = k.trap
        T('clk_get', self.get); T('clk_put', self.put); T('clk_enable', self.on); T('clk_disable', self.dis)
        for p, z, need in BLOCKS:
            for s in (0x80000000, 0xa0000000):
                k.e.uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, lambda uc, acc, a, *_, need=need: self.touch(a & 0x1fffffff, need), None, p | s, (p | s) + z - 1)

    def get(self, d, name, *_):
        n = self.k.cstr(name); a = self.k.raw(64); self.n[a] = self.k.clkname[a] = n; self.h[a] = 0; self.k.w32(a, 1); self.k.take('clock', a, n); return a

    def put(self, a, *_):
        n = self.n[a]
        if self.h[a] and self.count.get(n, 0) > 0: self.count[n] -= 1
        return self.k.give('clock', a)

    def on(self, a, *_):
        n = self.n[a]; self.h[a] = 1; self.count[n] = self.count.get(n, 0) + 1; self.open[n] = True; self.seen.add(n); return 0

    def dis(self, a, *_):
        n = self.n[a]
        if not self.h[a]: return 0
        self.h[a] = 0; self.count[n] -= 1
        if self.count[n] <= 0: self.count[n] = 0; self.open[n] = False; self.off.append(n)
        return 0

    def touch(self, a, need):
        gone = [n for n in need if n in self.seen and not self.open.get(n)]
        if gone and len(self.late) < 8: self.late.append('%#x without %s at %s' % (a, '/'.join(gone), self.k.where(self.k.e.uc.reg_read(UC_MIPS_REG_PC))))


def main():
    soc, d, binf = sys.argv[1:4]; stock = '--stock' in sys.argv; bad = 0
    from picture import cam
    C = cam(soc); made = []; boot = Dev.boot
    Dev.boot = lambda k: (made.append(Clocks(k)), boot(k))[1]      # the clocks are in place before the module is loaded
    for streams in (1, 3) if stock else (0, 1, 3):      # stock: its exit without a stream runs into an event list that never was set up
        s = C(soc, d, binf, STOCK if stock else None, ports=False); c = made[-1]; k = s.k
        for i in range(streams): s.start(); s.stop()
        c.off.clear(); c.late.clear(); k.call('flow_sensor_exit'); k.call('cleanup_module')
        left = sorted(n for n in c.open if c.open[n]); red = []
        if left: red.append('still on: %s' % ' '.join(left))
        if c.late: red.append('register access without a clock: ' + '; '.join(c.late))
        if c.off and [n for n in c.off if n in ('csi', 'isp', 'cgu_isp')] != ['csi', 'isp', 'cgu_isp']: red.append('order: ' + ' '.join(c.off))
        if k.fault: red.append(k.fault)
        print('%s: unload after %d streams: off at the unload: %s%s' % (soc, streams, ' '.join(c.off) or '-', ''.join('\n    RED ' + x for x in red))); bad |= bool(red)
    return bad and not stock


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s' % (sys.argv[1], x)); rc = 1
    sys.exit(rc)
