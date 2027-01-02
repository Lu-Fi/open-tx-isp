#!/usr/bin/env python3
"""calls.py SOC STOCKDIR DIR BIN [--show]: calls a program can make at any time, in every state of the stream, stock module against ours.

States: loaded, sensor selected, streaming (with frames), stopped, sensor refused (no answer on i2c), killed while streaming.
In each state every call of the file nodes runs on a copy of that state.  Compared: the return value (success or refused), the data handed back, and
which ISP / VIC / CSI registers the call changes.  Ours must never run into an oops, whatever stock does.  The last part lets a
second program call while a stop of the first one gives up the CPU.  What may differ: calls_known.txt, each row with its reason."""
from picture import *

P = lambda *w: struct.pack('<%dI' % len(w), *[v & M for v in w])


def table(s):
    """(name, node, ioctl or None, argument bytes or None = null pointer)"""
    c = s.c; n = c['sensor'].encode(); io = s.io; f = s.FS; sen = struct.pack('<32sI20sIIHHI', n, 1, n, c.get('addr', 0x30), 0, 0, 0, 0).ljust(c['info'], b'\0'); big = bytes(256)
    t = [(x, 'tx-isp', io[y], P(0, 0)) for x, y in (('sensor on', 'on'), ('sensor off', 'off'), ('link', 'link'), ('unlink', 'unlink'), ('link on', 'lon'), ('link off', 'loff'), ('select 0', 'inp'), ('get input', 'get'))]
    t += [('select none', 'tx-isp', io['inp'], P(-1)), ('select 7', 'tx-isp', io['inp'], P(7)), ('link 9', 'tx-isp', io['link'], P(9)), ('enum 0', 'tx-isp', io['enum'], P(0).ljust(80, b'\0')), ('enum 5', 'tx-isp', io['enum'], P(5).ljust(80, b'\0')),
          ('register', 'tx-isp', io['reg'], sen), ('register unknown', 'tx-isp', io['reg'], b'nosuch'.ljust(80, b'\0')), ('release', 'tx-isp', io['rel'], sen), ('release unknown', 'tx-isp', io['rel'], b'nosuch'.ljust(80, b'\0'))]
    t += s.more_calls()
    a = s.fmt(c['w'], c['h']); z = s.fmt(0, 0); u = s.fmt(c['w'], c['h']); u[3] = 0x31323334
    t += [(x, 'framechan0', f[y], P(*w)) for x, y, w in (('format', 'fmt', a), ('format 0x0', 'fmt', z), ('format unknown', 'fmt', u), ('get format', 'getfmt', [0] * 28), ('buffers 2', 'req', (2, 1, 2, 0, 0)), ('buffers 0', 'req', (0, 1, 2, 0, 0)),
          ('buffers 100', 'req', (100, 1, 2, 0, 0)), ('query 0', 'query', [0, 1] + [0] * 15), ('query 99', 'query', [99, 1] + [0] * 15), ('queue 0', 'qbuf', s.buf(0)), ('queue 99', 'qbuf', [99] + s.buf(0)[1:]), ('dequeue', 'dqbuf', [0, 1] + [0] * 10 + [2] + [0] * 4),
          ('stream on', 'on', (1,)), ('stream on type 5', 'on', (5,)), ('stream off', 'off', (1,)), ('stream off type 5', 'off', (5,)), ('wait', 'wait', (0,)), ('banks 2', 'banks', (2,)), ('banks 0', 'banks', (0,)))]
    t += [('channel 1 ' + x, 'framechan1', f[y], P(*w)) for x, y, w in (('stream on', 'on', (1,)), ('dequeue', 'dqbuf', [0, 1] + [0] * 10 + [2] + [0] * 4), ('buffers 2', 'req', (2, 1, 2, 0, 0)))]
    seen = set()
    for x in list(t):
        if x[1:3] not in seen and not seen.add(x[1:3]): t.append(('null ' + x[0], x[1], x[2], None))
    return t + [('unknown ioctl', d, 0xc0045ffe, big) for d in ('tx-isp', 'isp-m0', 'framechan0')] + [('open, close', d, None, None) for d in ('tx-isp', 'isp-m0', 'framechan0', 'framechan1') + ('framechan2',) * (s.soc == 't31')]


bad_ = lambda r: isinstance(r, str) or r < 0          # refused, whichever error number


def one(s, node, cmd, data):
    """open when this program does not have the node open, call, close again -> (return value, data behind the pointer)"""
    k = s.k; fresh = node not in k.fd
    if fresh:
        r = k.outcome(k.open, node)
        if isinstance(r, str): return ('open ' + r.split(' returns ')[-1] if ' returns ' in r else r), b''
    r = (0, b'')
    if cmd is not None:
        fo, f, _ = k.fd[node]; k.e.write(k.user, bytes(4096)); k.e.write(k.user, data or b'')
        r = k.outcome(k.call, k.r32(fo + k.o['file_operations.unlocked_ioctl']), f, cmd, k.user if data is not None else 0)
        r = (r if isinstance(r, str) else s32(r), k.e.read(k.user, len(data)) if data else b'')
    x = k.outcome(k.run_work)
    if isinstance(x, str): return x, b''
    if fresh:
        x = k.outcome(k.close, node)
        if isinstance(x, str): return 'close: ' + x, b''
    return r


def states(s):
    """every state once: name, copy of the module"""
    k = s.k; yield 'loaded'
    base = k.snap(); s.sensor(); yield 'selected'
    k.restore(base); s.start(); q = random.Random(7)
    for i in range(3): s.frame(i, s.scene(q, s.c['w'], s.c['h'], .05, 5000, *s.expo())[0])
    run = k.snap(); yield 'streaming'
    k.restore(run); s.stop(); yield 'stopped'
    k.restore(run); s.kill(); yield 'killed'
    k.restore(base); k.dead = 1; k.outcome(s.sensor); yield 'refused'
    k.dead = 0


def known(soc):
    r = []
    for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'calls_known.txt')):
        f = [x.strip() for x in l.split(' | ')]
        if l[0] != '#' and len(f) == 5 and f[0] == soc: r.append(f[1:])
    return r


def second(s):
    """the other program calls whenever the stop of the first one gives up the CPU: at a sleep and after a lock is released"""
    k = s.k; s.start(); q = random.Random(7); s.frame(0, s.scene(q, s.c['w'], s.c['h'], .05, 5000, *s.expo())[0]); base = k.snap(); bad = []; n = points = 0
    calls = [x for x in table(s) if x[2] is not None and x[3] is not None]
    at = None
    while True:
        for x in ('mutex_lock', 'mutex_unlock', 'msleep'): k.trap(x, lambda *_: 0)
        k.restore(base); held = set(); count = [0]; hit = [None]
        def point(where):
            i = count[0]; count[0] += 1
            if at is None or i != at[0]: return
            hit[0] = where; inj = at[1]; keep = k.fd; fo, f, _ = other[inj[1]]; fl = k.fault
            k.e.write(k.user + 0x8000, inj[3].ljust(4096, b'\0')); mine = set()
            def lock(m, *_):
                if m in held: raise Waits()              # the caller sleeps until the stop is through
                mine.add(m); return 0
            k.trap('mutex_lock', lock); k.trap('mutex_unlock', lambda m, *_: mine.discard(m) or 0); k.trap('msleep', lambda *_: 0)
            try: k.nested(k.r32(fo + k.o['file_operations.unlocked_ioctl']), f, inj[2], k.user + 0x8000)
            except Stopped as x: k.fault = str(x)
            k.calls2 = getattr(k, 'calls2', 0) + 1
            traps()
            if k.fault and not fl and 'Waits' in k.fault: k.fault = None; k.waits = 1
        def traps():
            k.trap('mutex_lock', lambda m, *_: held.add(m) or 0); k.trap('mutex_unlock', lambda m, *_: (held.discard(m), point('unlock %s' % k.where(k.e.get_reg(UC_MIPS_REG_RA))), 0)[2])
            k.trap('msleep', lambda *_: point('sleep %s' % k.where(k.e.get_reg(UC_MIPS_REG_RA))) or 0)
        other = {}
        mine = dict(k.fd)
        for d in ('tx-isp', 'isp-m0', 'framechan0', 'framechan1'):
            k.fd = {}
            try: k.open(d); other[d] = k.fd[d]
            except Stopped as x:          # T10, T20, T21: the tuning node takes one program only
                if 'returns -16' not in str(x) and not (s.soc == 't21' and str(x).endswith('isp-m0 returns -1')): raise
        calls = [c for c in calls if c[1] in other]; k.fd = mine; traps(); k.fault = None
        try: s.stop()
        except Stopped as x: k.fault = k.fault or (None if 'returns -' in str(x) else str(x))
        if at is None: points = count[0]; todo = [(i, c) for c in calls for i in range(0, points, max(1, points // 6))]
        elif k.fault: bad.append((at[1][0], hit[0], k.fault))
        n += 1
        if not todo: break
        at = todo.pop()
    [k.trap(x, lambda *_: 0) for x in ('mutex_lock', 'mutex_unlock', 'msleep')]; return n, points, bad


class Waits(Exception): pass


def twice(s):
    """T10, T20: another program stops the stream while the stop of channel 0 waits for its writer (openimp #1949, #2743).  When it has to wait for a
    lock it goes on after the first stop.  Then one more start, a frame and a stop: the registers must be those of two stops one after the other."""
    k = s.k; s.start(); q = random.Random(7); st = s.scene(q, s.c['w'], s.c['h'], .05, 5000, *s.expo())[0]; s.frame(0, st); base = k.snap(); r = []
    for inside in (0, 1):
        k.restore(base); held = set(); came = [0]
        other = lambda: k.nested(k.r32(k.fd['tx-isp'][0] + k.o['file_operations.unlocked_ioctl']), k.fd['tx-isp'][1], s.io['off'], k.user + 0x8000)
        def lock(m, *_):
            if came[0] == 1 and m in held: came[0] = 3; k.e.uc.reg_write(UC_MIPS_REG_RA, ko_emu.STUB); return 0          # ends the nested call here
            held.add(m); return 0
        def sleep(*_):
            if inside and not came[0]:
                came[0] = 1; x = k.snap(), set(held); other()
                if came[0] == 3: k.restore(x[0]); held.clear(); held.update(x[1])          # it waits for a lock: nothing of it has happened yet
                else: came[0] = 2
            return 0
        k.trap('mutex_lock', lock); k.trap('mutex_unlock', lambda m, *_: held.discard(m) or 0); k.trap('usleep_range', sleep); k.busy = 3
        s.io_('framechan0', s.FS['off'], 1); k.busy = 0
        if came[0] != 2: other()
        if inside and not came[0]: raise Stopped('the stop did not wait for the writer')
        k.run_work(); k.close('framechan0'); s.io_('tx-isp', s.io['on'], 0, 0); s.chan(); s.frame(1, st); s.io_('tx-isp', s.io['off'], 0, 0); k.run_work(); r.append(s.state()[0])
    return ['%#x: %#x, with both at once %#x' % (a, r[0].get(a, 0), r[1].get(a, 0)) for a in sorted({*r[0], *r[1]}) if r[0].get(a, 0) != r[1].get(a, 0)]


def main():
    soc, sd, d, binf = sys.argv[1:5]; C = cam(soc); show = '--show' in sys.argv; t = time.time(); bad = total = text = 0; ok = known(soc); used = set()
    V = C(soc, sd, binf, STOCK); O = C(soc, d, binf); calls = table(O)
    for st in zip(states(V), states(O)):
        st = st[0]; a, b = V.k.snap(), O.k.snap(); ra, rb = V.state()[0], O.state()[0]; k = 0
        for name, node, cmd, data in calls:
            r = []
            for s, sn, r0 in ((V, a, ra), (O, b, rb)):
                s.k.restore(sn); x = one(s, node, cmd, data); r1 = s.state()[0]; r.append((*x, {y: r1.get(y, 0) for y in {*r0, *r1} if r0.get(y, 0) != r1.get(y, 0) and not s.ACK(y)}))
            (v, dv, cv), (o, do, co) = r; total += 1; h = lambda x: x if isinstance(x, str) else '%d' % x
            diff = []
            if isinstance(o, str) and 'OOPS' in o: diff.append(('oops', h(v)[:150], o[:220]))
            elif isinstance(v, str) and 'OOPS' in v: diff += [('stock oops', v[:150], h(o))] if show else []
            else:
                if v != o and not (bad_(v) and bad_(o)): diff.append(('open' if isinstance(v, str) else 'value', h(v), h(o)))
                elif dv != do and not (bad_(v) or bad_(o)): i = next(i for i in range(0, len(dv), 4) if dv[i:i + 4] != do[i:i + 4]); diff.append(('data', '+%#x %s' % (i, dv[i:i + 4].hex()), do[i:i + 4].hex()))
                if set(cv) != set(co): x = sorted(set(cv) ^ set(co)); diff.append(('registers', '%d changed' % len(cv), '%d changed, first other %#x%s' % (len(co), x[0], '..%#x' % x[-1])))
            for kind, x, y in diff:
                w = next((w for w in ok if re.fullmatch(w[0], st) and re.fullmatch(w[1], name + ' ' + node) and re.fullmatch(w[2], kind)), None)
                if w: used.add(tuple(w))
                if kind != 'stock oops' and not w: bad += 1
                if not w or show: print('%s: %s %s, %s (%s): %s: stock %s, ours %s' % (soc, 'known' if w else 'note' if kind == 'stock oops' else 'RED', st, name, node, kind, x, y))
        for s, sn in ((V, a), (O, b)):          # cat of every proc file
            for name in sorted({v[0] for v in s.k.res['proc node'].values() if v[2]} - {'isp-m0-cmd'}):
                s.k.restore(sn); r = s.k.outcome(s.k.read_proc, name); total += s is O; text = text or len(str(r)) > 200
                if 'OOPS' in str(r) and (s is O or show): bad += s is O; print('%s: %s %s, cat of %s: %s' % (soc, 'RED' if s is O else 'note stock', st, name, r[:250]))
        V.k.restore(a); O.k.restore(b)
    if not text: print('%s: RED no proc file had any text' % soc); bad += 1
    print('%s: %d calls in 6 states, %d wrong, %.0f s' % (soc, total, bad, time.time() - t), flush=True)
    for w in ok:
        if tuple(w) not in used: print('%s: RED row of calls_known.txt not needed any more: %s' % (soc, ' | '.join(w[:3]))); bad += 1
    if soc in ('t10', 't20'):
        x = twice(C(soc, d, binf)); bad += len(x)
        if x: print('%s: RED two programs stop channel 0 at once: %s' % (soc, '; '.join(x[:6])))
    n, p, b = second(C(soc, d, binf)); total = len(b)
    for x in b[:12]: print('%s: RED %s by another program during the stop (%s): %s' % ((soc, x[0], x[1]) + (x[2][:200],)))
    print('%s: %d stops with a call of another program in between (%d places), %d wrong, %.0f s' % (soc, n, p, total, time.time() - t)); return int(bool(bad or b))


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
