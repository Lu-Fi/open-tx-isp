#!/usr/bin/env python3
# oracle_forwarder_1844_check.py [--mutate]   (Lu-Fi/openimp #1844, user OK 2026-12-23, strict form)
# tools/ko_emu/oracle_auto.py: a pure forwarder (body = exactly one call + return, vendor-equal, no own mutation site)
# is PROVEN only when, in the SAME run, a mutant of its callee (RUN-OURS helper) dies through exactly that forwarder's
# spec; log "FORWARDER-PROVEN <fn> via <helper> mutant <N>".  An extra statement, a surviving helper mutant or an
# UNGEN row give no exception.  --mutate: each piece broken in a copy of oracle_auto.py must fail.
import io, os, re, subprocess, sys, contextlib, importlib.util
HERE = os.path.dirname(os.path.abspath(__file__)); KO = os.path.join(HERE, '..', 'tools', 'ko_emu')


def check(path):
    sys.path.insert(0, KO)
    spec = importlib.util.spec_from_file_location('oa1844', path); o = importlib.util.module_from_spec(spec); spec.loader.exec_module(o)
    bad = []
    t = lambda c, what: c or bad.append(what)
    t(o.forwarder_callee('int f(int a)\n{\n\treturn g(a, 3); /* asm: x */\n}\n') == 'g', 'pure forwarder not found')
    t(o.forwarder_callee('void f(int a)\n{\n\tg(a);\n\treturn;\n}\n') == 'g', 'void forwarder not found')
    t(o.forwarder_callee('int f(int a)\n{\n\ta++;\n\treturn g(a);\n}\n') is None, 'extra statement accepted')
    t(o.forwarder_callee('int f(int a)\n{\n\treturn g(h(a));\n}\n') is None, 'nested call accepted')
    t(o.forwarder_callee('int f(int a)\n{\n\treturn g(a = 1);\n}\n') is None, 'assignment accepted')
    row = lambda fn, v='EQUAL', m='0/0': [fn, v, 300, 8, 4, 0, m, '']
    fwd = {'f': 'g', 'f2': 'g'}; fk = {}
    o.forwarder_kill(fk, fwd, 'f', 'g', 1, 2)          # helper mutant died through f's spec
    o.forwarder_kill(fk, fwd, 'f2', 'g', 0, 2)         # helper mutant survived f2's spec
    o.forwarder_kill(fk, fwd, 'x', 'g', 1, 2)          # x is no forwarder (extra statement): no record
    o.forwarder_kill(fk, fwd, 'f', 'h', 1, 3)          # a kill through f of another helper does not count
    t(fk == {'f': ('g', 2)}, 'kill records %r' % fk)
    r1, r2, r3, r4, r5 = row('f'), row('f2'), row('x'), row('f', 'UNGEN'), row('f', m='0/2')
    t(o.book_forwarder(r1, fk) and r1[1] == 'PROVEN', 'forwarder with a helper kill not PROVEN')
    t(not o.book_forwarder(r2, fk) and r2[1] == 'EQUAL', 'forwarder with a surviving helper mutant booked')
    t(not o.book_forwarder(r3, fk) and r3[1] == 'EQUAL', 'non-forwarder booked')
    t(not o.book_forwarder(r4, fk) and r4[1] == 'UNGEN', 'UNGEN booked')
    t(not o.book_forwarder(r5, fk), 'forwarder with own (surviving) mutants booked')
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        o.forwarder_log([r1, r2, r3])
    t(buf.getvalue() == 'FORWARDER-PROVEN f via g mutant 2\n', 'log %r' % buf.getvalue())
    src = open(path).read()
    for need in ("forwarder_kill(fkill, fwd, c, h, rc, kround)", "if not book_forwarder(r, fkill):",
                 "forwarder_log(res.values())", "fwd.get(c) == h and c not in sorted(cs)[:4]"):
        t(need in src, 'prove() does not use: ' + need)
    return bad


if len(sys.argv) > 2 and sys.argv[1] == '--one':
    b = check(sys.argv[2]); print('\n'.join(b)); sys.exit(1 if b else 0)
b = check(os.path.join(KO, 'oracle_auto.py'))
if b:
    print('oracle_forwarder_1844_check: FAIL: ' + '; '.join(b)); sys.exit(1)
if '--mutate' in sys.argv:
    import tempfile
    src = open(os.path.join(KO, 'oracle_auto.py')).read(); n = k = 0
    for old, new in ((r"return m.group(1) if m and '=' not in m.group(2) else None", "return m.group(1) if m else None"),
                     ("    if rc == 1 and fwd.get(c) == h and c not in fkill:", "    if fwd.get(c) == h and c not in fkill:"),
                     ("    if r[1] != 'EQUAL' or r[6] != '0/0' or 'empty' in r[7] or r[0] not in fkill:",
                      "    if r[1] != 'EQUAL' or 'empty' in r[7] or r[0] not in fkill:"),
                     ("                    forwarder_kill(fkill, fwd, c, h, rc, kround)\n", ""),
                     ("        forwarder_log(res.values())\n", "")):
        n += 1
        if old not in src:
            print('oracle_forwarder_1844_check: FAIL mutant %d does not apply' % n); sys.exit(1)
        with tempfile.NamedTemporaryFile('w', suffix='.py', dir=KO, delete=False) as fh:
            fh.write(src.replace(old, new, 1)); mp = fh.name
        try:
            dead = subprocess.run([sys.executable, __file__, '--one', mp], capture_output=True).returncode != 0
        finally:
            os.unlink(mp)
        k += dead
        if not dead:
            print('mutant %d survived: %s' % (n, old.strip()[:60]))
    print('oracle_forwarder_1844_check: mutants %d/%d killed' % (k, n))
    if k != n:
        sys.exit(1)
print('oracle_forwarder_1844_check: PASS')
