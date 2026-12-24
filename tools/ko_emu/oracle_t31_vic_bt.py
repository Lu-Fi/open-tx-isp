#!/usr/bin/env python3
"""oracle_t31_vic_bt.py OEM.ko  < cases  > log

T31 tx_isp_vic_start, BT601 / BT656 / BT1120 branches (openimp #2010): run the stock function of the vendor
tx-isp-t31.ko in Unicorn on a VIC state with the sensor bus type 3 / 4 / 5 and print, per case, the return value and
the ordered writes to the VIC register block.  Cases on stdin, one per line: "<kind> <gpio> <width> <height>"
(kind 601 / 656 / 1120).  Output line: "<kind> <gpio> <width> <height>: <ret> <reg>=<val> ...", the same format as
the host program of tests/t31_vic_bt_2010_oracle.sh, which runs our t31_vic_bt_start on the same cases.
Nothing of the vendor module is stored here: point it at your own copy.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

TYPE = {601: 3, 656: 4, 1120: 5}     # sensor attribute + 0x14 (tx_sensor_data_interface)
e = KoEmu(sys.argv[1], hle={"isp_printf": lambda e: 0, "printk": lambda e: 0}, max_insns=2_000_000)
if "isp_printf" in e.symaddr:
    e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
from unicorn import UC_HOOK_MEM_WRITE
regs = e.alloc(0x400, bytes(0x400)); log = []
e.uc.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, addr, size, value, ud: log.append("%x=%x" % (addr - regs, value & 0xffffffff)),
              None, regs, regs + 0x3ff)
for line in sys.stdin:
    if not line.strip():
        continue
    kind, gpio, w, h = (int(x, 0) for x in line.split())
    e.write(regs, bytes(0x400)); del log[:]
    attr = bytearray(0x100); struct.pack_into("<II", attr, 0x14, TYPE[kind], gpio)
    vic = bytearray(0x200)
    struct.pack_into("<I", vic, 0xb8, regs); struct.pack_into("<I", vic, 0x110, e.alloc(len(attr), bytes(attr)))
    struct.pack_into("<II", vic, 0xdc, w, h)
    r = e.call("tx_isp_vic_start", e.alloc(len(vic), bytes(vic)))
    if r.stop or e.unmapped:
        sys.exit("vendor tx_isp_vic_start stopped: %s %s (case %s)" % (r.stop, e.unmapped, line.strip()))
    ret = r.v0 - (1 << 32) if r.v0 >> 31 else r.v0
    print("%d %d %d %d: %d %s" % (kind, gpio, w, h, ret, " ".join(log)))
