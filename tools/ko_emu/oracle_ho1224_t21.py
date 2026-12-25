#!/usr/bin/env python3
"""oracle_ho1224_t21.py VENDOR_T21_KO OUR_T21_NOINL_O [--n 6000] [--seed 1224] [--cmd HEX]     (Lu-Fi/openimp#1820)

Hand oracle for T21 tx_isp_unlocked_ioctl and its helper t21_setbuf_core (UNGEN in the 2026-12-24 re-validation: the
stock function has the sensor dispatch and the link setup inline).
The stock tx-isp-t21.ko function (0x9d90) and ours (tx_isp_t21_recovered.o built without inlining) run in Unicorn on
the same device graph and the same scripted user memory; every ioctl command of the switch runs, plus unknown ones.

State: file (+0x70 private data), the device (16 module slots, active link word), per slot a subdev with its ops
chain down to a sensor ioctl callback (trapped, scripted result and reply data), the ISP core behind slot 0 (width,
height) and a pool of frame pads for the link setup.  Trapped and recorded on both sides: private_copy_from_user
(fills the kernel buffer with scripted bytes or fails), private_copy_to_user (records the bytes), the sensor ioctl
callback (subdev, event, payload), tx_isp_video_s_stream, tx_isp_video_link_stream, tx_isp_video_link_destroy,
find_subdev_link_pad (scripted pad or NULL), subdev_video_destroy_link, system_reg_write.
Compared: the result, that call list with arguments and payloads, the pads and the device block after the call.
Ours only (not in the stock code, checked on our side, the stock side runs the same case without them):
  - GET_BUF / SET_BUF (0x800856d5 / 0x800856d4) return -ENODEV without an ISP core (t21_setbuf_core NULL);
  - SET_BUF returns -EINVAL for a buffer outside the rmem window when the window is known (tx_isp_qbuf_phys_check,
    inline; qbuf_guard = 0 accepts it).  The stock comparison runs with the window unknown (check passes).
SET_BUF with a buffer that is too small: stock checks plane by plane and has written the planes before the failing
one when it returns -EFAULT, ours checks the whole size first, writes nothing and returns -EFAULT.  The register
debug commands (0x8038564f / 0xc0385650): stock leaves size (and val for the read) as its stack holds them until a
sensor fills them in, ours passes the user's words and ends the name at 31 characters; those words are not compared
on the first sensor call.  Stock 0x40045626 hands the sensors its uninitialised stack word (no copy in, 0x9fc0) and copies it out when no
sensor answered; ours hands them 0: that word is not compared, ours must be 0.  A module slot always has its ops
table: stock reads through +0xc4 unchecked, ours skips a NULL.  isp_printf / printk are not compared.  Exit 0 = equal, 1 = mismatch, 2 = setup error.  Nothing of the vendor module
is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3

M = 0xffffffff
NAME = 'oracle_ho1224_t21'
FN = 'tx_isp_unlocked_ioctl'
CMDS = [0x80045612, 0x80045613, 0x800456d0, 0x800456d1, 0x800456d2, 0x800456d3, 0x805056c1, 0x805056c2, 0xc050561a,
        0x40045626, 0xc0045627, 0x8038564f, 0xc0385650, 0x800856d5, 0x800856d4]
EV_LEN = {0x2000000: 0x50, 0x2000001: 0x50, 0x2000002: 0x50, 0x2000003: 4, 0x2000004: 4}
ERR = [(-e) & M for e in (1, 14, 19, 22, 515)]
RMEM = (0x06000000, 0x02000000)      # rmem window of the ours-only SET_BUF cases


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



ALIAS = {'tx_isp_video_link_destroy.isra.1': 'link_destroy', 'tx_isp_video_link_destroy_isra_1': 'link_destroy'}
KEEP = ('private_copy_from_user', 'private_copy_to_user', 'sens_ioctl', 'tx_isp_video_s_stream', 'tx_isp_video_link_stream',
        'link_destroy', 'find_subdev_link_pad', 'subdev_video_destroy_link', 'system_reg_write')


def run_case(S, c, cmd, sc, ours):
    """one side, one case: (result, stop, events, pads after, device after, note)"""
    e = S.e; e.heap_reset(); rnd = random.Random(sc['seed'])
    task = e.alloc(0x1000, bytes(0x1000)); ti = e.alloc(0x100, struct.pack('<I', task) + bytes(0xfc)); e.gp = ti
    pfile = e.alloc(0x100, bytes(0x100)); dev = e.alloc(0x400, sc['devb']); base = dev; priv = dev + 0xc
    S.w32(pfile + 0x70, priv); S.w32(base + 0x118, sc['active'])
    core = e.alloc(0x200, sc['coreb']); S.w32(core + 0xec, sc['w']); S.w32(core + 0xf0, sc['h'])
    subs = []
    for i in range(16):
        kind = sc['slots'][i]
        if kind == 0:
            S.w32(base + 0x38 + 4 * i, 0); subs.append(0); continue
        sd = e.alloc(0x200, bytes(0x200)); ops = e.alloc(0x40, bytes(0x40)); sops = e.alloc(0x40, bytes(0x40))
        S.w32(base + 0x38 + 4 * i, sd); subs.append(sd)
        S.w32(sd + 0xc4, ops if kind >= 2 else 0); S.w32(ops + 0xc, sops if kind >= 3 else 0); S.w32(sops + 8, S.sens if kind >= 4 else 0)
        if i == 0: S.w32(sd + 0xd4, core if sc['core'] else 0)
    npad = 6; pads = e.alloc(0x24 * npad, sc['padb'])
    for i in range(npad):
        p = pads + 0x24 * i
        e.write(p + 6, bytes([sc['ptype'][i], sc['pstate'][i]])); S.w32(p + 0xc, pads + 0x24 * sc['psink'][i] if sc['psink'][i] >= 0 else 0)
    user = 0x00400000 + 0x100 * (c % 64)                       # user pointer: never dereferenced by the code under test
    cnt = {}

    def nth(name):
        cnt[name] = cnt.get(name, 0) + 1; return cnt[name] - 1

    def cfu(s, ar):
        k = nth('cfu'); n = min(ar[2], 0x100)
        if sc['cfu_fail'][k % 4]: return n
        e.write(ar[0], sc['cfu_data'][k % 4][:n]); return 0

    def ctu(s, ar):
        k = nth('ctu'); b = bytearray(e.read(ar[1], min(ar[2], 0x100)))
        if cmd == 0xc0385650 and len(b) == 56: b[35] = 0       # ours ends the register name at 31 characters
        s.ev[-1] = s.ev[-1][:4] + (bytes(b).hex(),)
        if cmd == 0xc0385650 and not cnt.get('sens'):        # nobody answered: size and val go back as they came (ours) / as the stack held them (stock)
            s.ev[-1] = s.ev[-1][:4] + (bytes(b[:36]).hex() + ' - ' + bytes(b[40:48]).hex() + ' -',)
        if cmd == 0x40045626 and not cnt.get('sens'):        # nobody answered: stock copies its stack slot out, ours 0
            s.ev[-1] = s.ev[-1][:4] + ('stock: stack slot / ours: 0' if not ours or s.ev[-1][4] == '00000000' else 'ours: not 0',)
        return 8 if sc['ctu_fail'][k % 4] else 0

    def sens(s, ar):
        k = nth('sens'); ev = ar[1]
        if ev in EV_LEN:
            pay = e.read(ar[2], EV_LEN[ev]).hex()
            if ev in (0x2000002, 0x2000003, 0x2000004): e.write(ar[2], sc['reply'][k % 8][:EV_LEN[ev]])
        elif ev in (0x200000f, 0x2000010):
            # struct { char *name; u32 size; u64 reg; u64 val; }: stock leaves size (and val for the read command)
            # as its stack holds them until a sensor fills them in, ours passes the user's words; ours ends the name
            # at 31 characters.  The first call of a case therefore compares name[0..30], reg and (write) val only.
            d = e.read(ar[2], 24); np_ = struct.unpack_from('<I', d, 0)[0]
            pay = e.read(np_, 31).split(b'\0', 1)[0].hex() + ' ' + ('-' if k == 0 else d[4:8].hex()) + ' ' + d[8:16].hex() + \
                ' ' + ('-' if k == 0 and ev == 0x2000010 else d[16:24].hex())
            e.write(ar[2] + 4, sc['reply'][k % 8][:4]); e.write(ar[2] + 16, sc['reply'][k % 8][8:16])
        else:
            pay = '?'
        if cmd == 0x40045626:
            if ours and pay != '00000000' and k == 0: pay = 'ours: not 0: ' + pay
            elif k == 0: pay = 'stock: stack slot / ours: 0'
        s.ev[-1] = ('sens_ioctl', subs.index(ar[0]) if ar[0] in subs else ar[0], ev, pay)
        return sc['sens_ret'][k % 8]

    def pad(s, ar):
        # pad descriptor { name, type, index }: our name pointers are stored at module init, so type / index are compared
        k = nth('pad'); s.ev[-1] = ('find_subdev_link_pad', ar[0] - base, e.read(ar[1] + 4, 4).hex())
        i = sc['pad_pick'][k % 16]
        return pads + 0x24 * i if i >= 0 else 0

    S.ret = {'private_copy_from_user': cfu, 'private_copy_to_user': ctu, 'sens_ioctl': sens, 'find_subdev_link_pad': pad,
             'subdev_video_destroy_link': lambda s, ar: sc['destroy_ret'][nth('dl') % 4],
             'tx_isp_video_s_stream': sc['stream_ret'], 'tx_isp_video_link_stream': sc['stream_ret'],
             'tx_isp_video_link_destroy.isra.1': 0, 'tx_isp_video_link_destroy_isra_1': 0,   # the stock helper returns 0 on every path (0x9c50 / 0x9c58)
             }
    if ours:
        e.write(e.symaddr['t21_qbuf_guard'], bytes([sc['guard']]))
        e.write(e.symaddr['tx_isp_rmem_window'], struct.pack('<iII', 1 if sc['qbuf'] else -1, RMEM[0], RMEM[1]))
    r = S.call(FN, pfile, cmd, user)
    ev = []
    for t in S.ev:
        n = ALIAS.get(t[0], t[0])
        if n not in KEEP: continue
        if n in ('tx_isp_video_s_stream', 'tx_isp_video_link_stream'): t = (n, t[1] - base, t[2])
        elif n == 'link_destroy': t = (n, t[1] - base)
        elif n == 'private_copy_from_user': t = (n, t[2], t[3])
        elif n == 'private_copy_to_user': t = (n, t[1], t[3], t[4])       # user pointer, length, bytes (set by ctu)
        elif n == 'subdev_video_destroy_link': t = (n, t[1] - pads)
        elif n == 'system_reg_write': t = (n, t[1], t[2])
        ev.append(t)
    padsa = bytearray(e.read(pads, 0x24 * npad))
    for i in range(npad):                                        # pad pointers -> offsets
        for off in (8, 12, 16):
            w = struct.unpack_from('<I', padsa, 0x24 * i + off)[0]
            if pads <= w < pads + 0x24 * npad: struct.pack_into('<I', padsa, 0x24 * i + off, 0xbad00000 + w - pads)
    return [r.v0, r.stop, ev, bytes(padsa), e.read(dev, 0x38) + e.read(dev + 0x78, 0x388)]


def scenario(rnd, c, cmd):
    sc = {'seed': rnd.getrandbits(32)}
    sc['devb'] = bytes(rnd.getrandbits(8) for _ in range(0x400)); sc['coreb'] = bytes(rnd.getrandbits(8) for _ in range(0x200))
    sc['padb'] = bytes(rnd.getrandbits(8) for _ in range(0x24 * 6))
    sc['active'] = rnd.choice([0, 1, 2, M, 0x7fffffff, rnd.getrandbits(3)])
    # sensor sizes: up to 8191 x 8191, so no 32-bit wrap in the plane sizes (stock sums them plane by plane)
    sc['w'] = rnd.choice([0, 1, 640, 1280, 1920, 2304, 2560, 4096, rnd.getrandbits(13), rnd.getrandbits(11)])
    sc['h'] = rnd.choice([0, 1, 360, 720, 1080, 1296, 1440, rnd.getrandbits(12), rnd.getrandbits(13)])
    # a subdev always has its ops table (+0xc4): the stock loop reads through it unchecked (0x9f24 / 0x9f3c), ours skips NULL
    sc['slots'] = [rnd.choice([0, 0, 2, 3, 4, 4, 4]) for _ in range(16)]; sc['slots'][0] = rnd.choice([2, 3, 4, 4])
    sc['core'] = 1
    sc['ptype'] = [rnd.choice([0, 1, 2, 3, 0xff, rnd.getrandbits(8)]) for _ in range(6)]
    sc['pstate'] = [rnd.choice([2, 2, 3, 3, 3, 4, 0, 1]) if rnd.random() < 0.9 else rnd.getrandbits(8) for _ in range(6)]
    if c % 3: sc['pstate'] = [x if x != 4 else 2 for x in sc['pstate']]
    sc['psink'] = [rnd.choice([-1, 0, 1, 2, 3, 4, 5]) for _ in range(6)]
    sc['pad_pick'] = [rnd.choice([0, 1, 2, 3, 4, 5]) if rnd.random() < 0.93 else -1 for _ in range(16)]
    sc['cfu_fail'] = [rnd.random() < 0.08 for _ in range(4)]; sc['ctu_fail'] = [rnd.random() < 0.15 for _ in range(4)]
    data = []
    for k in range(4):
        b = bytearray(rnd.getrandbits(8) for _ in range(0x100))
        if cmd == 0x800456d0: struct.pack_into('<i', b, 0, rnd.choice([0, 1, 0, 1, 2, 3, -1, 0x7fffffff, -0x80000000, sc['active'] if sc['active'] < 0x80000000 else 0]))
        if cmd == 0x800856d4:
            w8 = (sc['w'] + 7) & ~7 & M; s1 = (w8 * sc['h']) & M; w16 = ((((sc['w'] + 15) & M) >> 4) + 7) >> 3 << 4; h16 = (((sc['h'] + 15) & M) >> 4) + 1
            tot = (s1 + (s1 >> 1) + w16 * h16 * 0x28) & M; sc['total'] = tot
            struct.pack_into('<II', b, 0, rnd.choice([rnd.getrandbits(32), RMEM[0] + rnd.getrandbits(24), RMEM[0], 0]), (tot + rnd.choice([0, 0, 1, -1, 0x1000, -0x1000, rnd.getrandbits(20)])) & M if rnd.random() < 0.8 else rnd.getrandbits(32))
        data.append(bytes(b))
    sc['cfu_data'] = data
    sc['reply'] = [bytes(rnd.getrandbits(8) for _ in range(0x50)) for _ in range(8)]
    sc['sens_ret'] = [rnd.choice([0, 0, 0, 0, (-515) & M, (-515) & M] + ERR + [rnd.getrandbits(32)]) for _ in range(8)]
    sc['destroy_ret'] = [rnd.choice([0, 0, (-515) & M, (-22) & M, rnd.getrandbits(32)]) for _ in range(4)]
    sc['stream_ret'] = rnd.choice([0, 0, (-22) & M, rnd.getrandbits(32)])
    sc['qbuf'] = 0; sc['guard'] = 1
    if cmd == 0x800456d0 and c % 2:                             # a set that links: every pad there, types match, nothing streaming
        sc['ptype'] = [0xff] * 6; sc['pstate'] = [rnd.choice([2, 3]) for _ in range(6)]
        sc['pad_pick'] = [rnd.randrange(6) for _ in range(16)]; sc['destroy_ret'] = [rnd.choice([0, (-515) & M]) for _ in range(4)]
        sc['cfu_fail'] = [False] * 4
        for k in range(4): sc['cfu_data'][k] = bytes(4) + sc['cfu_data'][k][4:]
        if sc['active'] == 0: sc['active'] = 5
    return sc


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('vendor'); ap.add_argument('ours')
    ap.add_argument('--n', type=int, default=6000); ap.add_argument('--seed', type=int, default=1224); ap.add_argument('--cmd', default='')
    a = ap.parse_args()
    try:
        V, O = Side(a.vendor), Side(a.ours)
    except Exception as ex:  # noqa: BLE001
        die('setup error: %s' % ex)
    for S, w in ((V, 'vendor module'), (O, 'our object')):
        if FN not in S.e.symaddr: die('%s missing in the %s' % (FN, w))
        S.sens = S.e._stub('sens_ioctl'); S.trap('sens_ioctl', S.sens)
        for n in ('private_copy_from_user', 'private_copy_to_user', 'tx_isp_video_s_stream', 'tx_isp_video_link_stream',
                  'find_subdev_link_pad', 'subdev_video_destroy_link', 'system_reg_write', 'isp_printf'):
            if not S.trap(n): die('%s cannot be trapped in the %s (ours: build without inlining)' % (n, w))
    if not V.trap('tx_isp_video_link_destroy.isra.1'): die('tx_isp_video_link_destroy.isra.1 missing in the vendor module')
    if not (O.trap('tx_isp_video_link_destroy.isra.1') or O.trap('tx_isp_video_link_destroy_isra_1')):
        die('link destroy helper missing in our object: %s' % sorted(n for n in O.e.symaddr if 'link_destroy' in n)[:6])
    for n in ('t21_setbuf_core', 'link1', 'tx_isp_rmem_window', 't21_qbuf_guard', 't21_tx_isp_video_link_setup', 'tx_isp_dispatch_sensor_ioctl'):
        if n not in O.e.symaddr: die('%s missing in our object (build without inlining)' % n)
    # configs is a const one-entry link set table { link1, 3 } (no longer filled by module init): the compiler may fold
    # it into t21_tx_isp_video_link_setup; when it is kept it must point at link1 with 3 links (read back, not written)
    if 'configs' in O.e.symaddr:
        lp, ln = struct.unpack('<II', O.e.read(O.e.symaddr['configs'], 8))
        if (lp, ln) != (O.e.symaddr['link1'], 3): die('configs is not { link1, 3 }: %#x %d' % (lp, ln))
    rnd = random.Random(a.seed); bad = 0; per = {}; own = 0; rej = {True: 0, False: 0}; short = 0; linked = 0
    cmds = [int(a.cmd, 16)] if a.cmd else CMDS
    for c in range(a.n):
        cmd = cmds[c % len(cmds)] if c % 23 else rnd.choice([0, 0x80045611, 0x800856d6, rnd.getrandbits(32)])
        sc = scenario(rnd, c, cmd)
        rv = run_case(V, c, cmd, sc, False); ro = run_case(O, c, cmd, sc, True)
        note = ''
        if cmd == 0x800856d4 and rv[0] == (-14) & M and not rv[1] and [t for t in rv[2] if t[0] == 'system_reg_write']:
            # buffer too small: stock has written the planes before the failing one, ours writes nothing; same -EFAULT
            short += 1
            if [t for t in ro[2] if t[0] == 'system_reg_write']: note = 'ours writes registers for a buffer that is too small'
            rv = rv[:2] + [[t for t in rv[2] if t[0] != 'system_reg_write']] + rv[3:]
        if rv[:5] != ro[:5] or note:
            bad += 1
            if bad <= 5:
                print('MISMATCH case %d cmd %#x %s (active %#x user word %s slots %s):' % (c, cmd, note, sc['active'], sc['cfu_data'][0][:8].hex(), sc['slots']))
                for w, x in zip(('stock', 'ours '), (rv, ro)):
                    print('  %s v0 %#x stop %s pads %s dev %s\n        %s' % (w, x[0], x[1], x[3] == rv[3], x[4] == rv[4], str(x[2][:8])[:900]))
        per[cmd if cmd in CMDS else 0] = per.get(cmd if cmd in CMDS else 0, 0) + 1
        if cmd == 0x800456d0 and rv[0] == 0 and not rv[1] and len([t for t in rv[2] if t[0] == 'find_subdev_link_pad']) >= 6: linked += 1
        # ours only: no ISP core -> -ENODEV; buffer outside rmem -> -EINVAL unless qbuf_guard = 0
        if cmd in (0x800856d5, 0x800856d4) and c % 4 == 0:
            own += 1
            s2 = dict(sc); mode = (c // 4) % 4
            if mode == 0: s2['core'] = 0
            elif mode == 1: s2['slots'] = [0] + sc['slots'][1:]
            else: s2['qbuf'] = 1; s2['guard'] = 1 if mode == 2 else 0
            r2 = run_case(O, c, cmd, s2, True)
            regs = [t for t in ro[2] if t[0] == 'system_reg_write']
            if mode < 2:
                code = (-14) & M if cmd == 0x800856d4 and sc['cfu_fail'][0] else (-19) & M     # SET_BUF copies in first
                want_ok = r2[0] == code and not r2[1] and not [t for t in r2[2] if t[0] in ('system_reg_write', 'private_copy_to_user')]
            elif cmd == 0x800856d5 or not regs or mode == 3:
                want_ok = r2[:5] == ro[:5]                      # the window is not asked / qbuf_guard = 0: as before
            else:
                b0 = regs[0][2]; tot = sc['total']
                inside = b0 and tot and RMEM[0] <= b0 and b0 + tot <= RMEM[0] + RMEM[1]
                rej[bool(inside)] += 1
                want_ok = r2[:5] == ro[:5] if inside else (r2[0] == (-22) & M and not r2[1] and not [t for t in r2[2] if t[0] == 'system_reg_write'])
            if not want_ok:
                bad += 1
                if bad <= 5: print('MISMATCH (ours only) case %d cmd %#x mode %d: v0 %#x stop %s %s' % (c, cmd, mode, r2[0], r2[1], str(r2[2][:6])[:600]))
    if len([k for k in per if k]) != len(cmds): bad = bad or 1; print('%s: not every command ran: %s' % (NAME, sorted(hex(k) for k in per)))
    print('%s: %d commands + %d unknown-command cases, %d ours-only cases (SET_BUF with a known window: %d inside, %d outside; %d too small; %d link sets activated)' % (
        NAME, len([k for k in per if k]), per.get(0, 0), own, rej[True], rej[False], short, linked))
    if not linked or not short or not rej[False]: bad = bad or 1; print('%s: a path did not run (link set activated / short buffer / rmem reject)' % NAME)
    for f in (FN, 't21_setbuf_core'):
        print('%s %s: %d mismatches in %d cases' % (NAME, f, bad, a.n))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
