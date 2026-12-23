#!/usr/bin/env python3
# oracle_t41_datascope_1861_check.py [--mutate]   (Lu-Fi/openimp #1861)
# oracle_t41_vae_direct_1480.py --chain/--defog and oracle_t41_ae_c.py --chain compared every module object of NEW_O
# and BASE_O, also the ones no side wrote (an older BASE_O differs in initial content: 43 false objects).  data_diff
# with the initial images (ours(): init_image) compares only objects written on at least one side and reports the
# untouched-but-different ones as INFO (data_info), never silently.  --mutate: each piece broken must fail.
import contextlib, importlib.util, io, os, subprocess, sys
KO = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu')


def check(path, aec):
    sys.path.insert(0, KO)
    sp = importlib.util.spec_from_file_location('vd1861', path); D = importlib.util.module_from_spec(sp); sp.loader.exec_module(D)
    bad = []; t = lambda c, w: c or bad.append(w)
    w = lambda *v: ([*v], b'')
    new0 = {'u': w(1), 'wr': w(5), 'same': w(7), 'onlyb': w(0)}
    base0 = {'u': w(2), 'wr': w(5), 'same': w(7), 'onlyb': w(0)}
    new = dict(new0, wr=w(6)); base = dict(base0, wr=w(9))           # wr written on both sides, differs; u untouched
    base2 = dict(base0, onlyb=w(3))                                    # onlyb written by BASE only
    t(D.data_diff(new, base) == ['u', 'wr'], 'without initial images the old full compare changed: %r' % D.data_diff(new, base))
    D.UNTOUCHED.clear()
    t(D.data_diff(new, base, new0, base0) == ['wr'], 'scoped compare: %r' % D.data_diff(new, base, new0, base0))
    t(D.data_diff(new0, base2, new0, base0) == ['onlyb'], 'a one-side write is not compared')
    D.UNTOUCHED.clear(); D.data_diff(new, base, new0, base0)
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        D.data_info('chain')
    t(buf.getvalue().startswith('chain: INFO 1 objects differ between NEW_O and BASE_O only in their initial content') and ' u' in buf.getvalue(),
      'untouched object not reported as INFO: %r' % buf.getvalue())
    t(not D.UNTOUCHED, 'data_info does not clear')
    src = open(path).read(); asrc = open(aec).read()
    for need in ("    e.init_image = e.data_image()", "dd = data_diff(x[3], y[3], eo.init_image, eb.init_image)",
                 "dd = data_diff(x[2], y[2], eo.init_image, eb.init_image)", "    data_info('chain')", "    data_info('defog')"):
        t(need in src, 'oracle_t41_vae_direct_1480.py lacks: ' + need)
    for need in ("dd = D.data_diff(x[3], y[3], eo.init_image, eb.init_image)", "D.data_info('chain %s' % vname)"):
        t(need in asrc, 'oracle_t41_ae_c.py lacks: ' + need)
    return bad


V, AE = os.path.join(KO, 'oracle_t41_vae_direct_1480.py'), os.path.join(KO, 'oracle_t41_ae_c.py')
if len(sys.argv) > 3 and sys.argv[1] == '--one':
    b = check(sys.argv[2], sys.argv[3]); print('\n'.join(b)); sys.exit(1 if b else 0)
try:
    import unicorn, elftools  # noqa: F401
except ImportError:
    print('oracle_t41_datascope_1861_check: SKIP (python3 unicorn/pyelftools)'); sys.exit(0)
b = check(V, AE)
if b:
    print('oracle_t41_datascope_1861_check: FAIL: ' + '; '.join(b)); sys.exit(1)
if '--mutate' in sys.argv:
    import tempfile
    n = k = 0
    for f, old, new in ((V, "    keep = [n for n in raw if new.get(n) != new0.get(n) or base.get(n) != base0.get(n)]",
                         "    keep = [n for n in raw if new.get(n) != new0.get(n)]"),
                        (V, "    UNTOUCHED.update(set(raw) - set(keep))\n", ""),
                        (V, "    data_info('defog')\n", ""),
                        (AE, "D.data_info('chain %s' % vname)", "None"),
                        (V, "dd = data_diff(x[3], y[3], eo.init_image, eb.init_image)", "dd = data_diff(x[3], y[3])")):
        n += 1; src = open(f).read()
        if old not in src:
            print('oracle_t41_datascope_1861_check: FAIL mutant %d does not apply' % n); sys.exit(1)
        with tempfile.NamedTemporaryFile('w', suffix='.py', dir=KO, delete=False) as fh:
            fh.write(src.replace(old, new, 1)); mp = fh.name
        try:
            args = [mp, AE] if f == V else [V, mp]
            dead = subprocess.run([sys.executable, __file__, '--one'] + args, capture_output=True).returncode != 0
        finally:
            os.unlink(mp)
        k += dead
        if not dead:
            print('mutant %d survived: %s' % (n, old.strip()[:60]))
    print('oracle_t41_datascope_1861_check: mutants %d/%d killed' % (k, n))
    if k != n:
        sys.exit(1)
print('oracle_t41_datascope_1861_check: PASS')
