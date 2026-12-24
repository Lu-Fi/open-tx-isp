#!/usr/bin/env python3
"""oracle_ho1224_t31.py PART VENDOR_T31_KO OUR_O [--n 2000] [--seed 1224] [--only FN]     (Lu-Fi/openimp#1820)

Hand oracles for the T31 functions the 2026-12-24 re-validation could not generate a spec for (UNGEN): the stock
tx-isp-t31.ko function and our object code run in Unicorn (ko_emu.py) on the same states; every callee is trapped,
recorded with its arguments and answered with the same scripted value on both sides.

PART priv   OUR_O = tx_isp_core.o.  The stock private_* wrappers are tail calls through the kernel interface table
            (lui/lw of the table pointer, lw t9,SLOT(v0), jr t9; e.g. private_capable 0x8e44: SLOT 292); ours call the
            kernel function the wrapper is named after.  The slot is read from the stock instruction, the table gets one
            trap in that slot (any other slot faults), so equal means: same arguments in, same value out.
              private_capable, private_clk_put, private_i2c_transfer: one call, arguments and result passed through.
              private_i2c_set_clientdata: stock slot(client, data); ours dev_set_drvdata(&client->dev, data), the
                3.10 inline i2c_set_clientdata (offsetof(struct i2c_client, dev) = 32).
              private_i2c_del_driver: stock slot(driver); ours i2c_del_driver(driver), then our sensor-info list
                drops the driver (tx_isp_sinfo_driver_del(driver), ours only).
              private_i2c_add_driver: stock slot(&__this_module, driver) (0x8dc4), result returned.  Ours is
                private_i2c_add_driver_addr(driver, 0): i2c_register_driver(owner, driver) with the SENSOR module as
                owner (__module_address(driver) under preempt_disable, else driver->driver.owner; suppress_bind_attrs
                set; docs: tx_isp_guard.h), result returned when not 0; on 0 the sensor-info entry is published
                (tx_isp_sinfo_driver_add(driver, addr, owner field), a failure there is only logged) and 0 returned.
              private_i2c_add_driver_addr (ours only): the same body with a random address, against that model.
PART csi    OUR_O = tx_isp_csi.o.  tx_isp_csi_slake_subdev (stock 0x503c): -EINVAL for a NULL / error sd or CSI
            device; state 4 -> csi_video_s_stream(sd, 0); state 3 (re-read) -> csi_core_ops_init(sd, 0); under the CSI
            mutex state 2 (re-read) becomes 1 and the subdev clocks are disabled last to first when the clock array is
            neither NULL nor an error pointer; 0.  The callees set the state word to a scripted value, so every re-read
            is exercised.  Differences that are compared as equal, each checked on our side: stock calls
            private_clk_disable (table -> clk_disable), ours clk_disable; ours skips NULL clock entries (the 3.10
            clk_disable returns at once for NULL: arch/mips/xburst/soc-t31/common/clk/clk.c:205); our CSI struct keeps
            the mutex at another offset and mirrors the state in csi_dev->state.
PART sdns   OUR_O = tx_isp_tuning.o built with -fno-inline -fkeep-static-functions.  tisp_sdns_refresh_gain(gain)
            is the stock tisp_sdns_all_reg_refresh(gain) (0x2f87c): tisp_sdns_intp(gain), the 29 register writers in
            the stock order, system_reg_write(0x8b4c, 1).  Compared: the ordered list of callees with arguments.
Exit 0 = equal on all cases, 1 = mismatch (first ones printed), 2 = setup error.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

M = 0xffffffff
EDGE = [0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff, 0xfffff000, 0xfffff001, 21, 38]
ERRS = [(-e) & M for e in (1, 12, 16, 19, 22, 517)]


def die(msg):
    print('oracle_ho1224_t31: ' + msg); sys.exit(2)


class Side:
    """one module in Unicorn with recording traps: ev = [(name, a0..a3)], ret[name] = value | f(side, args)"""
    def __init__(self, path):
        self.e = KoEmu(path); self.ev = []; self.ret = {}
        for n in list(self.e.stubs):                    # every import: recorded, 0 unless scripted
            if n not in self.e.hle:
                self.trap(n)

    def trap(self, name, addr=None):
        e = self.e
        if addr is None:
            addr = e.stubs.get(name, e.symaddr.get(name))
        if addr is None:
            return False
        e.stubname[addr] = name

        def h(emu, name=name):
            a = tuple(emu.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3))
            self.ev.append((name,) + a)
            r = self.ret.get(name, 0)
            return (r(self, a) if callable(r) else r) & M
        e.hle[name] = h
        return True

    def u32(self, a): return struct.unpack('<I', self.e.read(a, 4))[0]
    def w32(self, a, v): self.e.write(a, struct.pack('<I', v & M))

    def call(self, fn, *args):
        self.ev = []
        r = self.e.call(fn, *args)
        return r


def rnd_word(rnd):
    return rnd.choice(EDGE) if rnd.random() < 0.3 else rnd.getrandbits(32)


# ---------------------------------------------------------------------------------------------------------------------
def part_priv(V, O, a):
    v, o = V.e, O.e
    fns = ['private_capable', 'private_clk_put', 'private_i2c_transfer', 'private_i2c_set_clientdata',
           'private_i2c_del_driver', 'private_i2c_add_driver', 'private_i2c_add_driver_addr']
    for f in fns:
        if f not in o.symaddr: die('%s missing in our object' % f)
        if f != 'private_i2c_add_driver_addr' and f not in v.symaddr: die('%s missing in the vendor module' % f)
    # stock wrapper: lui v0,HI ; lw v0,LO(v0) ; [..] lw t9,SLOT(v0) ; jr t9
    slot, tabp = {}, set()
    for f in fns[:-1]:
        w = struct.unpack('<6I', v.read(v.symaddr[f], 24))
        if w[0] >> 16 != 0x3c02 or w[1] >> 16 != 0x8c42: die('%s: stock code is not a table call (lui/lw v0)' % f)
        tabp.add(((w[0] & 0xffff) << 16) + ((w[1] & 0xffff) ^ 0x8000) - 0x8000)
        s = [x & 0xffff for x in w[2:5] if x >> 16 == 0x8c59]
        if len(s) != 1 or 0x03200008 not in w[2:6]: die('%s: stock code has no lw t9,SLOT(v0) / jr t9' % f)
        slot[f] = s[0]
    if len(tabp) != 1 or len(set(slot.values())) != len(slot): die('stock wrappers do not share one table / slots repeat: %s' % slot)
    tabp = tabp.pop()
    pf = v._stub('pf_slot')
    if not V.trap('pf_slot', pf): die('no table trap')
    # a kernel function our object does not import at all shows as a missing call in the cases of its wrapper
    this_mod = v.symaddr.get('__this_module')
    if this_mod is None: die('__this_module missing in the vendor module')
    print('stock table pointer %s, slots: %s' % (v.where(tabp), ' '.join('%s=%d' % (f[8:], slot[f]) for f in fns[:-1])))
    rnd = random.Random(a.seed); bad = {f: 0 for f in fns}; cnt = {f: 0 for f in fns}

    def fail(f, c, msg):
        bad[f] += 1
        if bad[f] <= 3: print('MISMATCH %s case %d: %s' % (f, c, msg))

    def vendor(f, *args):
        v.heap_reset(); tab = v.alloc(0x400, bytes(0x400)); v.alloc(0x200)
        V.w32(tabp, tab); V.w32(tab + slot[f], pf)
        return V.call(f, *args)

    def ours_setup():
        o.heap_reset(); o.alloc(0x400, bytes(0x400)); return o.alloc(0x200)

    for f in fns:
        if a.only and f != a.only: continue
        for c in range(a.n):
            cnt[f] += 1
            x = [rnd_word(rnd) for _ in range(4)] if c >= len(EDGE) else [EDGE[c], EDGE[-1 - c], c, 0]
            rv = rnd_word(rnd)
            if f in ('private_capable', 'private_clk_put', 'private_i2c_transfer'):
                na, callee = {'private_capable': (1, 'capable'), 'private_clk_put': (1, 'clk_put'), 'private_i2c_transfer': (3, 'i2c_transfer')}[f]
                if f == 'private_capable': rv &= 1          # bool
                V.ret = {'pf_slot': rv}; O.ret = {callee: rv}
                r = vendor(f, *x[:na]); ours_setup(); q = O.call(f, *x[:na])
                ev = [('pf_slot',) + tuple(x[:na])]; eo = [(callee,) + tuple(x[:na])]
                if [t[:na + 1] for t in V.ev] != ev or r.stop: fail(f, c, 'stock calls %s stop %s' % (V.ev, r.stop))
                elif [t[:na + 1] for t in O.ev] != eo or q.stop: fail(f, c, 'ours calls %s stop %s, want %s' % (O.ev, q.stop, eo))
                elif f != 'private_clk_put' and (r.v0 != rv or q.v0 != rv): fail(f, c, 'result stock %#x ours %#x, callee gave %#x' % (r.v0, q.v0, rv))
            elif f == 'private_i2c_set_clientdata':
                V.ret = {'pf_slot': rv}; O.ret = {'dev_set_drvdata': rv}
                r = vendor(f, x[0], x[1]); ours_setup(); q = O.call(f, x[0], x[1])
                if [t[:3] for t in V.ev] != [('pf_slot', x[0], x[1])] or r.stop: fail(f, c, 'stock calls %s stop %s' % (V.ev, r.stop))
                elif [t[:3] for t in O.ev] != [('dev_set_drvdata', (x[0] + 32) & M, x[1])] or q.stop:
                    fail(f, c, 'ours calls %s stop %s, want dev_set_drvdata(%#x + 32, %#x)' % (O.ev, q.stop, x[0], x[1]))
            elif f == 'private_i2c_del_driver':
                V.ret = {'pf_slot': rv}; O.ret = {'i2c_del_driver': rv, 'tx_isp_sinfo_driver_del': rnd_word(rnd)}
                r = vendor(f, x[0]); ours_setup(); q = O.call(f, x[0])
                if [t[:2] for t in V.ev] != [('pf_slot', x[0])] or r.stop: fail(f, c, 'stock calls %s stop %s' % (V.ev, r.stop))
                elif [t[:2] for t in O.ev] != [('i2c_del_driver', x[0]), ('tx_isp_sinfo_driver_del', x[0])] or q.stop:
                    fail(f, c, 'ours calls %s stop %s, want i2c_del_driver then tx_isp_sinfo_driver_del of %#x' % (O.ev, q.stop, x[0]))
            else:                                           # private_i2c_add_driver / _addr
                addr = 0 if f == 'private_i2c_add_driver' else rnd.choice([0, 0x30, 0x37, 0xffff, rnd.getrandbits(16)])
                rv = rnd.choice([0, 0, 0, 1] + ERRS + [rnd.getrandbits(32)])
                srv = rnd.choice([0, 0, rnd.choice(ERRS), rnd.getrandbits(32)])
                mod = rnd.choice([0, 0x80123400 + 4 * rnd.getrandbits(8)])
                drv = bytearray(rnd.getrandbits(8) for _ in range(0x200))
                if c % 5 == 0: drv[44:48] = bytes(4)        # built in: no owner
                if c % 3 == 0: drv[52] = 0
                own = struct.unpack_from('<I', drv, 44)[0]; name = struct.unpack_from('<I', drv, 36)[0]
                ti = bytearray(0x400); pc = rnd.choice([0, 1, 7, 0x10000]); fl = rnd.choice([0, 4, 0xfb, 0xff])
                struct.pack_into('<I', ti, 20, pc); struct.pack_into('<I', ti, 8, fl)
                if f == 'private_i2c_add_driver':
                    V.ret = {'pf_slot': rv}; v.heap_reset(); tab = v.alloc(0x400, bytes(0x400)); pd = v.alloc(0x200, drv)
                    V.w32(tabp, tab); V.w32(tab + slot[f], pf)
                    r = V.call(f, pd)
                    if [t[:3] for t in V.ev] != [('pf_slot', this_mod, pd)] or r.stop or r.v0 != rv or v.read(pd, 0x200) != bytes(drv):
                        fail(f, c, 'stock calls %s stop %s result %#x (slot gave %#x)' % (V.ev, r.stop, r.v0, rv)); continue
                o.heap_reset(); gp = o.alloc(0x400, ti); pd = o.alloc(0x200, drv); o.gp = gp
                O.ret = {'__module_address': mod, 'i2c_register_driver': rv, 'tx_isp_sinfo_driver_add': srv}
                q = O.call(f, pd, addr); o.gp = 0
                want = [('__module_address', pd)] + ([('preempt_schedule',)] if fl & 4 else []) + [('i2c_register_driver', mod or own, pd)]
                if rv == 0:
                    want.append(('tx_isp_sinfo_driver_add', pd, addr, own))
                    if srv: want.append(('printk', None, name, srv))
                got = [t[:len(w)] for t, w in zip(O.ev, want)]
                got = [tuple(None if y is None else g for g, y in zip(t, w)) for t, w in zip(got, want)]
                drv[52] = 1
                if got != want or len(O.ev) != len(want) or q.stop: fail(f, c, 'ours calls %s stop %s, want %s' % (O.ev, q.stop, want))
                elif q.v0 != rv: fail(f, c, 'result %#x, i2c_register_driver gave %#x (stock returns it)' % (q.v0, rv))
                elif o.read(pd, 0x200) != bytes(drv): fail(f, c, 'driver struct: not only suppress_bind_attrs set')
                elif o.read(gp, 0x400) != bytes(ti): fail(f, c, 'preempt count / thread flags not restored')
    return fns, cnt, bad


# ---------------------------------------------------------------------------------------------------------------------
def part_csi(V, O, a):
    v, o = V.e, O.e; f = 'tx_isp_csi_slake_subdev'
    for e, w in ((v, 'vendor module'), (o, 'our object')):
        for n in (f, 'csi_video_s_stream', 'csi_core_ops_init'):
            if n not in e.symaddr: die('%s missing in the %s' % (n, w))
    for n in ('private_mutex_lock', 'private_mutex_unlock', 'private_clk_disable'):
        if not V.trap(n): die('%s missing in the vendor module' % n)
    for n in ('mutex_lock', 'mutex_unlock', 'clk_disable'):
        if n not in o.stubs: die('our object does not import %s' % n)
    for S in (V, O):
        S.trap('csi_video_s_stream'); S.trap('csi_core_ops_init')
    rnd = random.Random(a.seed); bad = 0; seen = set()
    SD, CSI, ST = 0x200, 0x400, 296
    for c in range(a.n):
        st0, st1, st2 = (rnd.choice([0, 1, 2, 3, 4, 5, rnd.getrandbits(32)]) for _ in range(3))
        if c % 4 == 0: st1 = 3
        if c % 3 == 0: st2 = 2
        if c % 7 == 0: st0 = 2
        n = rnd.choice([0, 1, 2, 3, 5, 8, M, 0x80000001 + rnd.getrandbits(8)])     # not INT_MIN: n - 1 wraps, both walk off the array
        clk = [rnd.choice([0, 0x81000000 + 16 * rnd.getrandbits(12)]) if rnd.random() < 0.25 else 0x81000000 + 16 * rnd.getrandbits(12) for _ in range(8)]
        csel = rnd.choice(['ok'] * 6 + ['null', 'err'])
        dsel = rnd.choice(['ok'] * 10 + ['null', 'err'])
        ssel = 'ok' if c > 3 else ('null', 'err', 'ok', 'ok')[c]
        csib = bytes(rnd.getrandbits(8) for _ in range(CSI))
        res = []
        for S in (V, O):
            e = S.e; e.heap_reset()
            psd = e.alloc(SD, bytes(SD)); pcsi = e.alloc(CSI, csib); pclk = e.alloc(64, struct.pack('<8I', *clk) + bytes(32))
            S.w32(pcsi + ST, st0)
            S.w32(psd + 212, {'ok': pcsi, 'null': 0, 'err': 0xfffff001 + (c % 4094)}[dsel])
            S.w32(psd + 188, {'ok': pclk, 'null': 0, 'err': 0xfffff001 + (c * 7 % 4094)}[csel]); S.w32(psd + 192, n)
            S.ret = {'csi_video_s_stream': lambda s, ar, p=pcsi, x=st1: (s.w32(p + ST, x), 0)[1],
                     'csi_core_ops_init': lambda s, ar, p=pcsi, x=st2: (s.w32(p + ST, x), 0)[1]}
            arg = {'ok': psd, 'null': 0, 'err': 0xfffff001 + (c * 13 % 4094)}[ssel]
            r = S.call(f, arg)
            ev = []; mtx = set()
            for t in S.ev:
                nm = t[0].replace('private_', '')
                if nm in ('mutex_lock', 'mutex_unlock'):
                    mtx.add(t[1]); ev.append((nm,))
                elif nm == 'clk_disable':
                    if S is V and t[1] == 0: continue           # 3.10 clk_disable(NULL) returns at once
                    if S is O and t[1] == 0: ev.append(('clk_disable(NULL): ours skips NULL entries',))
                    ev.append((nm, t[1]))
                elif nm in ('csi_video_s_stream', 'csi_core_ops_init'):
                    ev.append((nm, t[1], t[2]))
                else:
                    ev.append(t)
            csia = bytearray(e.read(pcsi, CSI)); state = struct.unpack_from('<I', csia, ST)[0]
            extra = ''
            if len(mtx) > 1 or (mtx and not pcsi <= min(mtx) < pcsi + CSI - 4): extra = 'mutex pointers %s' % sorted(mtx)
            if S is V and mtx and min(mtx) != pcsi + 300: extra = 'stock mutex not at +300'
            if S is O:                                          # ours: the state mirror is the only other store
                changed = [i for i in range(0, CSI, 4) if csia[i:i + 4] != csib[i:i + 4] and i != ST]
                for i in changed:
                    if struct.unpack_from('<I', csia, i)[0] != state: extra = 'our CSI struct +%d changed to another value than the state' % i
                if len(changed) > 1: extra = 'our CSI struct changed at %s' % changed
            else:
                if any(csia[i] != csib[i] for i in range(CSI) if not ST <= i < ST + 4): extra = 'stock CSI struct changed outside the state word'
            res.append((r.v0, r.stop, ev, state, e.read(psd, SD), e.read(pclk, 64), extra))
        seen.add((res[0][0], tuple(t[0] for t in res[0][2])))
        if res[0][:6] != res[1][:6] or res[0][6] or res[1][6]:
            bad += 1
            if bad <= 4:
                print('MISMATCH %s case %d (sd %s csi %s clks %s n %#x states %#x %#x %#x):' % (f, c, ssel, dsel, csel, n, st0, st1, st2))
                for w, x in zip(('stock', 'ours '), res): print('  %s v0 %#x stop %s state %#x %s\n        %s' % (w, x[0], x[1], x[3], x[6], x[2][:12]))
    print('%s: %d distinct stock call shapes' % (f, len(seen)))
    return [f], {f: a.n}, {f: bad}


# ---------------------------------------------------------------------------------------------------------------------
def part_sdns(V, O, a):
    v, o = V.e, O.e; f = 'tisp_sdns_refresh_gain'
    if 'tisp_sdns_all_reg_refresh' not in v.symaddr or f not in o.symaddr or 'tisp_sdns_all_reg_refresh' not in o.symaddr:
        die('tisp_sdns_all_reg_refresh / %s missing' % f)
    names = {}
    for S in (V, O):
        names[S] = sorted(n for n in S.e.symaddr if n.startswith('tisp_sdns_') and n.endswith('_cfg') and '@' not in n)
        for n in names[S] + ['tisp_sdns_intp', 'system_reg_write']:
            if not S.trap(n): die('%s cannot be trapped on one side' % n)
    rnd = random.Random(a.seed); bad = 0; ln = set()
    for c in range(a.n):
        g = EDGE[c] if c < len(EDGE) else rnd.choice([rnd.getrandbits(32), rnd.getrandbits(16), 0x200 + rnd.getrandbits(10)])
        rets = {n: rnd_word(rnd) for n in set(names[V]) | set(names[O]) | {'tisp_sdns_intp', 'system_reg_write'}}
        out = []
        for S, fn in ((V, 'tisp_sdns_all_reg_refresh'), (O, f)):
            S.e.heap_reset(); S.ret = rets
            r = S.call(fn, g)
            ev = [t[:2] if t[0] == 'tisp_sdns_intp' else t[:3] if t[0] == 'system_reg_write' else t[:1] for t in S.ev]
            out.append((ev, r.stop))
        ln.add(len(out[0][0]))
        ok = out[0] == out[1] and out[0][0][:1] == [('tisp_sdns_intp', g)] and out[0][0][-1:] == [('system_reg_write', 0x8b4c, 1)]
        if not ok:
            bad += 1
            if bad <= 3:
                d = next((i for i, (x, y) in enumerate(zip(out[0][0], out[1][0])) if x != y), min(len(out[0][0]), len(out[1][0])))
                print('MISMATCH %s case %d gain %#x: first difference at call %d: stock %s ours %s (stops %s / %s, %d / %d calls)' % (
                    f, c, g, d, out[0][0][d:d + 1], out[1][0][d:d + 1], out[0][1], out[1][1], len(out[0][0]), len(out[1][0])))
    print('%s: stock call list lengths %s' % (f, sorted(ln)))
    if ln != {31}: bad = bad or 1; print('%s: stock list is not intp + 29 writers + trigger' % f)
    return [f], {f: a.n}, {f: bad}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('part', choices=['priv', 'csi', 'sdns']); ap.add_argument('vendor'); ap.add_argument('ours')
    ap.add_argument('--n', type=int, default=2000); ap.add_argument('--seed', type=int, default=1224); ap.add_argument('--only', default='')
    a = ap.parse_args()
    try:
        V, O = Side(a.vendor), Side(a.ours)
    except Exception as ex:  # noqa: BLE001
        die('setup error: %s' % ex)
    fns, cnt, bad = {'priv': part_priv, 'csi': part_csi, 'sdns': part_sdns}[a.part](V, O, a)
    tot = 0
    for f in fns:
        if cnt[f]:
            print('oracle_ho1224_t31 %s: %d mismatches in %d cases' % (f, bad[f], cnt[f])); tot += bad[f]
    sys.exit(1 if tot else 0)


if __name__ == '__main__':
    main()
