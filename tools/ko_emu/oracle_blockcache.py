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
FW_SRC = 'driver/t20/tx_isp_t20_firmware.c'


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


def base_parts(a):
    """[(group, value)] the base of every block key, in hash order; groups (openimp #1452): vendor-ko, flags (compiler,
    SDK pin, N/MUT_N), tool (tools/ko_emu closure), harness (test dir, t33_binoracle, t20_fw), headers (driver/common,
    driver/include, non-.c of driver/<soc>)"""
    wt = a.wt; td = os.path.join(wt, 'tests', a.testdir)
    ko = hashlib.md5(open(a.ko, 'rb').read()).hexdigest() if os.path.exists(a.ko) else '-'
    ke = os.path.join(wt, 'tools', 'ko_emu')
    tools = ' '.join(f + ' ' + fsha(os.path.join(ke, f)) for f in tool_closure(ke))
    th = lambda r: '/' not in r and (r.endswith(('.sh', '.py', '.h')) or r in ('Makefile', 'globals.c'))
    return [('vendor-ko', ko), ('flags', os.path.basename(os.path.dirname(os.path.dirname(a.cc)))), ('flags', cc_version(a.cc)),
            ('flags', a.pin or '-'), ('flags', os.environ.get('N', '')), ('flags', os.environ.get('MUT_N', '')), ('tool', tools),
            ('harness', tree_sha(td, th)), ('harness', tree_sha(os.path.join(wt, 'tests', 't33_binoracle'), th)),
            ('harness', tree_sha(os.path.join(wt, 'tests', 't20_fw'), lambda r: True) if os.path.isdir(os.path.join(wt, 'tests', 't20_fw')) else '-'),
            ('headers', tree_sha(os.path.join(wt, 'driver', 'common'), lambda r: True) if os.path.isdir(os.path.join(wt, 'driver', 'common')) else '-'),
            ('headers', tree_sha(os.path.join(wt, 'driver', 'include'), lambda r: True) if os.path.isdir(os.path.join(wt, 'driver', 'include')) else '-'),
            ('headers', tree_sha(os.path.join(wt, 'driver', a.soc), lambda r: not r.endswith('.c')) if os.path.isdir(os.path.join(wt, 'driver', a.soc)) else '-')]


def base_key(a, bp=None):
    bp = bp or base_parts(a)
    return sha(*[v for _, v in bp])


def base_named(bp):
    """{group: short hash} of base_parts"""
    g = {}
    for k, v in bp:
        g.setdefault(k, []).append(v)
    return {k: sha(*v)[:8] for k, v in g.items()}


def mutations(conf_text):
    m = re.search(r"(?ms)^MUTATIONS='(.*?)'", conf_text)
    return [x for x in (m.group(1).split('\n') if m else []) if x.strip()]


class Fine:
    """function-level keys of the T10/T20 firmware source of the tree"""

    def __init__(self, wt, soc):
        self.ok = False
        p = os.path.join(wt, FW_SRC)
        if not os.path.exists(p):
            return
        import oracle_fncache as fc, oracle_specgen as og
        self.text = open(p, errors='replace').read(); self.defs = og.c_defs(self.text)
        inc = [os.path.join(wt, d) for d in ('driver/t20', 'driver/include', 'driver/common')]
        self.fparts = {}
        self.keys = fc.function_keys(self.text, 'blockcache', None, p, inc, self.fparts)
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


def block_key(a, base, fine, b, parts=None):
    """key of block B (None = no key); PARTS (a dict) is filled with the named parts the key is made of"""
    ct = open(os.path.join(a.wt, 'tests', a.testdir, b + '.conf'), errors='replace').read()
    parts = {} if parts is None else parts
    parts['conf'] = sha(ct)[:8]
    ps = [base, b, ct]
    m = re.search(r'(?m)^SRC=(\S+)', ct)
    if m:                                    # hand block of its own .c: that file + the whole driver dir of the SoC
        parts['src'] = fsha(os.path.join(a.wt, 'tests', a.testdir, m.group(1)))[:8]
        ps.append(fsha(os.path.join(a.wt, 'tests', a.testdir, m.group(1))))
        ps.append(tree_sha(os.path.join(a.wt, 'driver', a.soc), lambda r: True)); parts['driver'] = ps[-1][:8]
    else:
        if fine is None or not fine.ok:
            return None
        cov = fine.covered(ct)
        if not cov:
            return None
        ps += ['%s:%s' % (n, fine.keys[n]) for n in sorted(cov)]
        for n in sorted(cov):
            parts['f:' + n] = fine.fparts[n].replace(':', '/')
    return sha(*ps)[:20]


def pstr(d):
    return ','.join('%s=%s' % kv for kv in sorted(d.items()))


def pdict(s):
    return dict(x.split('=', 1) for x in s.split(',') if '=' in x)


def why_rerun(cache, b, k, bnamed, parts, nocache):
    """reason why block B runs ('' = cached pass); the SAME decision cmd_plan makes (openimp #1452).  new | never_run |
    failed_last | no_key | base_changed[what] | code_changed | callee_changed"""
    c = cache.get(b)
    if nocache:
        return 'base_changed[nocache]'
    if not k:
        return 'no_key'
    if not c:
        return 'new' if cache else 'never_run'
    if c[2] != 'pass':
        return 'failed_last'
    if c[1] == k:
        return ''
    if len(c) < 5:
        return 'no_key'                      # an entry written before #1452 has no parts: the cause is unknown
    old = pdict(c[4]); full = dict(parts); full.update({'b:' + g: v for g, v in bnamed.items()})
    chg = sorted(g[2:] for g in full if g.startswith('b:') and old.get(g) != full[g])
    if chg:
        return 'base_changed[%s]' % '/'.join(chg)
    own = [n for n in full if n.startswith('f:') and old.get(n, '').split('/')[:1] != full[n].split('/')[:1]]
    if own or any(old.get(n) is None for n in full if n.startswith('f:')) or old.get('conf') != full.get('conf') \
            or old.get('src') != full.get('src') or old.get('driver') != full.get('driver'):
        return 'code_changed'
    return 'callee_changed'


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


def decide(a, blocks, nocache, cache):
    """[(block, key or None, parts, reason)] for BLOCKS: reason '' = cached pass, else why the block runs (see why_rerun).
    cmd_plan and the read-only dry plan of the nightly (oracle_nightly_tools plan-dry) both call this."""
    bp = base_parts(a); base = base_key(a, bp); bn = base_named(bp)
    fine = None
    try:
        fine = Fine(a.wt, a.soc)
    except Exception as e:
        print('blockcache: function keys unavailable (%s), SRC blocks only' % e, file=sys.stderr)
    out = []
    for b in blocks:
        parts = {}
        try:
            k = block_key(a, base, fine, b, parts)
        except Exception as e:
            print('blockcache: no key for %s (%s)' % (b, e), file=sys.stderr); k = None
        out.append((b, k, parts, why_rerun(cache, b, k, bn, parts, nocache), bn))
    return out


def cmd_plan(a):
    blocks = [x.strip() for x in open(a.list) if x.strip()]
    nocache = a.nocache or bool(os.environ.get('ORACLE_NOCACHE'))
    cache = load(a.cache)
    run, cached, keys = [], [], []
    for b, k, parts, why, bn in decide(a, blocks, nocache, cache):
        keys.append('%s\t%s\t%s' % (b, k or '-', pstr(dict(parts, **{'b:' + g: v for g, v in bn.items()}))))
        if why:
            run.append(b)
        else:
            cached.append('%s\tpass\tcached key=%s proven=%s' % (b, k, cache[b][3]))
    open(a.run, 'w').write(''.join(x + '\n' for x in run)); open(a.keys, 'w').write(''.join(x + '\n' for x in keys))
    open(a.cached, 'w').write(''.join(x + '\n' for x in cached))
    print('blockcache: %d blocks, %d cached pass (skipped), %d to run%s' % (len(blocks), len(cached), len(run), ' (NOCACHE)' if nocache else ''))


def cmd_record(a):
    kp = {}
    for x in open(a.keys):
        c = x.rstrip('\n').split('\t')
        if len(c) >= 2:
            kp[c[0]] = (c[1], c[2] if len(c) > 2 else '')
    keys = {b: v[0] for b, v in kp.items()}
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
            cache[b] = [b, k, 'pass', day, kp.get(b, ('', ''))[1]]; n += 1
        else:
            cache[b] = [b, '-', 'fail', day, '']          # kept (openimp #1452) so a dry plan can say failed_last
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
