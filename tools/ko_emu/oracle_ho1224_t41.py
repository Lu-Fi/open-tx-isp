#!/usr/bin/env python3
"""oracle_ho1224_t41.py PART VENDOR_T41_KO OUR_T41_NOINL_O [--n 3000] [--seed 1224]     (Lu-Fi/openimp#1820)

Hand oracles for two T41 functions the 2026-12-24 re-validation could not generate a spec for (UNGEN: ours calls
helpers the stock module does not have).  The stock tx-isp-t41.ko function and our object (tx_isp_t41_recovered.o
built without inlining, so our helpers are real calls) run in Unicorn on the same states; callees are trapped,
recorded and answered with the same scripted value on both sides.

PART fsresume  fs_resume_module(fs) (stock 0xfad4): -EINVAL for NULL / error pointers; 0 when fs+284 (activation
               state) < 2 (signed); else for every channel i < fs+280 (signed) of the 820-byte entries at fs+276 with
               state (+756) >= 3 (signed): each buffer on the queued list (+540, node at buffer +88) goes to
               __enqueue_in_driver(buffer) when the streaming byte (+592) has bit 0; then isp_printf(0, .., .., 1380)
               and 0.  Compared: result, the enqueue calls in order, the trace call (level and line), and that no
               byte of the device, the channels and the buffers changes.
PART tmodeinit tisp_tmo_deinit(channel) (stock 0x6aa08): frees statYOut, statYSum, statYNum, statYNumLast,
               diffLast2Later (each when set, then cleared); for a set tmo_info[channel] frees its members +8, +4,
               +12, +20 (when set, then cleared), the block itself and clears the slot; clears tpm_cb +60/+64/+68; 0.
               Compared: result, the private_kfree calls in order, the five globals, both tmo_info slots, the info
               block and the 336 bytes of tpm_cb.  channel is 0 or 1 (tmo_info has two slots; a larger one reads the
               next .bss object in the stock module and is skipped by ours, openimp #1457).
               Ours only, checked against this list on our side: t41_heapwatch_mark, t41_tmo_stream_stop() first,
               two vfree (map workspaces, openimp #2169), everything under t41_tmo_map_lock, t41_tmo_state.ready and t41_tmo_map_trigger = -1, and
               system_reg_write(0x1e020, 0) (statistics DMA off) before the members of a set info block are freed.
Exit 0 = equal on all cases, 1 = mismatch, 2 = setup error.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

M = 0xffffffff
NAME = 'oracle_ho1224_t41'


def die(msg):
    print('%s: %s' % (NAME, msg)); sys.exit(2)


class Side:
    """one module in Unicorn with recording traps: ev = [(name, a0..a3)], ret[name] = value | f(side, args)"""
    def __init__(self, path):
        self.e = KoEmu(path); self.ev = []; self.ret = {}
        for n in list(self.e.stubs):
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
        return self.e.call(fn, *args)


def part_fsresume(V, O, a):
    f = 'fs_resume_module'
    for S, w in ((V, 'vendor module'), (O, 'our object')):
        if f not in S.e.symaddr: die('%s missing in the %s' % (f, w))
        for n in ('__enqueue_in_driver', 'isp_printf'):
            if not S.trap(n): die('%s cannot be trapped in the %s (ours: build without inlining)' % (n, w))
    rnd = random.Random(a.seed); bad = 0; shapes = set(); CH = 820
    for c in range(a.n):
        sel = 'ok' if c > 5 else ('null', 'err', 'err', 'ok', 'ok', 'ok')[c]
        init = rnd.choice([2, 2, 2, 3, 4, 1, 0, M, 0x80000000, 0x7fffffff])
        nch = rnd.choice([0, 1, 2, 3, 4, 4])
        cnt = nch if rnd.random() < 0.8 else rnd.choice([0, M, 0x80000000, max(nch - 1, 0)])
        chans = []
        for i in range(nch):
            chans.append((bytes(rnd.getrandbits(8) for _ in range(CH)), rnd.choice([0, 1, 2, 3, 3, 4, 5, M, 0x80000003]),
                          rnd.choice([0, 1, 1, 1, 2, 3, 0xfe, 0xff]), rnd.choice([0, 0, 1, 2, 3, 5])))
        bufs = [[bytes(rnd.getrandbits(8) for _ in range(0x100)) for _ in range(ch[3])] for ch in chans]
        rets = [rnd.choice([0, 0, (-22) & M, (-515) & M, rnd.getrandbits(32)]) for _ in range(32)]
        res = []
        for S in (V, O):
            e = S.e; e.heap_reset()
            pfs = e.alloc(0x200, bytes(rnd.getrandbits(8) for _ in range(0)) + bytes(0x200))
            pch = e.alloc(max(nch, 1) * CH, b''.join(ch[0] for ch in chans) + bytes(CH if not nch else 0))
            S.w32(pfs + 276, pch); S.w32(pfs + 280, cnt); S.w32(pfs + 284, init)
            regs = [(pfs, 0x200), (pch, max(nch, 1) * CH)]
            for i, ch in enumerate(chans):
                base = pch + i * CH; head = base + 540
                S.w32(base + 756, ch[1]); e.write(base + 592, bytes([ch[2]]))
                nodes = []
                for b in bufs[i]:
                    pb = e.alloc(0x100, b); nodes.append(pb + 88); regs.append((pb, 0x100))
                ring = [head] + nodes
                for j, nd in enumerate(ring):
                    S.w32(nd, ring[(j + 1) % len(ring)]); S.w32(nd + 4, ring[j - 1])
            k = [0]
            S.ret = {'__enqueue_in_driver': lambda s, ar, k=k: (k.__setitem__(0, k[0] + 1), rets[(k[0] - 1) % 32])[1]}
            before = [e.read(p, n) for p, n in regs]
            arg = {'ok': pfs, 'null': 0, 'err': 0xfffff001 + (c * 977 % 4095)}[sel]
            r = S.call(f, arg)
            ev = [t[:2] if t[0] == '__enqueue_in_driver' else (t[0], t[1], t[4]) if t[0] == 'isp_printf' else t for t in S.ev]
            res.append((r.v0, r.stop, ev, [e.read(p, n) for p, n in regs] == before))
        shapes.add((res[0][0], len(res[0][2])))
        if res[0] != res[1] or not res[0][3]:
            bad += 1
            if bad <= 4:
                print('MISMATCH %s case %d (fs %s init %#x count %#x of %d, states %s):' % (f, c, sel, init, cnt, nch, [(hex(ch[1]), ch[2], ch[3]) for ch in chans]))
                for w, x in zip(('stock', 'ours '), res): print('  %s v0 %#x stop %s memory kept %s calls %s' % (w, x[0], x[1], x[3], x[2][:10]))
    print('%s: %d distinct stock results / call counts' % (f, len(shapes)))
    return f, a.n, bad


def part_tmodeinit(V, O, a):
    f = 'tisp_tmo_deinit'; G = ['statYOut', 'statYSum', 'statYNum', 'statYNumLast', 'diffLast2Later']
    v, o = V.e, O.e
    for e, w, cb in ((v, 'vendor module', 'tpm_cb'), (o, 'our object', 'tpm_cb_storage')):
        for n in [f, 'tmo_info', cb] + G:
            if n not in e.symaddr: die('%s missing in the %s' % (n, w))
    for n in ('t41_tmo_state', 't41_tmo_map_trigger', 't41_tmo_map_lock'):
        if n not in o.symaddr: die('%s missing in our object' % n)
    if not V.trap('private_kfree'): die('private_kfree missing in the vendor module')
    for n in ('private_kfree', 't41_tmo_stream_stop', 't41_heapwatch_mark', 'system_reg_write', 'mutex_lock', 'mutex_unlock'):
        if not O.trap(n): die('%s cannot be trapped in our object (build without inlining)' % n)
    rnd = random.Random(a.seed); bad = 0; shapes = set()
    lock = o.symaddr['t41_tmo_map_lock']
    for c in range(a.n):
        ch = c & 1 if c < 8 else rnd.randint(0, 1)
        gsel = [rnd.random() < 0.6 for _ in G]
        isel = [rnd.random() < 0.75, rnd.random() < 0.75]          # tmo_info[0], [1] set
        msel = [[rnd.random() < 0.6 for _ in range(4)] for _ in range(2)]
        if c == 0: gsel = [True] * 5; isel = [True, True]; msel = [[True] * 4] * 2
        if c == 1: gsel = [False] * 5; isel = [False, False]
        infob = [bytes(rnd.getrandbits(8) for _ in range(0x80)) for _ in range(2)]
        cbb = bytearray(rnd.getrandbits(8) for _ in range(336))
        for off in (60, 64, 68):
            if rnd.random() < 0.3: cbb[off:off + 4] = bytes(4)
        krv = rnd.getrandbits(32)
        res = []
        for S, cb in ((V, 'tpm_cb'), (O, 'tpm_cb_storage')):
            e = S.e; e.heap_reset(); sym = {}
            for n, s in zip(G, gsel):
                p = e.alloc(0x40) if s else 0; S.w32(e.symaddr[n], p); sym[p] = n
            pin = []
            for i in range(2):
                p = e.alloc(0x80, infob[i]) if isel[i] else 0; pin.append(p); S.w32(e.symaddr['tmo_info'] + 4 * i, p); sym[p] = 'info%d' % i
                if p:
                    for j, off in enumerate((8, 4, 12, 20)):
                        q = e.alloc(0x40) if msel[i][j] else 0; S.w32(p + off, q); sym[q] = 'info%d+%d' % (i, off)
            e.write(e.symaddr[cb], bytes(cbb))
            if S is O:
                o.write(o.symaddr['t41_tmo_state'], b'\x5a' * 24); S.w32(o.symaddr['t41_tmo_map_trigger'], 0x5a5a5a5a)
            S.ret = {'private_kfree': krv, 'system_reg_write': krv ^ 1, 't41_tmo_stream_stop': krv ^ 2, 't41_heapwatch_mark': krv ^ 3}
            r = S.call(f, ch)
            frees = [sym.get(t[1], hex(t[1])) for t in S.ev if t[0] == 'private_kfree']
            st = (r.v0, r.stop, frees, [S.u32(e.symaddr[n]) for n in G], [S.u32(e.symaddr['tmo_info'] + 4 * i) for i in range(2)],
                  [e.read(p, 0x80) if p else b'' for p in pin], e.read(e.symaddr[cb], 336))
            extra = ''
            if S is O:
                oth = [(t[0], t[1], t[2]) if t[0] == 'system_reg_write' else (t[0], t[1]) if t[0].startswith('mutex') else (t[0],)
                       for t in S.ev if t[0] != 'private_kfree']
                want = [('t41_heapwatch_mark',), ('t41_tmo_stream_stop',), ('mutex_lock', lock)] + \
                       ([('system_reg_write', 0x1e020, 0)] if pin[ch] else []) + [('vfree',), ('vfree',), ('mutex_unlock', lock)]	# map workspaces (openimp #2169)
                names = [t[0] for t in S.ev]
                if sorted(oth, key=str) != sorted(want, key=str): extra = 'our own calls %s, want %s' % (oth, want)
                elif names.index('t41_tmo_stream_stop') > names.index('mutex_lock') or names[-1] != 'mutex_unlock' or \
                        any(n == 'private_kfree' and not names.index('mutex_lock') < i for i, n in enumerate(names)):
                    extra = 'our call order %s' % names
                elif pin[ch] and 'system_reg_write' in names and [n for n in names if n in ('system_reg_write', 'private_kfree')].index('system_reg_write') != sum(gsel):
                    extra = 'statistics DMA is not switched off right before the info block is freed: %s' % names
                elif o.read(o.symaddr['t41_tmo_state'], 24) != b'\x5a' * 4 + b'\xff' * 4 + b'\x5a' * 16:
                    extra = 't41_tmo_state: not only .ready = -1'
                elif S.u32(o.symaddr['t41_tmo_map_trigger']) != M:
                    extra = 't41_tmo_map_trigger is not -1'
            res.append(st + (extra,))
        shapes.add(tuple(res[0][2]))
        if res[0][:7] != res[1][:7] or res[1][7]:
            bad += 1
            if bad <= 4:
                print('MISMATCH %s case %d (channel %d globals %s info %s members %s): %s' % (f, c, ch, gsel, isel, msel, res[1][7]))
                for w, x in zip(('stock', 'ours '), res): print('  %s v0 %#x stop %s frees %s globals %s slots %s' % (w, x[0], x[1], x[2], x[3], x[4]))
    print('%s: %d distinct stock free lists' % (f, len(shapes)))
    return f, a.n, bad


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('part', choices=['fsresume', 'tmodeinit']); ap.add_argument('vendor'); ap.add_argument('ours')
    ap.add_argument('--n', type=int, default=3000); ap.add_argument('--seed', type=int, default=1224)
    a = ap.parse_args()
    try:
        V, O = Side(a.vendor), Side(a.ours)
    except Exception as ex:  # noqa: BLE001
        die('setup error: %s' % ex)
    f, n, bad = {'fsresume': part_fsresume, 'tmodeinit': part_tmodeinit}[a.part](V, O, a)
    print('%s %s: %d mismatches in %d cases' % (NAME, f, bad, n))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
