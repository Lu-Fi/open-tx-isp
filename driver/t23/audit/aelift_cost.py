#!/usr/bin/env python3
"""Instruction cost of the lifted T23 AE0 chain vs. the stock module (openimp #1481).

usage: aelift_cost.py <stock tx-isp-t23.ko> <built tx_isp_t23_core.o|ko> <sensor IQ .bin> [max ratio]

Runs the six aelift_emu.py scenes (90 frames each, output compared frame by
frame as there) and sums the emulated MIPS instructions per entry
(static / hist / process per frame; init / dn once).  Prints the per-frame
averages of both sides and the ratio ours/stock.  Exit 1 if a scene is not
SAME or (with a max ratio) the per-frame ratio is above it.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import aelift_emu as E

COST = {True: {}, False: {}}
_call = E.Side.call


def call(self, what, args=()):
    r = _call(self, what, args)
    d = COST[self.stock]
    d[what] = d.get(what, 0) + self.c.laststeps
    return r


E.Side.call = call

if __name__ == '__main__':
    lim = float(sys.argv[4]) if len(sys.argv) > 4 else None
    frames = 90
    res = [E.run_scene('day bright', 400.0, frames=frames),
           E.run_scene('day dark', 3.0, frames=frames),
           E.run_scene('day very bright', 4000.0, frames=frames),
           E.run_scene('night', 0.5, night=True, frames=frames),
           E.run_scene('50Hz flicker, deflicker', 60.0, flicker_amp=0.4, deflicker=(1, 50), frames=frames),
           E.run_scene('50Hz flicker, strict', 20.0, flicker_amp=0.4, deflicker=(1, 1), frames=frames)]
    nf = frames * len(res)
    tot = {}
    for stock in (True, False):
        d = COST[stock]
        per = {k: d.get(k, 0) / nf for k in ('static', 'hist', 'process')}
        tot[stock] = sum(per.values())
        print('%-6s per frame: static %.0f hist %.0f process %.0f total %.0f; once: init %.0f dn %.0f' % (
            'stock' if stock else 'ours', per['static'], per['hist'], per['process'], tot[stock],
            d.get('init', 0) / len(res), d.get('dn', 0)))
    ratio = tot[False] / tot[True]
    print('scenes %d mismatch %d  per-frame ratio ours/stock %.3f' % (len(res), res.count(False), ratio))
    sys.exit(1 if res.count(False) or (lim is not None and ratio > lim) else 0)
