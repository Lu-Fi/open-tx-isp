#!/usr/bin/env python3
"""t33_ratio_2539_oracle.py tx-isp-t33.ko DRIVER_T32_DIR [--n N] [--seed S]   (openimp #2539)

Runs the vendor tisp_s_mdns_ratio, tisp_s_dpc_ratio, tisp_s_defog_ratio, tisp_tmo_drc_ctrl and
tisp_tmo_api_strength_ctrl in Unicorn on random tuning rows and ratios and compares with tx_isp_t33_ratio.h
(host build).  The MDNS / DPC setters are compared at their first callee
(tisp_mdns_binpara_update / tisp_dpc_bin_para_update): the rest is the block refresh at the last gain, proven elsewhere.
Exit 0 all equal, 1 mismatch, 2 setup error."""
import argparse, ctypes, os, random, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
from ko_emu import KoEmu

ap = argparse.ArgumentParser()
ap.add_argument('ko'); ap.add_argument('drv'); ap.add_argument('--n', type=int, default=1500); ap.add_argument('--seed', type=int, default=2539)
a = ap.parse_args()
tmp = tempfile.mkdtemp(prefix='ratio2539.')
src, so = os.path.join(tmp, 'w.c'), os.path.join(tmp, 'w.so')
open(src, 'w').write('''#include <string.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
typedef uint64_t u64; typedef int64_t s64;
#define T32_TP_HOST 1
#include "tx_isp_t33_ratio.h"
#include "tx_isp_t32_tmocurve.h"
void mdns(u8 *s, const u8 *b, u32 r) { const u8 *p[5] = { b, b + 11, b + 22, b + 33, b + 44 }; t33_mdns_ratio_rows(s, p, r); }
void dpc(u8 *s, const u8 *b, u32 r) { t33_dpc_ratio_rows(s, b, r); }
void drc(u8 *i) { t33_tmo_drc_curve(i, t32_tmo_tab_d89a0, t32_tmo_tab_c0544); }
void itp(u32 r, const u8 *i, u8 *o) { t33_defog_ratio_tables(o, i, r); }
''')
if subprocess.call([os.environ.get('CC', 'cc'), '-O1', '-shared', '-fPIC', '-w', '-I', tmp, '-I', a.drv, src, '-o', so]):
    sys.exit(2)
lib = ctypes.CDLL(so)

snap = {}
ev = []
def h0(e, *x): return 0
def h_snap(e, *x): snap['s'] = e.read(TP, 0x9000); return 0
def h_interp(e, *x): ev.append('interp'); return 0
def h_ramy(e, *x): ev.append('ramy'); return 0
names = {'isp_printf': h0, 'tisp_mdns_binpara_update': h_snap, 'tisp_dpc_bin_para_update': h_snap, 'tisp_defog_interp_trans_k': h_interp,
         'tisp_tmo_tmo_lumcurve_ev_interp': h0, 'tisp_tmo_ramY_vi0_reg_refresh': h_ramy, 'tisp_simple_intp_uint8_t': h0,
         'tisp_simple_intp_uint16_t': h0, 'func_dpc_para_update': h0, 'func_ctr_para_update': h0, 'func_cac_para_update': h0,
         'tisp_reg_write_t33': h0, 'tisp_rcfg_get_dma_state': h0, 'func_mdns_para_update': h0, 'tisp_mdns_t33_reg_trig': h0}
emu = KoEmu(a.ko, hle=names)
for n in names:
    if n in emu.symaddr:
        emu.stubname[emu.addr(n)] = n
rnd = random.Random(a.seed)
fails = 0
def bad(*x):
    global fails
    fails += 1
    if fails < 8: print('t33_ratio_2539: DIFF', *x)
def rb(n): return bytes(rnd.getrandbits(8) for _ in range(n))
OFF = [4382, 4426, 4492, 5172, 5205]; DOFF = [32, 362, 54, 384]
for it in range(a.n):
    emu.heap_reset()
    TP = emu.alloc(0x9000); tt = emu.alloc(4532); info = emu.alloc(0x3000); X = emu.alloc(0x100); Q = emu.alloc(4096)
    emu.write(emu.addr('tparamsP'), struct.pack('<I', TP)); emu.write(emu.addr('tisp_tattr'), struct.pack('<I', tt))
    mode = rnd.choice([0, 1, 1, 1, 1]); r = rnd.choice([0, 1, 64, 127, 128, 129, 192, 255, rnd.randrange(256)])
    eff = r if mode else 128
    cache = bytearray(128)
    for k in range(5): struct.pack_into('<IB', cache, 8 * k, mode, r)
    emu.write(tt, bytes(4532)); emu.write(tt + 1060, bytes(cache))
    tp = bytearray(rb(0x9000))
    if rnd.random() < .5:	# realistic DPC rows
        for o in DOFF:
            for i in range(11): struct.pack_into('<H', tp, 15916 + o + 2 * i, rnd.choice([0, 1, 5, 200, 1000, 1200, 1300, rnd.randrange(4096)]))
    if rnd.random() < .3:
        for o in OFF:
            for i in range(11): tp[25144 + o + i] = rnd.choice([0, 1, 126, 127, 128, 129, 178, 179, 180, 253, 254, 255])
    which = it % 5
    if which == 0:
        emu.write(TP, bytes(tp)); base = b''.join(bytes(tp[25144 + o:25144 + o + 11]) for o in OFF)
        # the globals keep the bin's rows (init): ybsnthres ..; found through the init offsets
        for n, k in (('global_ybsnthres', 0), ('global_ypbv0stathres', 1), ('global_ypbv1stathres', 2), ('global_yrefweimin', 3), ('global_yrefweiminadjthres', 4)):
            emu.write(emu.addr(n), base[11 * k:11 * k + 11])
        emu.write(TP, rb(0x9000)); before = emu.read(TP, 0x9000)
        emu.write(emu.addr('mdnsInfo'), struct.pack('<I', info)); emu.write(info, bytes(0x3000)); emu.write(info + 8720, struct.pack('<II', TP + 25144, 0x10000))
        snap.clear(); emu.call(emu.addr('tisp_s_mdns_ratio'), 0)
        o = ctypes.create_string_buffer(before[25144:25144 + 9844]); lib.mdns(o, base, eff)
        if snap.get('s') != before[:25144] + o.raw[:9844] + before[25144 + 9844:]: bad('mdns', mode, r)
    elif which == 1:
        emu.write(TP, bytes(tp)); base = b''.join(bytes(tp[15916 + o:15916 + o + 22]) for o in DOFF)
        emu.write(emu.addr('dpcInfo'), struct.pack('<I', info)); emu.write(info, bytes(0x3000)); emu.write(info + 680, struct.pack('<II', TP + 15916, 0x10000))
        snap.clear(); emu.call(emu.addr('tisp_s_dpc_ratio'), 0)
        o = ctypes.create_string_buffer(bytes(tp[15916:15916 + 604])); lib.dpc(o, base, eff)
        if snap.get('s') != bytes(tp[:15916]) + o.raw[:604] + bytes(tp[15916 + 604:]): bad('dpc', mode, r)
    elif which == 2:
        frozen = rnd.random() < .3; tp[23496 + 594] = 1 if frozen else 0
        emu.write(TP, bytes(tp)); emu.write(X, struct.pack('<10I', 0, 0, 0, TP + 23496, Q, 0, 0x12345678, 0, 0, 0)); q = rb(4096); emu.write(Q, q)
        emu.write(emu.addr('defog_info'), struct.pack('<I', X))
        ev.clear(); emu.call(emu.addr('tisp_s_defog_ratio'), 0)
        w = bytearray(tp)
        o = ctypes.create_string_buffer(45); lib.itp(eff, bytes(tp[24110:24155]), o); w[24110:24155] = o.raw[:45]
        if not frozen: struct.pack_into('<I', w, 23496 + 4, 0x12345678)
        if emu.read(TP, 0x9000) != bytes(w) or ev != ([] if frozen else ['interp']) or emu.read(Q, 4096) != q: bad('defog', mode, r, frozen, ev)
    elif which == 3:
        b = bytearray(rb(0x3000)); s = rnd.choice([0, 1, 127, 128, 129, 255, r]); on = rnd.choice([0, 1, 1, 1, 2])
        struct.pack_into('<HH', b, 10840, on, s)
        for i in range(201): struct.pack_into('<H', b, 2736 + 2 * i, rnd.randrange(8192))
        emu.write(info, bytes(b)); emu.write(emu.addr('tmoInfo'), struct.pack('<I', info)); emu.call(emu.addr('tisp_tmo_drc_ctrl'), 0)
        o = ctypes.create_string_buffer(bytes(b), 0x3000)
        if on == 1: lib.drc(o)
        if emu.read(info, 0x3000) != o.raw[:0x3000]: bad('drc', on, s)
    else:
        b = bytearray(rb(0x3000)); emu.write(info, bytes(b)); emu.write(emu.addr('tmoInfo'), struct.pack('<I', info))
        ev.clear(); emu.call(emu.addr('tisp_tmo_api_strength_ctrl'), 0, eff); struct.pack_into('<HH', b, 10840, 1, eff)
        if emu.read(info, 0x3000) != bytes(b) or ev != ['ramy']: bad('strength', eff, ev)
print('t33_ratio_2539: %d states, %d fails' % (a.n, fails))
sys.exit(1 if fails else 0)
