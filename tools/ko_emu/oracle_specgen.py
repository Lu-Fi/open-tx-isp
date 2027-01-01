#!/usr/bin/env python3
"""oracle_specgen.py: generate T10/T20 binary-oracle blocks automatically (openimp #539, step 5 of audit/delift/PLAN-ALL.md).

For every function NAME of a name list that both our firmware object (tests/t20_fw build) and the vendor tx-isp-tNN.ko define:
  1. prototype (arg / return kinds) from the joined T20 firmware (tests/t20_fw/onefile.sh)
  2. the base spec (RET/ARG kinds, CALLS, GLOBAL, REGWIN, NOP) comes from tools/ko_emu/specgen.py gen, the ONE generator
     path for all SoCs (it reads the relocations of the function's byte range when the object has one shared .text)
  3. argument ladder: wide u32 edges first, then narrower ranges (r:0:0xffff .. r:0:1), pointers buf:512 then out:512; the first
     level without a mismatch wins when every wider level only failed by BOTH sides stopping (invalid input); a mismatch of
     another kind at every level is reported as a vendor deviation candidate
  4. mutants made from the C text of the function (compare flipped, constant +1, store dropped), sampled over distinct lines,
     built and run; survivors are dropped, a block is kept when >= min(4, pool) mutants are caught and <= 2 survive
  5. verdict booked only when: compare non-empty (the return value takes >1 values, a buffer / global changes or calls are
     recorded), mutants caught, branch-edge coverage of the vendor function reported (from Unicorn's executed addresses)
Writes <out>/<fn>.conf (tests/t10_binoracle format, run by run.sh gen10/<fn>) and <out>/RESULTS.tsv.
usage: oracle_specgen.py --oem KO --cc CC --tree TREE --out DIR --names FILE [--jobs 8] [--n 1000] [--src REL] [--limit K]"""
import argparse, collections, json, multiprocessing, os, re, shutil, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import specgen
SRC_DEFAULT = 'tests/t20_fw/build/onefile.c'   # written by tests/t20_fw/onefile.sh
REGWIN_FN = {'system_isp_read_8', 'system_isp_read_16', 'system_isp_read_32', 'system_isp_write_8', 'system_isp_write_16', 'system_isp_write_32'}
LEVELS = [None, 0xffff, 0xff, 0x3f, 7, 3, 1]


# ---------------------------------------------------------------- C source
def blank(t):
    t = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), t, flags=re.S)
    return re.sub(r'//[^\n]*', lambda m: ' ' * len(m.group(0)), t)


def c_defs(text):
    """name -> dict(ret, params, def_start (line start), b0, b1 (body offsets, {} excluded))"""
    t = blank(text); out = {}
    for m in re.finditer(r'(?m)^((?:static\s+|inline\s+|__attribute__\(\([^)]*\)\)\s*)*)([A-Za-z_][\w \t\*]*?)\b([A-Za-z_]\w*)\s*\(([^;{}()]*(?:\([^)]*\)[^;{}()]*)*)\)\s*\{', t):
        i = m.end(); d = 1
        while i < len(t) and d:
            d += (t[i] == '{') - (t[i] == '}'); i += 1
        out.setdefault(m.group(3), dict(ret=m.group(2).strip(), params=m.group(4).strip(), start=m.start(), b0=m.end(), b1=i - 1))
    return out


def scalar_kind(ty):
    ty = re.sub(r'\b(const|volatile|register|unsigned|signed)\b', ' ', ty).split()
    ty = ' '.join(ty) or 'int'
    if ty in ('u8', 'uint8_t', 'char', 'bool', '_Bool', 's8', 'int8_t'): return 8
    if ty in ('u16', 'uint16_t', 's16', 'int16_t', 'short', 'short int'): return 16
    if ty in ('u64', 'uint64_t', 's64', 'int64_t', 'long long', 'unsigned long long'): return 64
    if 'struct' in ty.split() or ty in ('float', 'double') or '(' in ty: return None
    return 32


def parse_proto(d):
    ps = d['params']
    args = []
    if ps in ('', 'void'):
        return args, d['ret']
    for p in re.split(r',(?![^()]*\))', ps):
        p = p.strip()
        if '(*' in p or '...' in p:
            return None, 'fnptr'
        if '*' in p or '[' in p:
            args.append(('ptr', re.sub(r'\b[A-Za-z_]\w*\s*(\[.*)?$', '', p).strip()))
        else:
            ty = re.sub(r'\s*\b[A-Za-z_]\w*$', '', p) if re.search(r'\s\w+$', p) else p
            k = scalar_kind(ty)
            if k is None:
                return None, 'argtype ' + p
            args.append(('int', k))
    return args, d['ret']


def ret_kind(ret):
    if '*' in ret: return 'v0'
    r = re.sub(r'\b(static|inline|const|extern|volatile)\b', ' ', ret).split()
    r = ' '.join(r)
    if r == 'void': return 'none'
    k = scalar_kind(r)
    return {8: 'u8', 16: 'u16', 64: 'v0v1'}.get(k, 'v0') if k else 'v0'


def spec_line(head, rk, lvl, ptr):
    """the specgen function line with the ladder applied: scalars capped at LEVELS[lvl], pointers pbuf:512 -> ptr:512, RET rk"""
    f = head.split()
    toks = []
    for a in f[3:]:
        if a == 'u32' and LEVELS[lvl] is not None:
            a = 'r:0:%#x' % LEVELS[lvl]
        elif a.startswith('r:0:') and LEVELS[lvl] is not None:
            a = 'r:0:%#x' % min(int(a[4:], 0), LEVELS[lvl])
        elif a == 'pbuf:512':
            a = ptr + ':512'
        toks.append(a)
    return '%s %s %s %s' % (f[0], f[1], rk, ' '.join(toks))


# ---------------------------------------------------------------- mutants
CMP = {'==': '!=', '!=': '==', '<=': '<', '>=': '>', '<': '<=', '>': '>='}


def mutants(text, d, seed):
    body = blank(text)[d['b0']:d['b1']]; base = d['b0']; out = []
    for m in re.finditer(r'(?<![<>=!&|+\-*/%^])(==|!=|<=|>=|<(?![<=])|>(?![>=]))(?![=<>])', body):
        out.append(('cmp', base + m.start(), base + m.end(), CMP[m.group(1)]))
    for m in re.finditer(r'(?<![\w.\[])(0[xX][0-9a-fA-F]+|[0-9]+)([uUlL]*)\b', body):
        s = m.group(1)
        if text[base + m.start() - 1:base + m.start()] == '"' or re.match(r'\s*\]', body[m.end():]):
            continue
        new = '%#x' % (int(s, 16) + 1) if s[:2] in ('0x', '0X') else str(int(s) + 1)
        out.append(('const', base + m.start(), base + m.end(), new + m.group(2)))
    for m in re.finditer(r'(?m)^[ \t]*((?:\*+\(?\s*)?[A-Za-z_]\w*(?:\s*(?:->|\.)\s*\w+|\s*\[[^\]\n;]*\])+|\*+[ \t]*[A-Za-z_]\w*)\s*(=|\|=|&=|\+=|-=)\s*([^;=\n][^;\n]*);[ \t]*$', body):
        out.append(('store', base + m.start(1), base + m.end(), '(void)(%s);' % m.group(3).strip()))
    # one per distinct line, round robin over the kinds, deterministic shuffle
    import random
    rnd = random.Random(seed); by = collections.defaultdict(list); seen = set()
    for k, a, b, n in out:
        ln = text.count('\n', 0, a)
        if (k, ln) in seen: continue
        seen.add((k, ln)); by[k].append((k, a, b, n))
    for v in by.values(): rnd.shuffle(v)
    pool = []
    while any(by.values()):
        for k in ('cmp', 'const', 'store'):
            if by[k]: pool.append(by[k].pop())
    return pool


def snippet(text, def_start, mu):
    """(TEXT, NEW) for a conf MUTATIONS line: a window around the mutation whose first occurrence after def_start is this one"""
    k, a, b, new = mu
    ls = text.rfind('\n', 0, a) + 1; le = text.find('\n', b); le = len(text) if le < 0 else le
    for w in (0, 12, 24, 40, 70, 110):
        lo = max(ls, a - w); hi = min(le, b + w)
        tx = text[lo:hi]
        if text.find(tx, def_start) != lo:
            continue
        nw = text[lo:a] + new + text[b:hi]
        if any(c in tx + nw for c in "|'\\\n") or not tx.strip():
            continue
        return tx, nw
    return None


# ---------------------------------------------------------------- build / run
def sh(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


class Ctx:
    pass


def build_obj(c, tree, out):
    sdk = os.path.join(tree, 'external/ingenic-sdk/3.10.14/isp/t20')
    b = tempfile.mkdtemp(dir=c.work)
    r = sh(['make', '-s', '-C', os.path.join(tree, 'tests/t20_fw'), 'OUT=' + b, 'T20FW_MIPS_CC=' + c.cc, 'CROSS_COMPILE=' + c.cc[:-3], 'SDK=' + sdk,
            'FLAGS_O0=-O0 -fno-tree-dce -fno-ipa-pure-const -fno-ipa-reference -mlong-calls', b + '/mips-ours-O0.o'])
    if r.returncode:
        return False
    glob = os.path.join(c.work, 'glob.o')
    if not os.path.exists(glob):
        sh([c.cc, '-c', '-O1', '-G0', '-mno-abicalls', '-fno-pic', '-msoft-float', '-o', glob, os.path.join(c.base_tree, 'tests/t10_binoracle/globals.c')])
    ok = sh([c.cc[:-3] + 'ld', '-r', '-o', out, b + '/mips-ours-O0.o', glob]).returncode == 0
    shutil.rmtree(b, ignore_errors=True)
    return ok


def run_oracle(c, obj, spec, n, report=None, seed=1, stop_first=False, timeout=600, maxi=2_000_000):
    f = tempfile.NamedTemporaryFile('w', dir=c.work, suffix='.spec', delete=False); f.write(spec + '\n'); f.close()
    cmd = [sys.executable, os.path.join(HERE, 't33_binoracle.py'), c.oem, obj, f.name, '--n', str(n), '--seed', str(seed), '--max-insns', str(maxi)]
    if report: cmd += ['--report', report]
    if stop_first: cmd += ['--stop-first']
    try:
        r = sh(cmd, timeout=timeout)
    except subprocess.TimeoutExpired:
        r = subprocess.CompletedProcess(cmd, 124, '', 'timeout')
    os.unlink(f.name)
    return r


CTX = None


def gen_one(fn):
    try:
        return one(CTX, fn)
    except Exception as ex:  # noqa: BLE001
        return dict(fn=fn, status='error', detail=repr(ex)[:150])


def one(c, fn):
    res = dict(fn=fn, status='unsupported', detail='')
    if fn not in c.oem_syms or fn not in c.our_syms:
        res['detail'] = 'no symbol on one side'; return res
    d = c.defs.get(fn)
    if not d:
        res['detail'] = 'no C definition'; return res
    args, ret = parse_proto(d)
    if args is None:
        res['detail'] = ret; return res
    # ONE generator path (tools/ko_emu/specgen.py gen): RET/ARG kinds, CALLS, GLOBAL, REGWIN, NOP of the base spec
    sf = os.path.join(c.work, fn + '.base.spec')
    ns = argparse.Namespace(ko=c.oem, obj=c.ok_obj, src=os.path.join(c.base_tree, c.src), func=fn, line=c.text.count('\n', 0, d['start']) + 1, out=sf)
    import io, contextlib
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        rc = specgen.gen(ns)
    if rc:
        res['detail'] = 'specgen: ' + buf.getvalue().strip()[:100]; return res
    base = [x for x in open(sf).read().split('\n') if x]; os.unlink(sf)
    head = next(x for x in base if x.split()[0] == fn); pre = [x for x in base if x is not head]
    rk = head.split()[2]
    nlev = len(LEVELS) if any(a == 'u32' or a.startswith('r:0:') for a in head.split()[3:]) else 1
    ptrs = ['buf', 'out'] if 'pbuf:512' in head.split() else ['buf']
    accepted = None; pr = os.path.join(c.work, fn + '.json'); retnote = ''
    for rk_try in ([rk] + (['none'] if rk != 'none' else [])):  # a void vendor function leaves a leftover $v0
        devs = []
        for ptr in ptrs:
            for lvl in range(nlev):
                spec = '\n'.join(pre + [spec_line(head, rk_try, lvl, ptr)])
                r = run_oracle(c, c.ok_obj, spec, 150, pr, timeout=100, maxi=300_000)
                if r.returncode == 124:
                    continue                                 # a level that loops (max_insns per case): try a narrower one
                if r.returncode == 2 or not os.path.exists(pr):
                    res['detail'] = 'setup rc=%s: %s' % (r.returncode, (r.stdout + r.stderr).strip()[-100:]); return res
                rp = json.load(open(pr))[fn]; os.unlink(pr)
                if rp['mismatches'] == 0:
                    accepted = (spec, lvl, ptr); break
                kinds = set(rp['kinds'])
                if kinds & {'ret', 'ptr', 'calls', 'global'}:
                    devs.append((lvl, ptr, dict(rp['kinds']), (r.stdout.split('\n') or [''])[0][:160]))
            if accepted: break
        if accepted:
            retnote = '' if rk_try == rk else ' (return value ignored: vendor v0 is leftover, ours constant)'
            break
        if not (devs and all(set(x[2]) == {'ret'} for x in devs)):
            break
    if not accepted:
        if devs and all(set(x[2]) - {'both_stop'} for x in devs):
            res.update(status='deviation', detail='mismatch at every level: %s | %s' % (devs[-1][2], devs[-1][3]))
        else:
            res['detail'] = 'invalid-input stops at every level (both sides stop)'
        return res
    spec, lvl, ptr = accepted
    if devs:
        res.update(status='review', detail='wide mismatches %s pass at level %d' % (devs[0][2], lvl), spec=spec); return res
    r = run_oracle(c, c.ok_obj, spec, c.n, pr, timeout=900)
    if r.returncode == 124 or not os.path.exists(pr):
        res['detail'] = 'final run timeout'; return res
    rp = json.load(open(pr))[fn]; os.unlink(pr)
    if rp['mismatches']:
        res.update(status='deviation' if set(rp['kinds']) & {'ret', 'ptr', 'calls', 'global'} else 'unsupported', detail='n=%d: %s' % (c.n, rp['kinds'])); return res
    cv = rp['cov']
    cvp = 100.0 * (cv['edges_hit'] / cv['edges']) if cv['edges'] else 100.0
    res.update(spec=spec, level=lvl, ptr=ptr, cases=rp['cases'], cov='br %d/%d insn %d/%d' % (cv['edges_hit'], cv['edges'], cv['insns_hit'], cv['insns']), covp=round(cvp, 1))
    nonempty = rp['distinct_ret'] > 1 or rp['modified_cases'] > 0 or rp['cases_with_calls'] > 0
    if not nonempty:
        res.update(status='empty', detail='compare empty (constant return, nothing written, no calls)'); return res
    # mutants
    text = c.text; pool = []
    for mu in mutants(text, d, sum(map(ord, fn))):
        sn = snippet(text, d['start'], mu)
        if sn: pool.append((mu, sn))
    if not pool:
        res.update(status='nomut', detail='no mutation point'); return res
    caught = []; surv = 0; tries = 0
    tree = os.path.join(c.work, 'mt_' + fn)
    for mu, (tx, nw) in pool[:14]:
        if len(caught) >= 6: break
        tries += 1
        ok = mutant_caught(c, tree, d, mu, spec)
        if ok is None: continue
        if ok: caught.append('@%s:%s|%s' % (fn, tx, nw))
        else: surv += 1
    shutil.rmtree(tree, ignore_errors=True)
    res.update(mut_caught=len(caught), mut_surv=surv, mutations=caught)
    if len(caught) >= min(4, len(pool)) and surv <= 2 and caught:
        res['status'] = 'booked' if cvp >= c.mincov else 'weakcov'
        res['detail'] = 'mutants %d/%d%s' % (len(caught), len(caught) + surv, retnote)
    else:
        res.update(status='mutants', detail='caught %d survived %d (pool %d)' % (len(caught), surv, len(pool)))
    return res


def mutant_caught(c, tree, d, mu, spec):
    """True detected, False survived, None build failure"""
    os.makedirs(tree + '/tests', exist_ok=True); os.makedirs(tree + '/driver', exist_ok=True)
    if not os.path.exists(tree + '/tests/t20_fw'):
        shutil.copytree(os.path.join(c.base_tree, 'tests/t20_fw'), tree + '/tests/t20_fw', ignore=shutil.ignore_patterns('build'))
        for x in os.listdir(os.path.join(c.base_tree, 'driver')):
            if x != 't20': os.symlink(os.path.join(c.base_tree, 'driver', x), os.path.join(tree, 'driver', x))
        os.symlink(os.path.join(c.base_tree, 'external'), tree + '/external')
    shutil.rmtree(tree + '/driver/t20', ignore_errors=True); shutil.copytree(os.path.join(c.base_tree, 'driver/t20'), tree + '/driver/t20')
    k, a, b, new = mu
    p = tree + '/driver/t20/' + os.path.basename(c.src); t = open(p).read()
    open(p, 'w').write(t[:a] + new + t[b:])
    obj = tree + '/m.o'
    if os.path.exists(obj): os.unlink(obj)
    if not build_obj(c, tree, obj):
        return None
    r = run_oracle(c, obj, spec, c.mut_n, stop_first=True, timeout=180)
    return r.returncode != 0


def write_conf(c, r):
    fn = r['fn']
    L = ['# t10_binoracle generated block (tools/ko_emu/oracle_specgen.py, openimp #539 step 5): %s' % fn,
         '# vendor %s: %d cases, %s, ptr=%s level=%s; mutants caught %d survived %d' % (os.path.basename(c.oem), r['cases'], r['cov'], r['ptr'], r['level'], r['mut_caught'], r['mut_surv']),
         '# %s' % r.get('detail', ''), "PROVES='%s'" % fn, "FUNCS='", r['spec'], "'", "MUTATIONS='"] + r['mutations'] + ["'"]
    open(os.path.join(c.out, fn + '.conf'), 'w').write('\n'.join(L) + '\n')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--oem', required=True); ap.add_argument('--cc', required=True); ap.add_argument('--tree', required=True)
    ap.add_argument('--out', required=True); ap.add_argument('--names', required=True); ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--n', type=int, default=1000); ap.add_argument('--mut-n', type=int, default=300); ap.add_argument('--src', default=SRC_DEFAULT)
    ap.add_argument('--limit', type=int, default=0); ap.add_argument('--mincov', type=float, default=50.0); ap.add_argument('--work', default=None)
    a = ap.parse_args()
    c = Ctx(); c.oem = os.path.abspath(a.oem); c.cc = a.cc; c.base_tree = os.path.abspath(a.tree); c.out = os.path.abspath(a.out)
    c.n = a.n; c.mut_n = a.mut_n; c.mincov = a.mincov; c.src = a.src
    os.makedirs(c.out, exist_ok=True); c.work = a.work or tempfile.mkdtemp(prefix='specgen')
    os.makedirs(c.work, exist_ok=True)
    c.text = open(os.path.join(c.base_tree, a.src)).read(); c.defs = c_defs(c.text)
    c.ok_obj = os.path.join(c.work, 'ok.o')
    if not build_obj(c, c.base_tree, c.ok_obj):
        print('oracle_specgen: build of our object failed'); return 2
    c.oem_syms = specgen.elf_syms(c.oem)[1]; c.our_syms = specgen.elf_syms(c.ok_obj)[1]
    names = [x.split()[0] for x in open(a.names) if x.strip()]
    inobj = [x for x in names if x in c.our_syms and x in c.oem_syms and c.our_syms[x]['st_info']['type'] == 'STT_FUNC' and c.oem_syms[x]['st_info']['type'] == 'STT_FUNC']
    print('oracle_specgen: %d names, %d defined in our firmware object and the vendor module' % (len(names), len(inobj)))
    names = inobj
    if a.limit: names = names[:a.limit]
    global CTX
    CTX = c
    with multiprocessing.get_context('fork').Pool(a.jobs) as pool:
        results = pool.map(gen_one, names, chunksize=1)
    cnt = collections.Counter()
    with open(os.path.join(c.out, 'RESULTS.tsv'), 'w') as o:
        o.write('function\tstatus\tcoverage\tcov_pct\tmutants\tdetail\n')
        for r in results:
            cnt[r['status']] += 1
            if r['status'] in ('booked', 'weakcov'): write_conf(c, r)
            o.write('%s\t%s\t%s\t%s\t%s\t%s\n' % (r['fn'], r['status'], r.get('cov', ''), r.get('covp', ''),
                                                  ('%s/%s' % (r['mut_caught'], r['mut_caught'] + r['mut_surv'])) if 'mut_caught' in r else '', r.get('detail', '')))
    print('oracle_specgen: ' + ' '.join('%s=%d' % kv for kv in sorted(cnt.items())))
    return 0


if __name__ == '__main__':
    sys.exit(main())
