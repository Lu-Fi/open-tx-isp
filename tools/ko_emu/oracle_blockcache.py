#!/usr/bin/env python3
"""oracle_blockcache.py: per-block pass cache of the nightly binary-oracle blocks (openimp #1450, 2026-12-14).

What passed stays proven: a hand/generated block (tests/<soc>_binoracle/<block>.conf, run.sh) that passed is not run
again while its KEY is unchanged.  Only passes are cached; failed, new, changed and uncached blocks always run.

KEY of a block = sha1 of
  BASE   vendor ko (md5), compiler version, SDK pin, N/MUT_N, run.sh and the other harness files of the test dir
         (*.sh *.py *.h Makefile globals.c), tests/t33_binoracle harness (*.sh *.py), the import closure of
         tools/ko_emu/t33_binoracle.py (+ the *.tsv/*.txt data files there), tests/t20_fw (T10/T20), driver/common,
         driver/include and the non-.c files of driver/<soc>
  block  the .conf text (spec, FUNCS, MUTATIONS) and, for SRC=<x>.c blocks, that file
  code   T10/T20 style blocks (no SRC=): the oracle_fncache key of every firmware function the conf names plus the
         function each mutation text lives in (a mutation is applied to the first occurrence of its text), i.e. the
         function's own body and everything it reaches (callees, tables, macros, preprocessor lines).  A change of a
         function no block covers changes no key.
         SRC= blocks (T31/T32/T33 hand blocks): every file of driver/<soc> (coarse, still one mechanism).
No key (unparsable source, name not found, mutation text not found) = the block always runs.

  plan   -> writes the list of blocks to run, their keys, and the pass lines of the cached ones
  record -> after the run: pass (log shows PASS, not SKIP) stores the key, anything else drops the entry
ORACLE_NOCACHE=1 (or --nocache): plan runs everything and record stores nothing stale (it still records passes).
"""
import argparse, glob, hashlib, os, re, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
FW_SRC = 'driver/t20'   # the Apical units: every file there that includes tx_isp_t20_int.h


def sha(*parts):
    h = hashlib.sha1()
    for p in parts:
        h.update(p if isinstance(p, bytes) else p.encode('utf-8', 'replace')); h.update(b'\0')
    return h.hexdigest()


def fsha(path):
    try:
        return hashlib.sha1(open(path, 'rb').read()).hexdigest()
    except OSError:
        return '-'


def tree_sha(root, keep):
    """sha of every file under ROOT (sorted) for which keep(relpath)"""
    out = []
    for d, ds, fs in os.walk(root):
        ds[:] = sorted(x for x in ds if x != 'build' and not x.startswith('.git'))
        for f in sorted(fs):
            p = os.path.join(d, f); r = os.path.relpath(p, root)
            if keep(r):
                out.append(r + ' ' + fsha(p))
    return sha('\n'.join(out))


def tool_closure(here):
    """tools/ko_emu files the harness (t33_binoracle.py) depends on: import closure + data files"""
    mods = {f[:-3] for f in os.listdir(here) if f.endswith('.py')}; seen = set(); todo = ['t33_binoracle']
    while todo:
        m = todo.pop()
        if m in seen or m not in mods:
            continue
        seen.add(m); t = open(os.path.join(here, m + '.py'), errors='replace').read()
        for x in re.findall(r'(?m)^\s*(?:from\s+(\w+)\s+import|import\s+([\w, ]+))', t):
            todo += (x[0] or x[1]).replace(' ', '').split(',')
        todo += [x[:-3] for x in re.findall(r"""['"](\w+\.py)['"]""", t)]
    return sorted([m + '.py' for m in seen] + [f for f in os.listdir(here) if f.endswith(('.tsv', '.txt'))])


def cc_version(cc):
    try:
        return subprocess.run([cc, '--version'], capture_output=True, text=True, timeout=20).stdout.split('\n')[0]
    except Exception:
        return 'cc?'


def base_key(a):
    wt = a.wt; td = os.path.join(wt, 'tests', a.testdir)
    ko = hashlib.md5(open(a.ko, 'rb').read()).hexdigest() if os.path.exists(a.ko) else '-'
    ke = os.path.join(wt, 'tools', 'ko_emu')
    tools = ' '.join(f + ' ' + fsha(os.path.join(ke, f)) for f in tool_closure(ke))
    th = lambda r: '/' not in r and (r.endswith(('.sh', '.py', '.h')) or r in ('Makefile', 'globals.c'))
    parts = [ko, os.path.basename(os.path.dirname(os.path.dirname(a.cc))), cc_version(a.cc), a.pin or '-',
             os.environ.get('N', ''), os.environ.get('MUT_N', ''), tools,
             tree_sha(td, th), tree_sha(os.path.join(wt, 'tests', 't33_binoracle'), th),
             tree_sha(os.path.join(wt, 'tests', 't20_fw'), lambda r: True) if os.path.isdir(os.path.join(wt, 'tests', 't20_fw')) else '-',
             tree_sha(os.path.join(wt, 'driver', 'common'), lambda r: True) if os.path.isdir(os.path.join(wt, 'driver', 'common')) else '-',
             tree_sha(os.path.join(wt, 'driver', 'include'), lambda r: True) if os.path.isdir(os.path.join(wt, 'driver', 'include')) else '-',
             tree_sha(os.path.join(wt, 'driver', a.soc), lambda r: not r.endswith('.c')) if os.path.isdir(os.path.join(wt, 'driver', a.soc)) else '-']
    return sha(*parts)


def mutations(conf_text):
    m = re.search(r"(?ms)^MUTATIONS='(.*?)'", conf_text)
    return [x for x in (m.group(1).split('\n') if m else []) if x.strip()]


class Fine:
    """function-level keys of the T10/T20 firmware source of the tree"""

    def __init__(self, wt, soc):
        self.ok = False
        import glob
        fs = [f for f in sorted(glob.glob(os.path.join(wt, FW_SRC, 'tx_isp_t20_*.c'))) if '"tx_isp_t20_int.h"' in open(f, errors='replace').read()]
        if not fs:
            return
        p = os.path.join(wt, FW_SRC, 'tx_isp_t20_int.h'); fs = [f for f in [p] if os.path.exists(f)] + fs
        import oracle_fncache as fc, oracle_specgen as og
        self.text = ''.join(open(f, errors='replace').read() for f in fs); self.defs = og.c_defs(self.text)
        inc = [os.path.join(wt, d) for d in ('driver/t20', 'driver/include', 'driver/common')]
        self.keys = fc.function_keys(self.text, 'blockcache', None, p, inc)
        self.ok = self.keys is not None

    def covered(self, conf_text):
        names = set(re.findall(r'[A-Za-z_]\w*', conf_text)) & set(self.keys)
        for m in mutations(conf_text):
            a = m.split('|', 1)[0]; start = 0
            mm = re.match(r'@(\w+):(.*)', a, re.S)
            if mm:
                d = re.search(r'^[A-Za-z].*\b%s\([^;]*$' % mm.group(1), self.text, re.M)
                if not d:
                    return None
                start, a = d.start(), mm.group(2)
            i = self.text.find(a, start)
            if i < 0:
                return None
            for n, d in self.defs.items():
                if d['start'] <= i <= d['b1'] and n in self.keys:
                    names.add(n)
        return names or None


def block_key(a, base, fine, b):
    ct = open(os.path.join(a.wt, 'tests', a.testdir, b + '.conf'), errors='replace').read()
    parts = [base, b, ct]
    m = re.search(r'(?m)^SRC=(\S+)', ct)
    if m:                                    # hand block of its own .c: that file + the whole driver dir of the SoC
        parts.append(fsha(os.path.join(a.wt, 'tests', a.testdir, m.group(1))))
        parts.append(tree_sha(os.path.join(a.wt, 'driver', a.soc), lambda r: True))
    else:
        if fine is None or not fine.ok:
            return None
        cov = fine.covered(ct)
        if not cov:
            return None
        parts += ['%s:%s' % (n, fine.keys[n]) for n in sorted(cov)]
    return sha(*parts)[:20]


def load(path):
    out = {}
    try:
        for ln in open(path):
            c = ln.rstrip('\n').split('\t')
            if len(c) >= 4:
                out[c[0]] = c
    except OSError:
        pass
    return out


def save(path, ent):
    tmp = path + '.new'
    with open(tmp, 'w') as f:
        for b in sorted(ent):
            f.write('\t'.join(ent[b]) + '\n')
    os.replace(tmp, path)


def cmd_plan(a):
    blocks = [x.strip() for x in open(a.list) if x.strip()]
    nocache = a.nocache or bool(os.environ.get('ORACLE_NOCACHE'))
    cache = load(a.cache); base = base_key(a)
    fine = None
    try:
        fine = Fine(a.wt, a.soc)
    except Exception as e:
        print('blockcache: function keys unavailable (%s), SRC blocks only' % e, file=sys.stderr)
    run, cached, keys = [], [], []
    for b in blocks:
        try:
            k = block_key(a, base, fine, b)
        except Exception as e:
            print('blockcache: no key for %s (%s)' % (b, e), file=sys.stderr); k = None
        keys.append('%s\t%s' % (b, k or '-'))
        c = cache.get(b)
        if not nocache and k and c and c[1] == k and c[2] == 'pass':
            cached.append('%s\tpass\tcached key=%s proven=%s' % (b, k, c[3]))
        else:
            run.append(b)
    open(a.run, 'w').write(''.join(x + '\n' for x in run)); open(a.keys, 'w').write(''.join(x + '\n' for x in keys))
    open(a.cached, 'w').write(''.join(x + '\n' for x in cached))
    print('blockcache: %d blocks, %d cached pass (skipped), %d to run%s' % (len(blocks), len(cached), len(run), ' (NOCACHE)' if nocache else ''))


def cmd_record(a):
    keys = dict(x.rstrip('\n').split('\t', 1) for x in open(a.keys) if '\t' in x)
    run = [x.strip() for x in open(a.run) if x.strip()]
    res = {}
    for ln in open(a.blocks):
        c = ln.rstrip('\n').split('\t')
        if len(c) >= 2:
            res[c[0]] = c[1]
    cache = load(a.cache); day = time.strftime('%Y-%m-%d'); n = 0
    for b in run:
        k = keys.get(b, '-')
        log = os.path.join(a.logdir, b.replace('/', '_') + '.log')
        txt = open(log, errors='replace').read() if os.path.exists(log) else ''
        if res.get(b) == 'pass' and k != '-' and re.search(r': PASS\s*$', txt, re.M):
            cache[b] = [b, k, 'pass', day]; n += 1
        else:
            cache.pop(b, None)
    save(a.cache, cache)
    print('blockcache: %d passes recorded, %d entries' % (n, len(cache)))


def main():
    ap = argparse.ArgumentParser(); sp = ap.add_subparsers(dest='cmd', required=True)
    p = sp.add_parser('plan')
    for x in ('wt', 'testdir', 'soc', 'ko', 'cc', 'cache', 'list', 'run', 'keys', 'cached'):
        p.add_argument('--' + x, required=True)
    p.add_argument('--pin', default=''); p.add_argument('--nocache', action='store_true')
    r = sp.add_parser('record')
    for x in ('cache', 'keys', 'run', 'blocks', 'logdir'):
        r.add_argument('--' + x, required=True)
    a = ap.parse_args()
    {'plan': cmd_plan, 'record': cmd_record}[a.cmd](a)


if __name__ == '__main__':
    main()
