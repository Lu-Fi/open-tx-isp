#!/usr/bin/env python3
"""openimp #1940: the sensor callbacks of driver/t20/input/sensor_ctrl.c behave like the stock T20 / T10 module.

  t20_sensor_ctrl_1940.py [--mutate] [--obj sensor-drv.o] [--freeze]

Runs every callback in Unicorn (tools/ko_emu/ko_emu.py) on edge and random states and records the return value, every
memory change (core, attributes, control table, message queue) and every call out with its arguments.  The digests in
STOCK are those of the stock instructions (tx-isp-t20.ko 0x14370..0x14934, tx-isp-t10.ko 0x13bf0..0x141b4); with
T20_OEM_KO / T10_OEM_KO the stock modules run too and must give the same digests.  --obj also runs a kernel-built
object.  Our own parts (stale registers, new core at every probe) are checked separately.  Needs T10_CC (a
mipsel-linux-gcc) and python3 unicorn + pyelftools, else SKIP.
"""
import hashlib, os, random, struct, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(H)
SRC = R + '/driver/t20/input/sensor_ctrl.c'
sys.path.insert(0, R + '/tools/ko_emu')
CC = os.environ.get('T10_CC') or os.environ.get('T20FW_MIPS_CC') or ''
STRICT = os.environ.get('T40_ORACLE_STRICT')
try:
    from ko_emu import KoEmu
    from unicorn.mips_const import UC_MIPS_REG_A0 as A0, UC_MIPS_REG_A1 as A1, UC_MIPS_REG_A2 as A2
except ImportError:
    KoEmu = None

STOCK = {
    'sensor_init': '92dfd45d2be36101',
    'sensor_hw_reset_disable': '41646ea2d5350017',
    'sensor_hw_reset_enable': '0cb002183ddd2458',
    'sensor_alloc_analog_gain': 'f0e5a6dfe714cda3',
    'sensor_alloc_digital_gain': '128a9ef2a948d64d',
    'sensor_alloc_integration_time': '2b209c13d37eb261',
    'sensor_set_integration_time': '7c7c87e6ffd154bd',
    'sensor_start_changes': '29013140742e1e29',
    'sensor_end_changes': '343ac89fe20af0fc',
    'sensor_set_analog_gain': 'ee58e69679e2ecce',
    'sensor_set_digital_gain': 'e1888dadf0c629b1',
    'sensor_get_normal_fps': 'cdb74a4d4a600ddf',
    'sensor_read_black_pedestal': 'e316be8ab3a8bbcd',
    'sensor_set_mode': '3bba114a48757c0b',
    'sensor_set_wdr_mode': '9c482f416b4e6248',
    'sensor_fps_control': 'c029b68478533603',
    'sensor_get_id': 'a5a3666e3d4a75bd',
    'sensor_disable_isp': '545ee369bbd6c674',
    'sensor_get_lines_per_second': '093d4856d88b82f7',
}
CORE, ATTR, V4L2, CTRL, BUF, TRAP = 0x200, 0x90, 0x40, 0xa8, 0x40, 0x100
TABLE = ('hw_reset_disable hw_reset_enable alloc_analog_gain alloc_digital_gain alloc_integration_time '
         'set_integration_time start_changes end_changes set_analog_gain set_digital_gain get_normal_fps '
         'read_black_pedestal set_mode set_wdr_mode fps_control get_id disable_isp get_lines_per_second').split()
RET = {'alloc_analog_gain', 'alloc_digital_gain', 'get_normal_fps', 'read_black_pedestal', 'fps_control', 'get_id',
       'get_lines_per_second'}                                # the others return void: v0 is not looked at


class Unit:
    """One module or object, with the same guest addresses for the test data in all of them."""
    def __init__(self, path, gap=0):
        self.e = e = KoEmu(path); self.log = []; self.gap = gap     # bytes our core has before the message queue
        g = lambda r: e.get_reg(r)
        def ext(name, fn):
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
            e.hle[name] = fn
        def rec(name, n, rv=0):
            def f(_):
                self.log.append((name,) + tuple(g(r) for r in (A0, A1, A2)[:n])); return rv
            return f
        ext('apical_sbus_i2c_init', rec('i2c_init', 1)); ext('apical_sbus_spi_init', rec('spi_init', 1))
        ext('printk', lambda _: (self.log.append(('printk', g(A2))), 0)[1])
        ext('_GET_USHORT_PTR', lambda _: 0x1000 + g(A0) * 8); ext('_GET_ROWS', lambda _: g(A0) ^ 0x55)
        ext('calc_modulation_u16', rec('modulation', 3, 0x5a5a))
        self.core, self.attr, self.v4l2, self.ctrl, self.buf, self.trap = [
            e.alloc(n) for n in (CORE + 16, ATTR, V4L2, CTRL, BUF, TRAP)]
        for i, (n, fn) in enumerate((('attr_again', self.alloc('again')), ('attr_dgain', self.alloc('dgain')), ('notify', self.notify))):
            e.stubname[self.trap + 0x10 * i] = n; e.hle[n] = fn
        self.holder = e.symaddr.get('ispcore')
        if self.holder is None:                               # stock: the unit's pointer is .bss + 0x1b90
            bss = [b for i, b in e.secbase.items() if e.secname[i] == '.bss'][0]; self.holder = bss + 7056

    def alloc(self, name):                                    # sensor allocator: code and granted gain from the request
        def f(e):
            g, shift, p = e.get_reg(A0), e.get_reg(A1), e.get_reg(A2)
            self.log.append((name, g, shift, e.read(p, 4)))
            e.write(p, struct.pack('<I', (g * 0x9e3779b1) & 0xffffffff)); return (g ^ 0x80001234) & 0xffffffff
        return f

    def notify(self, e):                                      # a sensor resize: the attributes change under the caller
        arg = struct.unpack('<I', e.read(e.get_reg(A2), 4))[0]
        self.log.append(('notify', e.get_reg(A0), e.get_reg(A1), struct.unpack('<3i', e.read(arg, 12))))
        a = bytearray(e.read(self.attr, ATTR))
        for o in list(range(104, 112)) + list(range(116, 122)): a[o] ^= 0x33
        e.write(self.attr, a); c = bytearray(e.read(self.core, CORE)); c[216] ^= 0x11; c[221] ^= 0x22
        e.write(self.core, c); return 0

    def run(self, fn, core, attr, ctrl, buf, args):
        e = self.e; gap = self.gap; self.log = []
        core = bytearray(core); attr = bytearray(attr)
        struct.pack_into('<I', core, 100, self.v4l2); struct.pack_into('<I', core, 264, self.attr)
        struct.pack_into('<2I', attr, 132, self.trap, self.trap + 0x10)
        e.write(self.core, core[:380] + b'\xa5' * gap + core[380:]); e.write(self.attr, attr); e.write(self.ctrl, ctrl); e.write(self.buf, buf)
        e.write(self.v4l2, b'\0' * 52 + struct.pack('<I', self.trap + 0x20) + b'\0' * 8)
        e.write(self.holder, struct.pack('<I', self.core))
        r = e.call(fn, *[self.__dict__[a] if isinstance(a, str) else a for a in args])
        if r.stop: raise SystemExit('%s stopped: %s' % (fn, r.stop))
        out = bytearray(e.read(self.ctrl, CTRL)); names = []
        for i in range(18 if fn == 'sensor_init' else 0):     # function pointers by name
            p = struct.unpack_from('<I', out, 96 + 4 * i)[0]
            names.append([n for n, a in e.symaddr.items() if a == p and '@' not in n and n.startswith('sensor_')] or p)
            struct.pack_into('<I', out, 96 + 4 * i, 0)
        core = e.read(self.core, CORE + gap)
        if core[380:380 + gap] != b'\xa5' * gap: raise SystemExit(fn + ' writes before the queue')
        return (r.v0 if fn[7:] in RET else None, core[:380] + core[380 + gap:], e.read(self.attr, ATTR), bytes(out), names,
                e.read(self.buf, BUF), self.log)


def cases(fn, n):
    """Deterministic states: random bytes with edges in the fields the function looks at."""
    rnd = random.Random('1940' + fn)
    for k in range(n):
        core, attr, ctrl, buf = (bytearray(rnd.getrandbits(8) for _ in range(m)) for m in (CORE, ATTR, CTRL, BUF))
        w = lambda: rnd.choice((0, 1, 0xffff, 0x10000, 0xffffffff, rnd.getrandbits(32), rnd.getrandbits(17)))
        struct.pack_into('<I', core, 276, rnd.choice((25, 30, 15, 12, rnd.randrange(65536))) << 16 |
                         rnd.choice((1, 2, 1001, rnd.randrange(1, 65536))))
        struct.pack_into('<I', attr, 8, rnd.choice((1, 2, 1, 2, 0, 3)))
        a = ('ctrl', w(), 'buf')
        if fn == 'sensor_alloc_integration_time':
            lo, hi = rnd.choice((0, 1, 4, 65535, rnd.randrange(2000))), rnd.choice((0, 1, 5, 65535, rnd.randrange(3000)))
            struct.pack_into('<2H', attr, 106, lo, hi)
            struct.pack_into('<H', buf, 0, max(0, min(65535, rnd.choice((lo, hi, rnd.randrange(65536))) + rnd.randrange(-2, 3))))
            a = ('buf', 'ctrl')
        elif fn.startswith('sensor_alloc'): a = (w(), 'buf')
        elif fn == 'sensor_init' or fn == 'sensor_get_normal_fps': a = ('ctrl',)
        elif fn == 'sensor_set_mode' or fn == 'sensor_set_wdr_mode': a = ('ctrl', rnd.choice((0, 1, 2, 3, 255)), 'buf')
        elif fn == 'sensor_read_black_pedestal': a = ('ctrl', rnd.choice((0, 1, 2, 3, 4, 5, -1, -2, 1 << 31, 1 << 16)), w())
        elif fn in SETTER:
            v = w() & (0xffff if 'integration' in fn else 0xffffffff); a = ('ctrl', v, 'buf')
            if k % 3 == 0: struct.pack_into('<I', attr, SETTER[fn][0], v)
        yield core, attr, ctrl, buf, a


SETTER = {'sensor_set_integration_time': (112, 2), 'sensor_set_analog_gain': (96, 0), 'sensor_set_digital_gain': (100, 1)}
FUNCS = ['sensor_init'] + ['sensor_' + t for t in TABLE]


def digests(u, n=200, ref=None):
    d = {}
    for fn in FUNCS:
        h = hashlib.sha256()
        for c in cases(fn, n): h.update(repr(u.run(fn, *c)).encode())
        d[fn] = h.hexdigest()[:16]
        if ref and ref[fn] != d[fn]: break                    # one difference kills a mutant
    return d


def own(u):
    """What is ours and not in the stock module."""
    e = u.e; bad = []; rd = lambda n: struct.unpack('<I', e.read(e.symaddr[n], 4))[0]
    z = bytes(CORE), bytes(ATTR), bytes(CTRL), bytes(BUF)
    n0 = rd('t20_sensor_rearm_count'); e.call('tx_isp_t20_sensor_exposure_invalidate', u.core)
    if rd('t20_sensor_rearm_count') != n0 + 1 or rd('t20_sensor_regs_stale') != 7: bad.append('invalidate')
    for i, (fn, (_, slot)) in enumerate(SETTER.items()):      # unchanged value: written once after a re-arm, then not again
        for want in (1, 0):
            q = struct.unpack_from('<2I', u.run(fn, *z, ('ctrl', 0, 'buf'))[1], 380 + 8 * slot)
            if q != (want, 0): bad.append('%s flag %d != %d' % (fn, q[0], want))
        if rd('t20_sensor_rearm_writes') != i + 1: bad.append('rearm_writes')
    e.write(u.holder, struct.pack('<I', 0x1234))
    if e.call('apical_sensor_early_init', 0).v0 != 0xffffff02: bad.append('early_init NULL')
    if rd('ispcore') != 0x1234: bad.append('early_init NULL stores')
    if e.call('apical_sensor_early_init', u.core).v0 or rd('ispcore') != u.core: bad.append('early_init keeps the old core')
    return bad


HEADERS = ('linux/bitops.h linux/kernel.h linux/module.h linux/moduleparam.h linux/types.h apical-isp/apical.h '
           'apical-isp/apical_calibrations.h apical-isp/apical_configuration.h apical-isp/apical_math.h '
           'apical_modulation.h sensor_drv.h').split()


def build(text, w, name):
    for h in HEADERS:
        p = '%s/inc/%s' % (w, h); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'a').close()
    open('%s/%s.c' % (w, name), 'w').write(text); o = '%s/%s.o' % (w, name)
    r = subprocess.run([CC, '-c', '-Os', '-std=gnu99', '-G0', '-mno-abicalls', '-fno-pic', '-mlong-calls', '-msoft-float',
                        '-mno-check-zero-division', '-ffreestanding', '-Werror=implicit-function-declaration',
                        '-include', H + '/t20_sensor_ctrl_1940_pre.h', '-I', w + '/inc', '-I', R + '/driver/t20',
                        '-o', o, '%s/%s.c' % (w, name)], capture_output=True, text=True)
    if r.returncode: raise SystemExit('FAIL build %s\n%s' % (name, r.stderr[-1500:]))
    return o


MUT = [
    ('ctx->again = code;', 'ctx->again = code >> 1;'), ('ctx->dgain = code;', 'ctx->again = code;'),
    ('sensor_ctrl.alloc_dgain(gain', 'sensor_ctrl.alloc_again(gain'), ('max_integration_time_native - 1;', 'max_integration_time_native;'),
    ('if (*lines < attr->min_integration_time_native)', 'if (0)'), ('if (*lines > last)', 'if (*lines > last && last >= 0)'),
    ('integration_time_long_max = attr->max_integration_time;', 'integration_time_long_max = attr->integration_time_limit;'),
    ('integration_time_min = attr->min_integration_time;', 'integration_time_min = attr->min_integration_time_native;'),
    ('((num % den) << 8) / den', '0'), ('\treturn ispcore->vin.fps >> 16;', '\treturn fps;'),
    ('resize.value = TX_ISP_SENSOR_FULL_RES_MAX_FPS;', 'resize.value = TX_ISP_SENSOR_PREVIEW_RES_MAX_FPS;'),
    ('param->active.width = ispcore->vin.mbus.width;', 'param->active.width = param->total.width;'),
    ('param->mode = mode;', ''), ('return sensor_attr()->chip_id;', 'return 0;'),
    ('channel < 0 || ', ''), ('_CALIBRATION_BLACK_LEVEL_GR_LINEAR,', '_CALIBRATION_BLACK_LEVEL_B_LINEAR,'),
    ('ctrl->sbus.control = attr->cbus_device;', 'ctrl->sbus.device = attr->cbus_device;'),
    ('ctrl->sbus.mask = attr->cbus_mask;', ''), ('dgain_log2_max = attr->max_dgain;', 'dgain_log2_max = attr->max_again;'),
    ('analog_gain_apply_delay = attr->again_apply_delay;', 'analog_gain_apply_delay = attr->dgain_apply_delay;'),
    ('ctrl->start_changes = sensor_start_changes;', 'ctrl->start_changes = sensor_end_changes;'),
    ('\tdefault:\n\t\treturn;\n\t}\n\n\tparam', '\tdefault:\n\t\tbreak;\n\t}\n\n\tparam'),
    ('t20_sensor_reg_update(TX_ISP_I2C_SET_DGAIN,', 't20_sensor_reg_update(TX_ISP_I2C_SET_AGAIN,'),
    ('if (*cached == value && !stale)', 'if (*cached == value)'), ('if (*cached == value && !stale)', 'if (0)'),
    ('set_bit(i, &t20_sensor_regs_stale);', 'set_bit(0, &t20_sensor_regs_stale);'),
    ('\tispcore = core;', '\tif (!ispcore)\n\t\tispcore = core;'), ('return -ISP_ERROR;', 'return 0;'),
]


def main():
    if KoEmu is None or not os.access(CC, os.X_OK):
        print('t20_sensor_ctrl_1940: SKIP (T10_CC / python3 unicorn + pyelftools missing)'); return 1 if STRICT else 0
    rc = 0; arg = sys.argv[1:]
    src = open(SRC).read().replace('"../algo/ae_max.h"', '"algo/ae_max.h"').replace('"../units.h"', '"units.h"')   # built outside its folder, found by -I driver/t20
    stock = {}
    for k in ('T20_OEM_KO', 'T10_OEM_KO'):
        if os.path.exists(os.environ.get(k, '')): stock[k] = digests(Unit(os.environ[k]))
    if '--freeze' in arg:
        for k, d in stock.items(): print(k); [print("    '%s': '%s'," % x) for x in d.items()]
        return 0
    def cmp(what, d):
        bad = [f for f in FUNCS if d[f] != STOCK.get(f)]
        print('t20_sensor_ctrl_1940 %s: %d of %d functions like stock%s' % (what, len(FUNCS) - len(bad), len(FUNCS),
              ', FAIL ' + ' '.join(bad) if bad else '')); return bool(bad)
    for k, d in stock.items(): rc |= cmp(k + ' (stock itself)', d)
    with tempfile.TemporaryDirectory() as w:
        objs = [('source', build(src, w, 'ok'), 0)] + [(a, a, 16) for i, a in enumerate(arg) if i and arg[i - 1] == '--obj']
        for what, o, gap in objs:
            rc |= cmp(what, digests(Unit(o, gap))); b = own(Unit(o, gap))
            if b: print('FAIL own parts (%s): %s' % (what, '; '.join(b))); rc = 1
        if rc or '--mutate' not in arg: return rc
        ref = digests(Unit(objs[0][1]), 60)
        alive = 0
        for i, (a, b) in enumerate(MUT):
            if a not in src: print('FAIL mutant %d stale: %s' % (i, a)); return 1
            o = build(src.replace(a, b), w, 'm%d' % i)
            try: dead = digests(Unit(o), 60, ref) != ref or own(Unit(o))
            except SystemExit: dead = True
            if not dead: print('FAIL mutant %d survives: %s' % (i, a)); alive = 1
        if alive: return 1
        print('t20_sensor_ctrl_1940: %d mutants die' % len(MUT))
    return 0


sys.exit(main())
