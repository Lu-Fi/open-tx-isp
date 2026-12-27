#!/usr/bin/env python3
"""oracle_t31_mdns_bulk_1203.py OEM.ko T31_TUNING.bin   (Unicorn, T31, openimp #1203)

What the stock tx-isp-t31.ko does with a full MDNS parameter block (tisp_mdns_set_par_cfg, 0x137f4) while a temper
strength is set (tisp_s_mdns_ratio, 0x3c1b4).  Pins the evidence for the docs/BEYOND_VENDOR.md row: the block goes to
the live lists unscaled (the strength is lost although the getter still reports it), and the next strength set scales
the lists of the tuning bin, so the lists of the block are lost.  Ours: tests/check_t31_mdns_bulk_1203.sh.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

HDR, BS, TPARAMS = 0x18, 0x137f0, 0x249b0
LISTS = ['mdns_y_sad_ave_thres_array', 'mdns_y_sta_ave_thres_array', 'mdns_y_sad_ass_thres_array',
         'mdns_y_sta_ass_thres_array', 'mdns_y_ref_wei_b_min_array']

def memcpy(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    e.write(d, e.read(s, n))
    return d

e = KoEmu(sys.argv[1], hle={'memcpy': memcpy}, max_insns=5_000_000)
for f in ('tisp_mdns_all_reg_refresh', 'tisp_mdns_reg_trigger', 'tisp_mdns_top_func_refresh', 'isp_printf'):
    e.write(e.addr(f), struct.pack('<II', 0x03e00008, 0x00001021))      # jr ra; move v0,zero
e.write(e.addr('tparams') + TPARAMS - BS, open(sys.argv[2], 'rb').read()[HDR:HDR + BS])

def u32(a): return struct.unpack('<I', e.read(a, 4))[0]
def live(): return [list(struct.unpack('<9I', e.read(u32(e.addr(n + '_now')), 36))) for n in LISTS]
def scale(v, r): return [r * x >> 7 if r < 129 else x + ((200 - x if x < 200 else 0) * (r - 128) >> 7) for x in v]

e.call('tiziano_mdns_params_refresh')
bank = live()
tool = [[x + 7 for x in v] for v in bank]
for r in (200, 64):
    e.call('tisp_s_mdns_ratio', r)
    assert live() == [scale(v, r) for v in bank], 'strength %d' % r
    buf, size = e.alloc(0x8000), e.alloc(4)
    p = buf
    for i in range(0x180, 0x357):
        e.call('tisp_mdns_param_array_get', i, p, size)
        p += u32(size)
    for v, t in zip(live(), tool):      # two lists can be equal: search the edited block
        o = e.read(buf, p - buf).find(struct.pack('<9I', *v))
        assert o >= 0
        e.write(buf + o, struct.pack('<9I', *t))
    e.call('tisp_mdns_set_par_cfg', buf)
    assert live() == tool, 'stock: the block is live unscaled'
    e.call('tisp_s_mdns_ratio', r)
    assert live() == [scale(v, r) for v in bank], 'stock: the next strength set scales the bin, not the block'
print('oracle_t31_mdns_bulk_1203: stock loses the strength at the block set and the block at the next strength set')
