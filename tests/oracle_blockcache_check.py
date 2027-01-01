#!/usr/bin/env python3
"""openimp #1450: host selftest of the per-block oracle pass cache (tools/ko_emu/oracle_blockcache.py).
Synthetic tree: an unchanged passing block is skipped; a touched covered function (own body or a callee) runs the
blocks that cover it and only those; a failed, a SKIPped, a new and a changed-conf block run; comments are no change;
ORACLE_NOCACHE=1 runs everything; a SRC= hand block follows driver/<soc>."""
import os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__)); TOOL = os.environ.get('BLOCKCACHE_TOOL') or os.path.join(HERE, '..', 'tools', 'ko_emu', 'oracle_blockcache.py')
FW = '''#include <linux/kernel.h>
#include "tx_isp_t20_int.h"
static int leaf(int x)
{
	return x + 1;
}
int mid(int x) { return leaf(x) * 2; }
int other(int x) { return x - 3; }
int third(int x) { return x ^ 5; }
'''
fails = []


def check(name, cond):
    print('%s %s' % ('ok  ' if cond else 'FAIL', name))
    if not cond:
        fails.append(name)


def w(p, t):
    os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'w').write(t)


def main():
    R = tempfile.mkdtemp(prefix='bc1450.'); wt = R + '/wt'
    try:
        os.makedirs(wt + '/tools'); os.symlink(os.path.realpath(os.path.join(HERE, '..', 'tools', 'ko_emu')), wt + '/tools/ko_emu')
        fwp = wt + '/driver/t20/tx_isp_t20_util.c'; w(fwp, FW)
        td = wt + '/tests/t10_binoracle'; w(td + '/run.sh', '#!/bin/sh\n')
        w(td + '/blkA.conf', "FUNCS='\nmid mid v0 r:0:9\n'\nMUTATIONS='\nleaf(x) * 2|leaf(x) * 3\n'\n")
        w(td + '/blkB.conf', "FUNCS='\nother other v0 r:0:9\n'\nMUTATIONS='\nreturn x -|return 1 -\n'\n")
        w(td + '/blkC.conf', "FUNCS='\nthird third v0 r:0:9\n'\nMUTATIONS='\nx ^ 5|x ^ 6\n'\n")
        w(wt + '/tests/t31_binoracle/hand.c', 'int hand(void) { return 1; }\n')
        w(wt + '/tests/t31_binoracle/hand.conf', "SRC=hand.c\nFUNCS='\nhand hand v0\n'\nMUTATIONS='\nreturn 1|return 2\n'\n")
        w(wt + '/driver/t31/x.c', 'int x;\n')
        ko = R + '/ko'; w(ko, 'ko'); cc = R + '/bin/mipsel-linux-gcc'; w(cc, '#!/bin/sh\necho gcc-fake 1\n'); os.chmod(cc, 0o755)
        cache = R + '/cache.tsv'; logs = R + '/logs'; os.makedirs(logs)

        def plan(testdir, soc, blocks, env=None):
            lst = R + '/list'; open(lst, 'w').write('\n'.join(blocks) + '\n')
            e = dict(os.environ); e.pop('ORACLE_NOCACHE', None); e.update(env or {})
            r = subprocess.run([sys.executable, TOOL, 'plan', '--wt', wt, '--testdir', testdir, '--soc', soc, '--ko', ko, '--cc', cc, '--pin', 'p1',
                                '--cache', cache, '--list', lst, '--run', R + '/run', '--keys', R + '/keys', '--cached', R + '/cached'],
                               capture_output=True, text=True, env=e)
            assert r.returncode == 0, r.stderr
            if r.stderr: print("ERR", r.stderr[-300:])
            return [x.strip() for x in open(R + '/run')], [x.split('\t')[0] for x in open(R + '/cached')]

        def record(results, logtxt='t10_binoracle x: PASS\n'):
            run = [x.strip() for x in open(R + '/run')]
            open(R + '/blocks', 'w').write(''.join('%s\t%s\t\n' % (b, results.get(b, 'pass')) for b in run))
            for b in run:
                open('%s/%s.log' % (logs, b), 'w').write(results.get('log:' + b, logtxt))
            subprocess.run([sys.executable, TOOL, 'record', '--cache', cache, '--keys', R + '/keys', '--run', R + '/run', '--blocks', R + '/blocks', '--logdir', logs],
                           check=True, capture_output=True)

        B = ['blkA', 'blkB', 'blkC']
        run, cached = plan('t10_binoracle', 't10', B); check('first run: every block runs', run == B and not cached)
        record({}); run, cached = plan('t10_binoracle', 't10', B); check('unchanged passing blocks are skipped', run == [] and cached == B)
        w(fwp, open(fwp).read().replace('return x + 1;', 'return x + 7;'))
        run, cached = plan('t10_binoracle', 't10', B); check('touched callee runs its caller block only', run == ['blkA'] and cached == ['blkB', 'blkC'])
        record({'blkA': 'fail'}); run, cached = plan('t10_binoracle', 't10', B); check('failed block runs again', run == ['blkA'])
        record({'log:blkA': 't10_binoracle blkA: SKIP (env)\n'}); run, _ = plan('t10_binoracle', 't10', B); check('a skipped run (rc 0, no PASS) is not cached', run == ['blkA'])
        record({}); run, _ = plan('t10_binoracle', 't10', B); check('re-pass caches it', run == [])
        w(fwp, open(fwp).read().replace('return x - 3;', '/* note */ return x - 3; /* more */').replace('int third', '\nint third'))
        run, _ = plan("t10_binoracle", "t10", B); check('comment / blank-line change is no change', run == [])
        w(fwp, open(fwp).read().replace('return x - 3;', 'return x - 2;'))
        run, cached = plan('t10_binoracle', 't10', B); check('touched own body runs that block only', run == ['blkB'])
        record({}); w(td + '/blkC.conf', open(td + '/blkC.conf').read() + '# edit\n')
        run, _ = plan('t10_binoracle', 't10', B); check('changed conf runs', run == ['blkC'])
        record({}); w(td + '/blkD.conf', "FUNCS='\nthird third v0\n'\nMUTATIONS='\nx ^ 5|x ^ 7\n'\n")
        run, _ = plan('t10_binoracle', 't10', B + ['blkD']); check('new block runs', run == ['blkD'])
        record({}); run, cached = plan('t10_binoracle', 't10', B + ['blkD'], {'ORACLE_NOCACHE': '1'})
        check('ORACLE_NOCACHE=1 runs everything', run == B + ['blkD'] and not cached)
        w(td + '/run.sh', '#!/bin/sh\n# harness changed\necho x\n'); run, _ = plan('t10_binoracle', 't10', B + ['blkD']); check('harness change runs all', run == B + ['blkD'])
        w(td + '/blkE.conf', "FUNCS='\nnosuch nosuch v0\n'\nMUTATIONS='\nzzz|yyy\n'\n")
        run, _ = plan('t10_binoracle', 't10', ['blkE']); check('no key (mutation text not found) always runs', run == ['blkE'])
        ko2 = R + '/ko2'; w(ko2, 'ko2'); record({})
        # SRC= hand block follows driver/<soc>
        run, _ = plan('t31_binoracle', 't31', ['hand']); record({}); run2, c2 = plan('t31_binoracle', 't31', ['hand'])
        check('hand block: second run cached', run == ['hand'] and c2 == ['hand'])
        w(wt + '/driver/t31/x.c', 'int x = 1;\n'); run3, _ = plan('t31_binoracle', 't31', ['hand']); check('hand block: driver/<soc> change runs', run3 == ['hand'])
    finally:
        shutil.rmtree(R, ignore_errors=True)
    print('oracle_blockcache_check: %s' % ('FAIL ' + ', '.join(fails) if fails else 'PASS'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
