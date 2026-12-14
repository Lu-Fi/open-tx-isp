#!/usr/bin/env python3
"""openimp #1452: host selftest of the WHY of the oracle caches (the dry plan of the status dashboard).
oracle_fncache.plan_why: new / never_run / failed_last / code_changed / callee_changed / base_changed[x] / no_key, and the
same function set as plan(); an old cache without .parts says no_key.  oracle_blockcache.decide: the same reasons per block."""
import argparse, os, shutil, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__)); KO = os.path.join(HERE, '..', 'tools', 'ko_emu'); sys.path.insert(0, KO)
import oracle_fncache as fc, oracle_blockcache as bc
fails = []


def check(name, cond):
    print('%s %s' % ('ok  ' if cond else 'FAIL', name))
    if not cond:
        fails.append(name)


C0 = 'static int leaf(int x) { return x + 1; }\nint mid(int x) { return leaf(x) * 2; }\nint other(int x) { return x - 3; }\nint third(int x) { return x ^ 5; }\n'
ROW = ['f', 'EQUAL', '0', '0', '0', '0', '-', 'ok']
FNS = ['mid', 'other', 'third']


def keys(text, base='b'):
    p = {}; k = fc.function_keys(text, base, set(FNS), None, (), p); return k, p


def entries(k, tmo=()):
    return {f: (k[f], 1, set(), ROW[:7] + ['TIMEOUT' if f in tmo else 'ok']) for f in FNS}


def why(text, prev, pp, bnew, base='b', seen=True, bold=None):
    k, p = keys(text, base)
    kp = {f: p[f] + ':s' for f in p}
    return fc.plan_why(k, prev, FNS, kp, pp, bnew, seen)


tmp = tempfile.mkdtemp(prefix='why1452.')
try:
    k0, p0 = keys(C0); ent = entries(k0); fcache = tmp + '/u.fn.tsv'
    bold = {'tool': 'aa', 'vendor-ko': 'bb'}
    fc.save(fcache, ent, {f: p0[f] + ':s|' + ','.join('%s=%s' % kv for kv in sorted(bold.items())) for f in FNS})
    prev = fc.load(fcache); pp = fc.load_parts(fcache)
    check('nothing changed -> no re-run', why(C0, prev, pp, bold) == {})
    check('plan() is the key set of plan_why', fc.plan(keys(C0)[0], prev, FNS) == set())
    check('own body -> code_changed', why(C0.replace('x - 3', 'x - 4'), prev, pp, bold) == {'other': 'code_changed'})
    w = why(C0.replace('x + 1', 'x + 2'), prev, pp, bold)
    check('callee body -> callee_changed for the caller, code_changed for the callee only if listed',
          w.get('mid') == 'callee_changed' and 'other' not in w)
    check('base part -> base_changed[tool] for all', why(C0, prev, pp, dict(bold, tool='zz'), base='b2') ==
          {f: 'base_changed[tool]' for f in FNS})
    check('two base parts named', why(C0, prev, pp, {'tool': 'q', 'vendor-ko': 'r'}, base='b3')['mid'] == 'base_changed[tool/vendor-ko]')
    check('new function / never_run', why(C0, {f: prev[f] for f in FNS[:2]}, pp, bold) == {'third': 'new'} and
          set(why(C0, {}, pp, bold, seen=False).values()) == {'never_run'})
    check('TIMEOUT row -> failed_last', why(C0, dict(prev, third=(prev['third'][0], 1, set(), ROW[:7] + ['TIMEOUT'])), pp, bold) == {'third': 'failed_last'})
    check('unit does not parse -> no_key', set(fc.plan_why(None, prev, FNS).values()) == {'no_key'})
    os.remove(fcache + '.parts')
    check('old cache (no .parts): key change says no_key', why(C0.replace('x - 3', 'x - 4'), prev, fc.load_parts(fcache), bold) == {'other': 'no_key'})
    # blocks
    wt = tmp + '/wt'; td = wt + '/tests/t10_binoracle'
    os.makedirs(td); os.makedirs(wt + '/driver/t20'); os.makedirs(wt + '/tools'); os.symlink(os.path.realpath(KO), wt + '/tools/ko_emu')
    FW = 'static int base1(void) { return 7; }\nstatic int leaf(int x)\n{\n\treturn x + base1();\n}\nint mid(int x) { return leaf(x) * 2; }\nint other(int x) { return x - 3; }\n'
    open(wt + '/driver/t20/tx_isp_t20_firmware.c', 'w').write(FW); open(td + '/run.sh', 'w').write('#!/bin/sh\n')
    open(td + '/blkA.conf', 'w').write("FUNCS='\nmid mid v0 r:0:9\n'\nMUTATIONS='\nleaf(x) * 2|leaf(x) * 3\n'\n")
    open(td + '/blkB.conf', 'w').write("FUNCS='\nother other v0 r:0:9\n'\nMUTATIONS='\nreturn x -|return 1 -\n'\n")
    ko = tmp + '/ko'; open(ko, 'w').write('ko'); cc = tmp + '/bin/mipsel-linux-gcc'; os.makedirs(tmp + '/bin'); open(cc, 'w').write('#!/bin/sh\necho gcc 1\n'); os.chmod(cc, 0o755)
    a = argparse.Namespace(wt=wt, testdir='t10_binoracle', soc='t20', ko=ko, cc=cc, pin='p1')

    def dec(cache=None, nocache=False):
        return {b: r for b, k, p, r, bn in bc.decide(a, ['blkA', 'blkB'], nocache, cache if cache is not None else {})}

    def rec():
        out = {}
        for b, k, p, r, bn in bc.decide(a, ['blkA', 'blkB'], False, {}):
            out[b] = [b, k, 'pass', '2026-12-14', bc.pstr(dict(p, **{'b:' + g: v for g, v in bn.items()}))]
        return out
    check('no cache file -> never_run', set(dec().values()) == {'never_run'})
    c = rec(); check('cached pass -> no reason', dec(c) == {'blkA': '', 'blkB': ''})
    check('block missing in a non-empty cache -> new', dec({'blkB': c['blkB']})['blkA'] == 'new')
    check('failed row -> failed_last', dec(dict(c, blkA=['blkA', '-', 'fail', 'd', '']))['blkA'] == 'failed_last')
    check('NOCACHE -> base_changed[nocache]', set(dec(c, True).values()) == {'base_changed[nocache]'})
    open(wt + '/driver/t20/tx_isp_t20_firmware.c', 'w').write(FW.replace('return 7', 'return 8'))
    check('callee below the covered functions -> callee_changed, other block cached', dec(c) == {'blkA': 'callee_changed', 'blkB': ''})
    open(wt + '/driver/t20/tx_isp_t20_firmware.c', 'w').write(FW.replace('x - 3', 'x - 4'))
    check('own body -> code_changed', dec(c) == {'blkA': '', 'blkB': 'code_changed'})
    open(wt + '/driver/t20/tx_isp_t20_firmware.c', 'w').write(FW)
    open(td + '/blkB.conf', 'a').write('# edit\n')
    check('conf edit -> code_changed', dec(c)['blkB'] == 'code_changed')
    open(td + '/run.sh', 'w').write('#!/bin/sh\n# h\n')
    check('harness change -> base_changed[harness]', set(dec(c).values()) == {'base_changed[harness]'})
    open(td + '/run.sh', 'w').write('#!/bin/sh\n'); open(ko, 'w').write('ko2')
    check('vendor ko -> base_changed[vendor-ko]', set(dec(c).values()) == {'base_changed[vendor-ko]'})
    open(ko, 'w').write('ko')
    old = {b: v[:4] for b, v in c.items()}; open(td + '/blkB.conf', 'a').write('# 2\n')
    check('pre-#1452 cache entry (no parts) -> no_key', dec(old)['blkB'] == 'no_key' and dec(old)['blkA'] == '')
finally:
    shutil.rmtree(tmp, ignore_errors=True)
if fails:
    print('FAIL\n  ' + '\n  '.join(fails)); sys.exit(1)
print('oracle_plan_why_check: PASS')
