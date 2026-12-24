"""Randomised inputs for side-effect-free helpers (vendor vs ours)."""
import os
import random
import sys
import struct
from emu import HEAP, SP0, u32

# name: argument kinds
#   u32/s32: random width; u8; sh: 0..31; n16: 0..16; i16: signed 16
#   t16:<len>/t32:<len>: pointer to a sorted random table of that many
#   (x,y) entries (len given by the next 'len' argument when 'L')
PURE = {
    'leading_one_position': ['u32'],
    'math_log2': ['u32', 'n16', 'n16'],
    'log2_int_to_fixed': ['u32', 'n16', 'n16'],
    # mostly in-domain values (integer part <= 30 - output precision) and
    # small negative ones (exposure differences), plus random words
    'math_exp2': ['exp2'],
    'sqrt32': ['u32'],
    'sqrt16': ['i16'],
    'log16': ['u32'],
    'solving_lin_equation_a': ['s32', 's32', 's32', 's32', 'n16'],
    'div_fixed': ['s32', 's32', 'n16'],
    'apical_cosine': ['s32'],
    'apical_sine': ['s32'],
    'interpl': ['s32', 's32', 's32', 's32', 's32'],
    'calc_modulation_u16': ['u16', 'mod16', 'L'],
    'calc_modulation_u32': ['u32', 'mod32', 'L'],
    'calc_equidistant_modulation_u16': ['u16', 'tab16', 'L'],
    'calc_equidistant_modulation_u32': ['u32', 'tab32', 'L'],
    'calc_inv_equidistant_modulation_u32': ['u32', 'tab32s', 'L'],
}


def rnd(kind, r):
    if kind in ('u32', 's32'):
        return r.getrandbits(r.randint(0, 32))
    if kind == 'u16':
        return r.getrandbits(r.randint(0, 16))
    if kind == 'u8':
        return r.getrandbits(8)
    if kind == 'sh':
        return r.randint(0, 31)
    if kind == 'n16':
        return r.randint(0, 16)
    if kind == 'i16':
        return u32(r.randint(-32768, 32767))
    raise Exception(kind)


def make_args(m, kinds, r):
    args, n = [], r.randint(1, 12)
    p = HEAP + 0x1000
    if kinds == ['exp2']:
        ip, op = r.randint(0, 16), r.randint(0, 16)
        k = r.randint(0, 2)
        if k == 0:
            v = (r.randint(0, 30 - op) << ip) | r.getrandbits(ip)
        elif k == 1:
            v = u32(-r.getrandbits(ip + 4))
        else:
            v = r.getrandbits(32)
        return [v, ip, op]
    for k in kinds:
        if k == 'L':
            args.append(n)
        elif k in ('mod16', 'mod32', 'tab16', 'tab32', 'tab32s'):
            w = 2 if k.endswith('16') else 4
            mx = (1 << (8 * w)) - 1
            if k.startswith('mod'):
                xs = sorted(r.sample(range(0, mx), n)) if n < mx else list(range(n))
                ys = [r.getrandbits(r.randint(1, 8 * w)) for _ in range(n)]
                data = b''.join(struct.pack('<HH' if w == 2 else '<II', x, y) for x, y in zip(xs, ys))
            else:
                ys = [r.getrandbits(r.randint(1, 8 * w)) for _ in range(n)]
                if k == 'tab32s':
                    ys.sort()
                data = struct.pack('<%d%s' % (n, 'H' if w == 2 else 'I'), *ys)
            m.uc.mem_write(p, data)
            args.append(p)
            p += 0x400
        else:
            args.append(rnd(k, r))
    return args


def fuzz(m, names, n=3000, seed=1):
    out = {}
    for name in names:
        if name not in m.V.sym or name not in m.O.sym:
            continue
        r = random.Random(seed)
        kinds = PURE[name]
        bad = []
        for i in range(n):
            args = make_args(m, kinds, r)
            a = m.call(m.V.sym[name][0], args, sp=SP0)[0]
            fa = m.fault
            b = m.call(m.O.sym[name][0], args, sp=SP0)[0]
            fb = m.fault
            if a != b or fa != fb:
                bad.append((args, a, b, fa, fb))
        out[name] = (n, bad)
    return out


def api_names(m):
    """small API accessors system_*(ctx, value, dir, *ret) (<= 0x3c bytes)"""
    return sorted(n for n, (a, s, t) in m.V.sym.items()
                  if t == 'F' and n.startswith('system_') and 0x18 <= s <= 0x3c
                  and n in m.O.sym and n not in ('system_isp_read_32', 'system_isp_read_16',
                                                  'system_isp_read_8', 'system_isp_write_32',
                                                  'system_isp_write_16', 'system_isp_write_8'))


def fuzz_api(m, n=200, seed=2):
    """value/direction/ret/stab behaviour of the API accessors"""
    stab = m.V.sym['stab'][0]
    ssz = m.V.sym['stab'][1]
    retp = HEAP + 0x800
    out = {}
    for name in api_names(m):
        r = random.Random(seed)
        bad = []
        for i in range(n):
            st = bytes(r.getrandbits(8) for _ in range(ssz))
            val = r.getrandbits(32)
            d = r.choice((0, 1, 1, 0, 2, 255, r.getrandbits(32)))
            res = []
            for img in (m.V, m.O):
                m.uc.mem_write(stab, st)
                m.w32(retp, 0xdeadbeef)
                v0 = m.call(img.sym[name][0], (0, val, d, retp), sp=SP0)[0]
                res.append((v0, m.r32(retp), bytes(m.uc.mem_read(stab, ssz)), m.fault))
            if res[0] != res[1]:
                (a, ra, sa, fa), (b, rb, sb, fb) = res
                diff = [k for k in range(ssz) if sa[k] != sb[k]]
                bad.append(([0, val, d, retp], 'ret V=0x%x O=0x%x *ret V=0x%x O=0x%x stab bytes %s%s' % (
                    a, b, ra, rb, diff[:4], (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
        out[name] = (n, bad)
    return out


# sensor bus sample functions (apical_sbus_i2c / apical_sbus_spi):
# (bus, addr[, sample], sample_size); the transfers end in the environment
# stubs I2C_write/I2C_read/spi_rw32/spi_rw48, whose arguments and buffers
# are logged
SBUS = ('i2c_io_read_sample', 'i2c_io_write_sample', 'spi_io_read_sample', 'spi_io_write_sample')
SBUS_BITS = (1, 2, 8, 0x10, 0x20, 0x400, 0x1000, 0x2000, 0x4000, 0x8000, 0x10000)


def fuzz_sbus(m, n=3000, seed=3):
    """bus mode flags x lock state x sample size: same transfers (order,
    arguments, buffer bytes, interrupt bracketing) and same read result"""
    bus, lock = HEAP + 0x2000, HEAP + 0x2040
    env = m.env
    keep = env.io_ret, env.i2c_ret, env.i2c_data
    out = {}
    for name in SBUS:
        if name not in m.V.sym or name not in m.O.sym:
            continue
        r = random.Random(seed)
        rd = '_read_' in name
        bad = []
        for i in range(n):
            mask = sum(b for b in SBUS_BITS if r.random() < 0.4)
            if r.random() < 0.1:
                mask |= r.getrandbits(32)
            words = (mask, r.getrandbits(8) | (r.getrandbits(24) << 8), r.getrandbits(32),
                     r.choice((0, lock)))
            lockw = (r.getrandbits(32), r.choice((0, 0, 1, r.getrandbits(32))))
            addr = r.getrandbits(r.randint(0, 32))
            sample = r.getrandbits(r.randint(0, 32))
            size = r.choice((1, 2, 4, 4, 1, 2, 0, 3))
            args = [bus, addr, size] if rd else [bus, addr, sample, size]
            env.io_ret = r.choice((r.getrandbits(32), r.getrandbits(32), 0xffffffff, 0))
            env.i2c_ret = (r.choice((0, 0, 0, 1)), r.choice((0, 0, 0, 2)))
            env.i2c_data = bytes(r.getrandbits(8) for _ in range(8))
            res = []
            for img in (m.V, m.O):
                for k, w in enumerate(words):
                    m.w32(bus + 4 * k, w)
                m.w32(lock, lockw[0])
                m.w32(lock + 4, lockw[1])
                env.log = []
                v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                res.append((v0 if rd else 0, env.log, m.fault))
            if res[0] != res[1]:
                (a, la, fa), (b, lb, fb) = res
                k = 0
                while k < min(len(la), len(lb)) and la[k] == lb[k]:
                    k += 1
                bad.append((args, 'mask=0x%x lock=%s ret V=0x%x O=0x%x calls V=%s O=%s%s' % (
                    mask, 'none' if not words[3] else hex(lockw[1]), a, b, la[k:k + 2], lb[k:k + 2],
                    (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
        out[name] = (n, bad)
    env.log = []
    env.io_ret, env.i2c_ret, env.i2c_data = keep
    return out


# crop/scaler FSM: _update_fr/_update_ds/_update_ds2 (fsm) and the window
# API handlers (ctx, value, direction, *ret), on a private ISP context
CROP_UPDATE = ('_update_fr', '_update_ds', '_update_ds2', 'crop_resolution_changed')
CROP_API = ('image_resize_enable', 'image_resize_width', 'image_resize_height',
            'image_crop_xoffset', 'image_crop_yoffset')
CTX_SIZE, CROP_OFF, CROP_SIZE = 0x2fb8, 0x14a0, 0x48


def fuzz_crop(m, n=3000, seed=4):
    """random window/scaler settings and sensor sizes (incl. > 2047 and
    the 0xffff defaults): same register writes, same FSM contents, same
    events; API handlers: same status, answer and context bytes"""
    fw, retp = HEAP + 0x4000, HEAP + 0x800
    ctx = fw + 0x18
    env = m.env
    regs0 = bytes(env.regs)
    out = {}

    def dim(r):
        k = r.random()
        if k < 0.15:
            return r.choice((0, 1, 0xffff, 0x7fff, 0x8000, 0x800, 0x1000, 0xfff))
        if k < 0.75:
            return r.randint(1, 2600)
        return r.getrandbits(16)

    for name in CROP_UPDATE + CROP_API:
        if name not in m.V.sym or name not in m.O.sym:
            continue
        r = random.Random(seed)
        bad = []
        for i in range(n):
            mem = bytearray(0x18 + CTX_SIZE)
            struct.pack_into('<I', mem, 0x18 + 4, fw)                   # ctx->fw
            struct.pack_into('<HH', mem, 0x18 + 0x52, r.randint(1, 2600) if r.random() < 0.9 else dim(r),
                             r.randint(1, 2600) if r.random() < 0.9 else dim(r))
            # event queue: empty loop buffer over event_queue_data
            struct.pack_into('<iiii', mem, 0x18 + 0x2ea4, 0, 0, ctx + 0x2eb4, 0x100)
            c = 0x18 + CROP_OFF
            struct.pack_into('<Iii', mem, c, ctx, 2, 0)
            for off in range(0x10, CROP_SIZE - 2, 2):
                struct.pack_into('<H', mem, c + off, dim(r))
            for off in (0x10, 0x1e, 0x28, 0x32, 0x3c):                 # enables
                mem[c + off] = r.choice((0, 1, 1, 1, r.getrandbits(8)))
            rr = bytes(r.getrandbits(8) for _ in range(0x800))
            if name in CROP_API:
                win = r.choice((0x13, 0x14, 0x15, 0x16, 0x17, 0x12, 0x18, r.getrandbits(16)))
                low = r.choice((0xc, 0xd, r.getrandbits(16)))
                args = [ctx, (win << 16) | low, r.choice((0, 1, 0, 1, 2, 255)), retp]
            else:
                args = [ctx + CROP_OFF]
            res = []
            for img in (m.V, m.O):
                m.uc.mem_write(fw, bytes(mem))
                env.regs[:] = regs0
                env.regs[0:0x800] = rr
                m.w32(retp, 0xdeadbeef)
                env.log = []
                v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                res.append((v0 if name in CROP_API else 0, m.r32(retp), env.log,
                            bytes(m.uc.mem_read(fw, len(mem))), bytes(env.regs[0:0x800]), bool(m.fault)))
            if res[0] != res[1]:
                (a, ra, la, ma, ga, fa), (b, rb, lb, mb, gb, fb) = res
                k = 0
                while k < min(len(la), len(lb)) and la[k] == lb[k]:
                    k += 1
                dm = [hex(x - 0x18) for x in range(len(mem)) if ma[x] != mb[x]][:6]
                w = struct.unpack_from('<HH', mem, 0x18 + 0x52)
                f = ' '.join('%x' % x for x in struct.unpack_from('<28H', mem, c + 0x10))
                bad.append((args, 'src=%dx%d crop+0x10=[%s] ret V=0x%x O=0x%x *ret V=0x%x O=0x%x log@%d V=%s O=%s ctx bytes %s%s' % (
                    w[0], w[1], f, a, b, ra, rb, k, la[k:k + 1], lb[k:k + 1], dm,
                    (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
        out[name] = (n, bad)
    env.regs[:] = regs0
    env.log = []
    return out


# AE / AWB ROI (openimp #1948): the four ROI bytes over the full u32 range
# (left edge >= 0x80 sets bit 31: stock shifts it out with srl), random flip
# flags and zone grid.  Same status, answer, context bytes, register writes.
ROI_FN = ('ae_roi.part.1', 'awb_roi.part.2')


def fuzz_roi(m, n=600, seed=11):
    fw, retp = HEAP + 0x4000, HEAP + 0x800
    ctx = fw + 0x18
    env = m.env
    regs0 = bytes(env.regs)
    out = {}
    for name in ROI_FN:
        if name not in m.V.sym or name not in m.O.sym:
            continue
        r = random.Random(seed)
        bad = []
        for i in range(n):
            mem = bytearray(0x18 + CTX_SIZE)
            mem[0x12] = r.choice((0, 0, 1, r.getrandbits(8)))          # fw->hflip
            mem[0x14] = r.choice((0, 0, 1, r.getrandbits(8)))          # fw->vflip
            struct.pack_into('<I', mem, 0x18 + 4, fw)                   # ctx->fw
            k = r.random()
            if k < 0.5:                                                 # ordered box, left edge often >= 0x80
                x0 = r.choice((r.randint(0x80, 0xfe), r.randint(0, 0xfe)))
                x1 = r.randint(x0, 0xff)
                y0 = r.randint(0, 0xfe)
                y1 = r.randint(y0, 0xff)
                roi = (x0 << 24) | (y0 << 16) | (x1 << 8) | y1
            elif k < 0.6:
                roi = r.choice((0x90a0f0f0, 0x80808181, 0xff00ffff, 0x7f00ffff, 0xfefefefe, 0x8000ff01))
            else:
                roi = r.getrandbits(32)
            grid = (r.choice((33, 15, 1, 0, r.randint(0, 40))) << 8) | r.choice((33, 15, 1, 0, r.randint(0, 40)))
            rr = bytes(r.getrandbits(8) for _ in range(0x1000))
            g830 = struct.pack('<I', grid | (r.getrandbits(16) << 16))
            args = [ctx, roi, retp]
            res = []
            for img in (m.V, m.O):
                m.uc.mem_write(fw, bytes(mem))
                env.regs[:] = regs0
                env.regs[0x1e00:0x2e00] = rr
                env.regs[0x830:0x834] = g830                              # AE zone grid
                env.regs[0x870:0x874] = g830                              # AWB zone grid
                m.w32(retp, 0xdeadbeef)
                env.log = []
                v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                res.append((v0, m.r32(retp), env.log, bytes(m.uc.mem_read(fw, len(mem))),
                            bytes(env.regs[0x1e00:0x2e00]), bool(m.fault)))
            if res[0] != res[1]:
                (a, ra, la, ma, ga, fa), (b, rb, lb, mb, gb, fb) = res
                dm = [hex(x - 0x18) for x in range(len(mem)) if ma[x] != mb[x]][:6]
                dg = [hex(0x1e00 + x) for x in range(len(ga)) if ga[x] != gb[x]][:6]
                bad.append((args, 'grid=0x%x ret V=0x%x O=0x%x *ret V=0x%x O=0x%x writes V=%d O=%d ctx bytes %s regs %s%s' % (
                    grid, a, b, ra, rb, len(la), len(lb), dm, dg, (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
        out[name] = (n, bad)
    env.regs[:] = regs0
    env.log = []
    return out


# DIS family + register_value (openimp #564-#569): private contexts, random
# register words (grid size reg 0x908, statistics bank 0x8000+0x570*4).
# Same return, same private memory, same register writes / events.
def _cb(m):
    return m.stub_by_name['cb_read_black']          # logs ('CB', 'read_black', addr, sample), returns 0


DIS_FN = ('dis_update_stats', 'dis_update_settings', 'validate_motion_vectors', 'register_value')   # register_value (#568): callback at +0x10 is zero here


def fuzz_dis(m, n=3000, seed=6):
    m.V.sbus_cb = _cb(m)
    fw, retp = HEAP + 0x4000, HEAP + 0x800
    ctx = fw + 0x18
    fsm, filt, blk, api = HEAP + 0x20000, HEAP + 0x22000, HEAP + 0x24000, HEAP + 0x30000
    SZ = {'fsm': 0x2000, 'filt': 0x100, 'blk': 0x1000, 'api': 0x1800}
    env = m.env
    regs0 = bytes(env.regs)
    keep = env.io_ret, env.i2c_ret, env.i2c_data
    out = {}
    for name in DIS_FN:
        if name not in m.V.sym or name not in m.O.sym:
            continue
        r = random.Random(seed)
        bad = []
        for i in range(n):
            if os.environ.get('FUZZDBG'):
                print('fuzz_dis', name, i, file=sys.stderr, flush=True)
            mem = {}
            fw_mem = bytearray(0x18 + 0x2fb8)
            struct.pack_into('<I', fw_mem, 0x18 + 4, fw)
            struct.pack_into('<iiii', fw_mem, 0x18 + 0x2ea4, 0, 0, ctx + 0x2eb4, 0x100)
            mem[fw] = bytes(fw_mem)
            rr = bytearray(r.getrandbits(8) for _ in range(0x1000))
            gridw = r.choice((r.getrandbits(32), (r.randint(0, 9) << 8) | r.randint(0, 9)))
            rr[0x908:0x90c] = struct.pack('<I', gridw)
            env.io_ret = r.getrandbits(32)
            env.i2c_ret = (r.choice((0, 0, 1)), r.choice((0, 0, 2)))
            env.i2c_data = bytes(r.getrandbits(8) for _ in range(8))
            if name == 'dis_update_stats':
                f = bytearray(r.getrandbits(8) for _ in range(SZ['fsm']))
                struct.pack_into('<IIII', f, 0, ctx, r.getrandbits(32), r.getrandbits(32), 0)
                struct.pack_into('<iii', f, 32, r.choice((0, 0, 1)), r.randint(0, 50), r.choice((0, 8, 64, 100)))
                mem[fsm] = bytes(f)
                args = [fsm]
            elif name == 'dis_update_settings':
                f = bytearray(r.getrandbits(8) for _ in range(SZ['fsm']))
                struct.pack_into('<I', f, 0x10, r.choice((0, filt, filt)))
                struct.pack_into('<ii', f, 0x14, r.randint(0, 9), r.randint(0, 9))
                struct.pack_into('<I', f, 0x1840, r.choice((1, 1, 1, 0, 2)))
                mem[fsm] = bytes(f)
                mem[filt] = bytes(r.getrandbits(8) for _ in range(SZ['filt']))
                args = [r.choice((fsm, fsm, fsm, 0))]
            elif name == 'validate_motion_vectors':
                cols, rows = r.randint(0, 6), r.randint(0, 6)
                b = bytearray(r.getrandbits(8) for _ in range(SZ['blk']))
                for k in range(0, len(b) - 24, 4):
                    struct.pack_into('<i', b, k, r.randint(0, 100))   # (-1 would divide by zero in validate_complexity_test)
                mem[blk] = bytes(b)
                args = [r.choice((fsm, fsm, fsm, 0)), r.choice((blk, blk, blk, 0)), cols, rows]
            else:
                a = bytearray(r.getrandbits(8) for _ in range(SZ['api']))
                rid = r.choice((0x5d, 0x5e, 0x5b, 0x5d, 0x5e, 0x5b, r.getrandbits(16)))
                struct.pack_into('<IH', a, 0x1500, r.getrandbits(32), r.choice((8, 16, 8, 16) if os.environ.get('FUZZ_SBUS_REAL') else (8, 16, 8, 16, 32, r.getrandbits(16))))   # all sizes since #584 (FUZZ_SBUS_REAL=1: 8/16 only)
                struct.pack_into('<H', a, 0x1506, rid)
                for off in (0x150c, 0x1c, 0x34):
                    if not os.environ.get('FUZZ_SBUS_REAL'):   # all bus flag bits (default since #584 was fixed)
                        mask = sum(bt for bt in SBUS_BITS if r.random() < 0.4)
                    else:       # flag combinations of the real sensor buses (enabled, callback path, 0x8000 address doubling)
                        mask = int(os.environ['FUZZ_MASK'], 0) if os.environ.get('FUZZ_MASK') else 0x21 | (0x2 if r.random() < 0.3 else 0)
                    a[off:off + 0x40] = bytes(0x40)
                    # callbacks at +0x10/+0x14: a shared environment callback stub (logged)
                    struct.pack_into('<IIIIII', a, off, mask | (r.getrandbits(1) << 15), r.getrandbits(32), r.getrandbits(32), 0,
                                     m.V.sbus_cb, m.V.sbus_cb)
                mem[api] = bytes(a)
                args = [api, r.getrandbits(r.choice((8, 16, 32, 32))), r.choice((0, 1, 2, 0, 1, 255)), retp]
            if os.environ.get('FUZZDBG') and name == 'register_value':
                print('args', [hex(x) for x in args], 'rid', hex(struct.unpack_from('<H', mem[api], 0x1506)[0]), [hex(x) for x in struct.unpack_from('<IIIIII', mem[api], 0x150c)], [hex(x) for x in struct.unpack_from('<IIIIII', mem[api], 0x1c)], file=sys.stderr, flush=True)
            res = []
            for img in (m.V, m.O):
                for a0, b in mem.items():
                    m.uc.mem_write(a0, b)
                env.regs[:] = regs0
                env.regs[0:0x1000] = rr
                env.regs[0x9000:0xa000] = rr[0x800:0x1000] * 2   # DIS statistics bank
                m.w32(retp, 0xdeadbeef)
                env.log = []
                v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                res.append((v0, m.r32(retp), env.log,
                            tuple(bytes(m.uc.mem_read(a0, len(b))) for a0, b in mem.items()),
                            bytes(env.regs[0:0x1000]), bool(m.fault)))
            if res[0] != res[1]:
                (a, ra, la, ma, ga, fa), (b, rb, lb, mb, gb, fb) = res
                k = 0
                while k < min(len(la), len(lb)) and la[k] == lb[k]:
                    k += 1
                dm = [(j, hex(x)) for j, (p, q) in enumerate(zip(ma, mb)) for x in range(len(p)) if p[x] != q[x]][:4]
                bad.append((args, 'ret V=0x%x O=0x%x *ret V=0x%x O=0x%x log@%d V=%s O=%s mem(buf,off) %s%s' % (
                    a, b, ra, rb, k, la[k:k + 1], lb[k:k + 1], dm,
                    (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
        out[name] = (n, bad)
    env.regs[:] = regs0
    env.log = []
    env.io_ret, env.i2c_ret, env.i2c_data = keep
    return out


# sharpening (openimp #567) and its histogram reader (au_read_histogram): the
# firmware context is private (ctx at fw + 0x18, sharpening FSM at +0x1014)
SHARP_OFF = 0x1014


def _sharp_mem(r, ctx, fw):
    mem = bytearray(r.getrandbits(8) for _ in range(0x18 + 0x2fb8))
    struct.pack_into('<I', mem, 0x18 + 4, fw)
    f = 0x18 + SHARP_OFF
    struct.pack_into('<I', mem, f, ctx)                              # fsm->isp
    mem[f + 0x4c] = r.choice((0x2e, 0x2e, 0x2e, 0x2d, r.getrandbits(8)))   # mode
    if os.environ.get('FUZZMODE'):
        mem[f + 0x4c] = int(os.environ['FUZZMODE'], 0)
    mem[f + 0x4d] = r.randint(0, 40)
    for off in (0x50, 0x52, 0x54, 0x56):                             # thresholds (percent)
        struct.pack_into('<H', mem, f + off, r.choice((r.randint(0, 100), r.randint(0, 100), r.getrandbits(16))))
    # width/height: the vendor divides by 100*width/height and traps (teq) at
    # zero, ours returns -1 (kept as is, not fuzzed)
    nz = lambda: next(v for v in iter(lambda: r.choice((r.randint(1, 4000), r.getrandbits(32))), None)
                      if (v * 100) & 0xffffffff)
    struct.pack_into('<II', mem, f + 0x58, nz(), nz())
    mem[f + 0x4e] = r.randint(1, 255)
    mem[f + 0x66] = r.randint(4, 16)
    struct.pack_into('<I', mem, f + 0x464, r.choice((r.getrandbits(r.randint(8, 24)), 0)))   # histogram total
    struct.pack_into('<I', mem, 0x18 + 0x738, r.choice((r.randint(1, 5000), 1, r.getrandbits(32) | 1)))
    struct.pack_into('<I', mem, 0x18 + 0x338, r.getrandbits(r.randint(0, 20)))
    acc = 0
    for k in range(0x100):                                           # cumulative histogram source (bins at +0x33c)
        acc += r.getrandbits(r.randint(0, 12))
        struct.pack_into('<I', mem, 0x18 + 0x33c + 4 * k, acc if r.random() < 0.95 else r.getrandbits(32))
    mem[0x18 + 0x1524] = r.choice((0, 1, 2, 0, 1, 2, r.getrandbits(8)))   # WDR index
    return mem, f


def _fuzz_sharp_one(m, names, hist_stub, n, seed):
    fw = HEAP + 0x4000
    ctx = fw + 0x18
    env = m.env
    regs0 = bytes(env.regs)
    stab = m.V.sym['stab'][0]
    ssz = m.V.sym['stab'][1]
    out = {}
    hid = None
    if hist_stub:
        # HISTSTUB=1: run the VENDOR machine code of au_read_histogram
        # (position independent, 22 instructions) in place of ours, to
        # isolate sharpening_update (was needed until #583 was fixed)
        va, vs, _ = m.V.sym['au_read_histogram']
        oa, osz, _ = m.O.sym['au_read_histogram']
        assert vs <= osz, (vs, osz)
        saved = bytes(m.uc.mem_read(oa, vs))
        m.uc.mem_write(oa, bytes(m.uc.mem_read(va, vs)))
        hid = (oa, saved)
    try:
        for name in names:
            if name not in m.V.sym or name not in m.O.sym:
                continue
            r = random.Random(seed)
            bad = []
            for i in range(n):
                mem, f = _sharp_mem(r, ctx, fw)
                st = bytes(r.getrandbits(8) for _ in range(ssz))
                rr = bytes(r.getrandbits(8) for _ in range(0x800))
                args = [ctx + SHARP_OFF]
                res = []
                for img in (m.V, m.O):
                    if os.environ.get('FUZZDBG'):
                        print('params', [hex(x) for x in struct.unpack_from('<IIII', mem, f + 0x50)], [hex(x) for x in struct.unpack_from('<III', mem, f + 0x58)], hex(mem[f+0x4d]), hex(mem[f+0x4e]), hex(mem[f+0x66]), hex(mem[0x18+0x1524]), file=sys.stderr, flush=True)
                        print('sharp', name, i, ('V' if img is m.V else 'O'), hex(mem[f + 0x4c]), file=sys.stderr, flush=True)
                    m.uc.mem_write(fw, bytes(mem))
                    m.uc.mem_write(stab, st)
                    env.regs[:] = regs0
                    env.regs[0:0x800] = rr
                    env.log = []
                    v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                    cm = bytearray(m.uc.mem_read(fw, len(mem)))
                    res.append((v0, env.log, bytes(cm), bytes(m.uc.mem_read(stab, ssz)),
                                bytes(env.regs[0:0x800]), m.fault))
                if res[0][:5] != res[1][:5] or bool(res[0][5]) != bool(res[1][5]):
                    (a, la, ma, sa, ga, fa), (b, lb, mb, sb, gb, fb) = res
                    k = 0
                    while k < min(len(la), len(lb)) and la[k] == lb[k]:
                        k += 1
                    dm = [hex(x - 0x18) for x in range(len(mem)) if ma[x] != mb[x]][:6]
                    dr = [hex(x) for x in range(0x800) if ga[x] != gb[x]][:6]
                    bad.append((args, 'mode=0x%x ret V=0x%x O=0x%x log@%d ctx bytes %s regs %s stab %s%s' % (
                        mem[f + 0x4c], a, b, k, dm, dr, [x for x in range(ssz) if sa[x] != sb[x]][:4],
                        (' fault V=%s O=%s' % (fa, fb)) if fa or fb else '')))
            out[name] = (n, bad)
    finally:
        if hid is not None:
            m.uc.mem_write(hid[0], hid[1])
        env.regs[:] = regs0
        env.log = []
    return out


def fuzz_sharp(m, n=3000, seed=7):
    """sharpening_update incl. its histogram reader (HISTSTUB=1: vendor au_read_histogram on both sides)"""
    return _fuzz_sharp_one(m, ('sharpening_update',), bool(os.environ.get('HISTSTUB')), n, seed)


def fuzz_hist(m, n=300, seed=8):
    """au_read_histogram unmodified, both sides (#583 stride/endless loop)"""
    out = _fuzz_sharp_one(m, ('au_read_histogram',), False, n, seed)
    return out


# exposure target / exposure ratio (openimp #594, #595): private cmos / AE
# FSMs on a private ISP context; the exposure tuning table 0x92 (per WDR
# mode, words 3..5: histogram ratio scale, ratio damping, target jump) is
# randomised in the loaded calibration and restored afterwards
EXP_FN = ('cmos_set_exposure_target', 'ae_calculate_exposure_ratio')


def fuzz_exp(m, n=3000, seed=9):
    fw = HEAP + 0x4000
    ctx = fw + 0x18
    fsm = HEAP + 0x20000
    stab, ssz = m.V.sym['stab'][0], m.V.sym['stab'][1]
    tbl = {}
    for mode in (0, 1, 2):
        idx = m.call(m.V.sym['_GET_HDR_TABLE_INDEX'][0], [0x92, mode], sp=SP0)[0]
        tbl[mode] = m.call(m.V.sym['_GET_UINT_PTR'][0], [idx], sp=SP0)[0]
    saved = {t: bytes(m.uc.mem_read(t, 0x18)) for t in set(tbl.values())}
    pick = lambda r, bits: r.choice((r.getrandbits(bits), r.randint(0, 64), r.getrandbits(32)))
    out = {}
    try:
        for name in EXP_FN:
            if name not in m.V.sym or name not in m.O.sym:
                continue
            r = random.Random(seed)
            bad = []
            for i in range(n):
                mode = r.choice((0, 0, 1, 2))
                c = bytearray(0x18 + 0x2fb8)
                struct.pack_into('<I', c, 0x18 + 4, fw)
                c[0x18 + 0x1524] = mode                                   # general.wdr_mode
                c[0x18 + 0x2fc] = r.choice((0, 0, 0, 0, 1))               # defect_pixel.field_14 (cmos: skip)
                f = bytearray(r.getrandbits(8) for _ in range(0x440))
                struct.pack_into('<I', f, 0, ctx)
                t = bytearray(saved[tbl[mode]])
                if name == 'cmos_set_exposure_target':
                    cur = pick(r, 20)
                    struct.pack_into('<I', f, 0x1c, cur)                  # exposure_log2
                    tgt = r.choice((u32(cur + r.randint(-0x4000, 0x4000)), pick(r, 20)))
                    struct.pack_into('<I', t, 0x14, pick(r, 16))         # target_jump
                    args = [fsm, tgt, r.choice((r.randint(0, 0x500), r.getrandbits(32)))]
                else:
                    hist = [r.getrandbits(r.randint(0, 16)) for _ in range(256)]
                    total = sum(hist)
                    if total == 0:
                        hist[0], total = 1, 1
                    for k, v in enumerate(hist):
                        struct.pack_into('<I', f, 0x30 + 4 * k, v)
                    struct.pack_into('<I', f, 0x430, total)               # hist_total
                    struct.pack_into('<I', f, 0x2c, r.getrandbits(r.randint(0, 24)))   # filter state
                    struct.pack_into('<II', t, 0xc, r.randint(0, 255), r.choice((0, 1, r.randint(1, 16), r.getrandbits(8))))
                    args = [fsm]
                st = bytearray(r.getrandbits(8) for _ in range(ssz))
                st[2] = r.choice((0, 0, 0, 1))                            # global_manual_exposure_ratio
                res = []
                for img in (m.V, m.O):
                    m.uc.mem_write(fw, bytes(c))
                    m.uc.mem_write(fsm, bytes(f))
                    m.uc.mem_write(tbl[mode], bytes(t))
                    m.uc.mem_write(stab, bytes(st))
                    v0 = m.call(img.sym[name][0], args, sp=SP0)[0]
                    res.append((v0, bytes(m.uc.mem_read(fsm, len(f))), bytes(m.uc.mem_read(fw, len(c))),
                                bytes(m.uc.mem_read(stab, ssz)), bool(m.fault)))
                if res[0][1:] != res[1][1:] or (name == 'ae_calculate_exposure_ratio' and res[0][0] != res[1][0]):
                    (a, fa, ca, sa, xa), (b, fb, cb, sb, xb) = res
                    df = [(hex(x), hex(fa[x]), hex(fb[x])) for x in range(len(f)) if fa[x] != fb[x]][:4]
                    bad.append((args, 'mode=%d ret V=0x%x O=0x%x fsm %s ctx %s stab %s fault V=%s O=%s' % (
                        mode, a, b, df, [hex(x - 0x18) for x in range(len(c)) if ca[x] != cb[x]][:4],
                        [x for x in range(ssz) if sa[x] != sb[x]][:4], xa, xb)))
            out[name] = (n, bad)
    finally:
        for a0, b in saved.items():
            m.uc.mem_write(a0, b)
    return out
