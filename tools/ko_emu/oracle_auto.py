#!/usr/bin/env python3
"""oracle_auto.py: run the generated binary oracle for every function of a driver unit (openimp #539, SoC-generic).

  oracle_auto.py --soc t31 --unit tx_isp_core --ko VENDOR.ko --tree WT --inventory INVENTORY.tsv --work DIR
                 [--check-soc deepcode/check-soc.sh] [--n 600] [--mut 4] [--jobs 12] [--only f1,f2] [--hand SPECDIR]
For each function of the unit's file with status readable (or --all): specgen gen -> vendor vs ours in Unicorn
(t33_binoracle.py --cov --harvest) -> if equal, K automatic mutants (specgen mutate; all functions mutated in one
compile per mutant round, callees are CALLS-trapped so they do not disturb each other) must die.
Result TSV (DIR/<unit>.result.tsv): function, verdict, cases, branches, both-ways, insns, mutants dead/run, note.
Verdicts: PROVEN (equal, >= 1 mutant dead, every survivor listed in mutant_equivalent.tsv (#1943), compare non-empty),
WEAK (equal, no mutant dead or an unlisted survivor), DEVIATION (mismatch),
UNGEN (spec not generable: reason in note).  The unit .o comes from check-soc.sh (Kbuild flags of a real build).
An ours-only helper (UNGEN NOVENDOR) that runs inside the spec of a vendor-equal caller (specgen '# RUN-OURS') is PROVEN
'via callers' when one of its own mutants (helpers-only rounds, callers unmutated) makes a caller differ (openimp #1291).
"""
import argparse, concurrent.futures as cf, csv, glob, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def build_timeout(base=900, cap=3600):
    """Unit build timeout: 900 s on an idle host, scaled with the 1-min load per CPU (a T23 core build took > 900 s
    at load > 70 on 2026-12-22 and every function became UNGEN); ORACLE_BUILD_TIMEOUT=N overrides."""
    if os.environ.get('ORACLE_BUILD_TIMEOUT'):
        return int(os.environ['ORACLE_BUILD_TIMEOUT'])
    try:
        f = os.getloadavg()[0] / max(1, os.cpu_count() or 1)
    except OSError:
        f = 1.0
    return int(min(cap, base * max(1.0, f * 2)))


def sh(cmd, env=None, timeout=900):
    try:
        p = subprocess.run(cmd, shell=isinstance(cmd, str), capture_output=True, text=True, env=env, timeout=timeout)
    except subprocess.TimeoutExpired:
        return 124, 'TIMEOUT after %d s (load %.0f; raise ORACLE_BUILD_TIMEOUT)' % (timeout, os.getloadavg()[0])      # one runaway function must not end the unit run
    return p.returncode, p.stdout + p.stderr


def build_obj(a, tree, work, unit):
    o = '%s/%s/%s.base.o' % (work, a.soc, unit)
    # -fkeep-static-functions (openimp #1291): a static function gcc inlined everywhere keeps an out-of-line copy, so
    # its C can be compared with the vendor function (was UNGEN NOOURS).  Units whose dead code does not build that way
    # (stale BUILD_BUG_ON in never-emitted functions) fall back to the plain flags.  Mutant objects use the same flags.
    dep = '%s/%s/%s.base.d' % (work, a.soc, unit); a.depfile = dep
    for fl in (['-fkeep-static-functions'] if a.keep_static else []) + ['']:
        if os.path.exists(dep):
            os.remove(dep)
        # -MD (openimp #1428): the dependency list of the real compile; fn_keys hashes every file of it that the
        # per-function keys do not cover (kernel/SDK headers, includes the splitter cannot follow)
        os.environ['ORACLE_CFLAGS'] = (fl + ' -MD -MF ' + dep).strip()
        env = dict(os.environ, FILE=unit, WT=tree, WORK=work, MKBASE='1', CPUS=a.cpus)
        rc, out = sh(['bash', a.check_soc, a.soc], env, timeout=build_timeout())
        if not rc and os.path.exists(o):
            print('unit object flags: %s' % (fl or 'plain')); a.obj_flags = fl or 'plain'
            os.environ['ORACLE_CFLAGS'] = fl          # mutant objects: same flags, no dependency file
            break
    if rc or not os.path.exists(o):
        print('build failed', unit, out[-400:]); sys.exit(2)
    return o


# the -fno-inline / no-IPA flags of tests/t40_recovered_o.sh --noinline (openimp #1888): a hand spec that traps callees
# (CALLS line) answers with values the real callee may never return; in the Kbuild object GCC folds the caller's branch
# on that result (constant-result callee), so the trapped answer is never compared. Such specs run on a no-IPA object.
NOIPA = '-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref'


def spec_needs_noipa(path):
    try:
        return any(l.startswith('CALLS ') for l in open(path))
    except OSError:
        return False


def build_noipa_obj(a, tree, work, unit):
    """the unit object with the flags of the base object plus NOIPA (own work dir); None if it does not build (the
    trapped-callee hand specs then fail as UNGEN NOIPA, never silently on the plain object)"""
    w = work + '/noipa'; o = '%s/%s/%s.base.o' % (w, a.soc, unit); keep = os.environ.get('ORACLE_CFLAGS', '')
    fl = '' if getattr(a, 'obj_flags', 'plain') == 'plain' else a.obj_flags
    os.environ['ORACLE_CFLAGS'] = (fl + ' ' + NOIPA).strip()
    try:
        rc, out = sh(['bash', a.check_soc, a.soc], dict(os.environ, FILE=unit, WT=tree, WORK=w, MKBASE='1', CPUS=a.cpus), timeout=build_timeout())
    finally:
        os.environ['ORACLE_CFLAGS'] = keep
    if rc or not os.path.exists(o):
        print('no-IPA object build failed', unit, out[-300:]); return None
    print('no-IPA object for trapped-callee hand specs: %s' % o); return o


def undeclared_names(err):
    """names gcc reports as undeclared: quoted 'x' under LC_ALL=C, \u2018x\u2019 under a UTF-8 locale (openimp #1841: the
    ASCII-only pattern dropped nothing, so one macro name in the keep table cost the whole T41 recovered unit)"""
    return set(re.findall(r"['\u2018](\w+)['\u2019] undeclared", err))


def keep_tree(a, fns):
    """--headers (openimp #1453): the header functions are mostly 'static inline' (always_inline on kernels without
    CONFIG_OPTIMIZE_INLINING), so no flag keeps them without also emitting every kernel inline (asm that does not
    assemble).  A copy of the tree whose unit ends with a used table of their addresses makes gcc emit exactly these
    out of line; the unit's own lines do not move.  Names the unit does not declare (other #if branch) are dropped.
    Returns the tree copy (base and mutant objects are built from it)."""
    kt = os.path.join(a.work, 'keeptree-' + a.unit); shutil.rmtree(kt, ignore_errors=True); os.makedirs(kt)
    for e in os.listdir(a.tree):
        if e != 'driver':
            os.symlink(os.path.join(a.tree, e), os.path.join(kt, e))
    shutil.copytree(os.path.join(a.tree, 'driver'), os.path.join(kt, 'driver'), symlinks=True)
    usrc = '%s/driver/%s/%s.c' % (kt, a.soc, a.unit); text = open(usrc, errors='replace').read(); fns = sorted(set(fns))
    for attempt in range(4):
        tab = ('\n/* oracle_auto --headers (openimp #1453): keep the header functions out of line */\n'
               'static void *const __oracle_keep_1453[] __attribute__((used)) = {\n%s\n};\n'
               % ''.join('\t(void *)%s,\n' % f for f in fns)) if fns else ''
        open(usrc, 'w').write(text + tab)
        env = dict(os.environ, FILE=a.unit, WT=kt, WORK=a.work + '/keepchk', MKBASE='1', CPUS=a.cpus, ORACLE_CFLAGS='')
        rc, out = sh(['bash', a.check_soc, a.soc], env, timeout=build_timeout())
        err = out + ''.join(open(e, errors='replace').read() for e in glob.glob(a.work + '/keepchk/*/*.err'))
        bad = undeclared_names(err) & set(fns)
        if not bad:
            break
        fns = [f for f in fns if f not in bad]
        print('headers: %d names not declared in this unit (other #if branch): %s' % (len(bad), ' '.join(sorted(bad))[:200]))
    return kt


def run_oracle(a, obj, spec, n):
    rc, out = sh(['python3', os.path.join(HERE, 't33_binoracle.py'), a.ko, obj, spec, '--n', str(n), '--cov', '--harvest', '--faultequal']
                 + (['--max-insns', str(a.max_insns)] if a.max_insns else []), timeout=420)
    return rc, out


def one(a, f, obj, wd):
    fn, line, lines = f['function'], int(f['line']), int(f['lines'])
    sp = '%s/%s.spec' % (wd, fn)
    if a.hand and os.path.exists('%s/%s.spec' % (a.hand, fn)):     # a hand-written state spec (channel records, lists)
        shutil.copy('%s/%s.spec' % (a.hand, fn), sp); rc = 0
        if spec_needs_noipa(sp):          # trapped callees: compare on the no-IPA object (openimp #1888)
            if not getattr(a, 'noipa_obj', None):
                return [fn, 'UNGEN', 0, 0, 0, 0, '-', 'NOIPA: trapped-callee hand spec, no-IPA object did not build']
            obj = a.noipa_obj
    else:
        rc, out = sh(['python3', os.path.join(HERE, 'specgen.py'), 'gen', '--ko', a.ko, '--obj', obj, '--src', f['src'], '--func', fn,
                      '--line', str(line), '--out', sp, '--soc', a.soc])
    if rc:
        return [fn, 'UNGEN', 0, 0, 0, 0, '-', ' '.join(out.split())[:200]]     # one line (a traceback kept its newlines)
    spec = open(sp).read()
    rc, out = run_oracle(a, obj, sp, a.n)
    m = re.search(r'coverage \S+: (\d+)/(\d+) branch directions', out); c = (m.group(2), m.group(1), '0', '0') if m else ('0', '0', '0', '0')   # (directions, seen)
    fl = re.search(r'FAULTS \S+ (\d+)', out); fl = int(fl.group(1)) if fl else 0
    cases = re.search(r': (\d+) cases, (\d+) mismatches', out)
    if rc != 0:
        first = next((x for x in out.split('\n') if x.startswith('MISMATCH') or 'error' in x), out.strip()[-160:])
        if rc == 3:       # t33_binoracle ALIAS-MMIO guard (openimp #1801): neither PROVEN nor DEVIATION until a MAP window covers the word
            al = next((x for x in out.split('\n') if x.startswith('ALIAS-MMIO')), '')
            return [fn, 'ALIAS', cases.group(1) if cases else 0, c[0], c[1], c[2], '-', ' '.join(al.split())[:200]]
        return [fn, 'DEVIATION' if rc == 1 else 'UNGEN', cases.group(1) if cases else 0, c[0], c[1], c[2], '-',
                ' '.join((('%s/%s mismatches; ' % (cases.group(2), cases.group(1)) if cases else '') + first[:200]).split())]
    empty = spec.split('\n')[0].split()[2] == 'none' and 'buf:' not in spec and 'CALLS' not in spec and 'GLOBAL' not in spec and 'REGWIN' not in spec
    return [fn, 'EQUAL', cases.group(1), c[0], c[1], c[2], '0/0', ('empty compare' if empty else '') + (' faults=%d' % fl if fl else '')]


FWD_RE = re.compile(r'(?:return\s+)?(\w+)\s*\(([^;(){}]*)\)\s*;(?:\s*return\s*;)?')


def forwarder_callee(text):
    """the callee of a pure forwarder (openimp #1844, user OK 2026-12-23, strict): the body (comments dropped) is exactly
    one call with plain arguments (no nested call, no assignment) plus return; anything else -> None"""
    t = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', text, flags=re.S)
    i, j = t.find('{'), t.rfind('}')
    if i < 0 or j < i:
        return None
    m = FWD_RE.fullmatch(t[i + 1:j].strip())
    return m.group(1) if m and '=' not in m.group(2) else None


def forwarder_kill(fkill, fwd, c, h, rc, k):
    """helpers-only round K: the mutant of helper H died (rc 1) through the spec of forwarder C whose callee is H"""
    if rc == 1 and fwd.get(c) == h and c not in fkill:
        fkill[c] = (h, k)


def book_forwarder(r, fkill):
    """row R of a vendor-equal function with no own mutant (0/0): PROVEN only through a helper-mutant kill recorded by
    forwarder_kill in the same run (FORWARDER-PROVEN is printed by forwarder_log after every bar).  True when booked."""
    if r[1] != 'EQUAL' or r[6] != '0/0' or 'empty' in r[7] or r[0] not in fkill:
        return False
    h, k = fkill[r[0]]
    r[1] = 'PROVEN'; r[7] = (r[7] + ' forwarder via %s mutant %d (openimp #1844)' % (h, k)).strip()
    return True


def forwarder_log(rows):
    """one line per forwarder still PROVEN after every bar"""
    for r in rows:
        m = re.search(r'forwarder via (\S+) mutant (\d+)', r[7])
        if r[1] == 'PROVEN' and m:
            print('FORWARDER-PROVEN %s via %s mutant %s' % (r[0], m.group(1), m.group(2)))


def select_rows(rows, machine, all_, only):
    """inventory rows to run: never 'machine' (lifted) ones unless --machine; readable (or all with --all); --only limits"""
    return [r for r in rows if (machine or r['status'] != 'machine') and (all_ or r['status'] == 'readable' or r['function'] in only)
            and (not only or r['function'] in only)]


EQUIV_TSV = os.path.join(HERE, 'mutant_equivalent.tsv')
_equiv = {}


def load_equiv(path=None):
    """mutant_equivalent.tsv: soc (or '*') TAB function TAB mutant ('old -> new', no line number) TAB reason.
    A row without a reason does not count (openimp #1943)"""
    e = {}
    try:
        for ln in open(path or EQUIV_TSV, errors='replace'):
            c = ln.rstrip('\n').split('\t')
            if not ln.startswith('#') and len(c) >= 4 and c[3].strip():
                e[(c[0], c[1], c[2].strip())] = c[3].strip()
    except OSError:
        pass
    return e


def equiv_reason(soc, fn, desc, table=None):
    """openimp #1943 (user 2026-12-24 ~18:40, strict two-class rule): the reason a surviving mutant DESC ('LINE: old -> new'
    from specgen mutate) of FN is equivalent, else None"""
    global _equiv
    if table is None:
        _equiv = _equiv or load_equiv(); table = _equiv
    m = re.sub(r'^\d+: ', '', desc).strip()
    return table.get((soc, fn, m)) or table.get(('*', fn, m))


def survivor_tag(soc, fn, desc):
    """note word of a surviving mutant: 'equiv:' when listed as equivalent (no effect on the class), else 'alive:'"""
    return 'equiv:' if equiv_reason(soc, fn, desc) else 'alive:'


def strict_alive(note):
    """openimp #1943: number of surviving mutants of a row note that are not listed as equivalent"""
    return len(re.findall(r'(?:^| )alive:\d+:', str(note)))


def weak_lifted(r):
    """why a PROVEN result row of a lifted function misses the bar (None = it passes): branch directions seen >= 50 %,
    non-faulting cases >= 50 %, dead mutants >= half"""
    tot, seen, cases = int(r[3] or 0), int(r[4] or 0), int(r[2] or 0)
    d, n = (int(x) for x in str(r[6]).split('/')) if '/' in str(r[6]) else (0, 0)
    fm = re.search(r'faults=(\d+)', str(r[7])); fl = int(fm.group(1)) if fm else 0
    if tot and seen * 2 < tot:
        return 'coverage %d/%d' % (seen, tot)
    if cases and fl * 2 > cases:
        return 'faults %d/%d' % (fl, cases)
    if n and d * 2 < n:
        return 'mutants %d/%d' % (d, n)
    return None


def tool_deps(here=HERE):
    """files of tools/ko_emu a proof depends on: the import closure of oracle_auto/specgen/t33_binoracle/oracle_fncache
    plus every data file (*.tsv, *.txt).  The other diff_*/oracle_* scripts do not change a row (openimp #1291)."""
    mods = {f[:-3] for f in os.listdir(here) if f.endswith('.py')}; seen = set()
    todo = ['oracle_auto', 'specgen', 't33_binoracle', 'oracle_fncache']
    while todo:
        m = todo.pop()
        if m in seen or m not in mods:
            continue
        seen.add(m); t = open(os.path.join(here, m + '.py'), errors='replace').read()
        for x in re.findall(r'(?m)^\s*(?:from\s+(\w+)\s+import|import\s+([\w, ]+))', t):
            todo += (x[0] or x[1]).replace(' ', '').split(',')
        todo += [x[:-3] for x in re.findall(r"""['"](\w+\.py)['"]""", t)]
    return sorted([os.path.join(here, m + '.py') for m in seen] +
                  [os.path.join(here, f) for f in os.listdir(here) if f.endswith(('.tsv', '.txt'))])


def fn_keys(a, src, rows, obj=None):
    """{function: per-function cache key} (oracle_fncache.function_keys) or None when the unit does not parse.  The unit's
    #includes inside the tree (incl. the -include/-I of the SoC's compile line) are followed per function.  BASE = the
    oracle tools (tool_deps), check-soc.sh, the compile line, the SDK pin, the vendor ko, the object flags of this run
    and every option that changes a row; per function its inventory status and hand spec (openimp #1291), its compiled
    bytes + relocations in OBJ and ko_emu.HARNESS_VERSION (#1825 follow-up). No OBJ: None (nothing is reused)."""
    import hashlib, oracle_fncache as fc, ko_emu
    if not obj or not os.path.exists(obj):
        print('fncache: no unit object: all functions run'); return None
    objd = fc.object_digests(obj)
    hs = hashlib.sha1()
    cc = os.path.join(os.path.dirname(os.path.abspath(a.check_soc)), 'toolchain-ref', 'cc', a.soc + '.cc')
    cct = open(cc, errors='replace').read() if os.path.exists(cc) else ''
    for f in tool_deps() + [a.check_soc, cc, a.ko]:
        hs.update(os.path.basename(f).encode()); hs.update(open(f, 'rb').read() if os.path.exists(f) else b'-')
    sdk = sh(['git', '-C', os.path.join(a.tree, 'external', 'ingenic-sdk'), 'rev-parse', 'HEAD'], timeout=30)[1].strip()
    hs.update(ko_emu.HARNESS_VERSION.encode())
    hs.update(repr((a.soc, a.unit, a.n, a.mut, a.max_insns, a.machine, a.all, a.keep_static, getattr(a, 'obj_flags', '?'), sdk[:40])).encode())
    if getattr(a, 'headers', False):     # header rows (#1453): keyed through the unit's #includes like the unit's own functions
        hs.update(b'headers')
    base = hs.hexdigest()
    sd = os.path.join(a.tree, 'driver', a.soc)
    incdirs = [p.replace('@WT@', a.tree) for p in re.findall(r'-I\s*(@WT@\S+)', cct)] + \
        [sd, os.path.join(sd, 'include'), os.path.join(a.tree, 'driver', 'include'), os.path.join(a.tree, 'driver', 'common'),
         os.path.join(a.tree, 'driver')]
    forced = ''.join('#include "%s"\n' % os.path.relpath(p.replace('@WT@', a.tree), os.path.dirname(src))   # path-free key
                     for p in re.findall(r'-include\s+(@WT@\S+)', cct))
    keys = fc.function_keys(forced + open(src, errors='replace').read(), base, {r['function'] for r in rows}, src, incdirs)
    if keys is None:
        return None
    # every other file of the compile's dependency list goes into the base (#1428); no list = no reuse
    dep = getattr(a, 'depfile', '')
    if not dep or not os.path.exists(dep):
        print('fncache: no dependency file %s: all functions run' % dep); return None
    kd = (re.search(r"KDIR='([^']+)'", cct) or re.search(r'KDIR=(\S+)', cct))
    kd = kd.group(1) if kd else os.path.dirname(src)
    words = open(dep, errors='replace').read().replace('\\\n', ' ').split()
    files = sorted({os.path.realpath(os.path.join(kd, w)) for w in words[1:] if not w.endswith(':')} - fc.LAST_FILES[0])
    hd = hashlib.sha1()
    for f in files:
        hd.update(f.replace(a.tree, '@WT@').encode()); hd.update(open(f, 'rb').read() if os.path.exists(f) else b'-')
    keys = {fn: hashlib.sha1((k + hd.hexdigest()).encode()).hexdigest()[:20] for fn, k in keys.items()}
    print('fncache: %d dependency files outside the per-function keys' % len(files))
    out = {}
    for r in rows:
        fn = r['function']
        if fn not in keys:
            continue
        hp = '%s/%s.spec' % (a.hand, fn) if a.hand else ''
        extra = r['status'] + (open(hp).read() if hp and os.path.exists(hp) else '')
        out[fn] = hashlib.sha1((keys[fn] + extra + objd.get(fn, 'absent')).encode()).hexdigest()[:20]
    return out


def main():
    ap = argparse.ArgumentParser()
    for k in ('soc', 'unit', 'ko', 'tree', 'inventory', 'work'):
        ap.add_argument('--' + k, required=True)
    ap.add_argument('--check-soc', dest='check_soc', default='/mnt/NVMe/git/scratch-clones/session-110bf918/deepcode/check-soc.sh')
    ap.add_argument('--n', type=int, default=600); ap.add_argument('--mut', type=int, default=4); ap.add_argument('--jobs', type=int, default=12)
    ap.add_argument('--max-insns', dest='max_insns', type=int, default=0, help='per-call instruction budget (wait loops of a channel state)')
    ap.add_argument('--hand', default='', help='dir of hand-written FUNC.spec files used instead of specgen gen (openimp #1173); default tools/ko_emu/hand_<soc> if present, none = off')
    ap.add_argument('--headers', action='store_true', help='also the functions of the headers / shared .c files this unit owns '
                    '(t3x_alias.header_owner: first unit that includes them; openimp #1453); with --fncache they are keyed through '
                    'the unit\'s #includes')
    ap.add_argument('--only', default=''); ap.add_argument('--all', action='store_true'); ap.add_argument('--cpus', default='4-15')
    ap.add_argument('--machine', action='store_true', help='also lifted (status machine) functions of the unit .c: prove the '
                    'existing lifted code against the vendor before it is rewritten (openimp #1291)')
    ap.add_argument('--fncache', default='', help='per-function result cache TSV (oracle_fncache.py): only functions whose '
                    'key (own body + reached unit items + tools/headers/ko/options) changed are run, the others keep their '
                    'last complete row; the file is rewritten after a complete run (openimp #1291)')
    ap.add_argument('--fn-batch', dest='fn_batch', type=int, default=0, help='with --fncache: prove the functions to run '
                    'in batches of N (cache saved after each batch); 0 = one batch')
    ap.add_argument('--no-keep-static', dest='keep_static', action='store_false', help='plain unit flags (no -fkeep-static-functions)')
    a = ap.parse_args()
    # committed hand specs (tools/ko_emu/hand_<soc>/FUNC.spec) take precedence over the generated spec by default, so the
    # nightly and the merge-time oracle prove the same state as the worker (openimp #1632); --hand none disables them
    if a.hand == 'none':
        a.hand = ''
    elif not a.hand and os.path.isdir(os.path.join(HERE, 'hand_' + a.soc)):
        a.hand = os.path.join(HERE, 'hand_' + a.soc)
    os.makedirs(a.work, exist_ok=True)
    src = '%s/driver/%s/%s.c' % (a.tree, a.soc, a.unit)
    rows = [r for r in csv.DictReader(open(a.inventory), delimiter='\t') if r['file'].endswith('/%s.c' % a.unit)]
    only = set(filter(None, a.only.split(',')))
    stext = open(src, errors='replace').read().split('\n')

    sys.path.insert(0, HERE)
    from specgen import def_range

    def fixline(r):      # the inventory line is stale after edits of the unit (openimp #1051): the real definition
        rg = def_range(stext, r['function'], int(r['line']))     # (never a prototype line, openimp #1291)
        return dict(r, line=str(rg[0] + 1), lines=str(rg[1] - rg[0] + 1)) if rg else r
    rows = [fixline(r) for r in rows]
    rows = [dict(r, src=src) for r in select_rows(rows, a.machine, a.all, only)]
    if a.headers:          # functions defined in the files this unit includes (openimp #1453: the T32/T33 per-frame code)
        import t3x_alias
        own = {f for f, u in t3x_alias.header_owner(a.tree, a.soc).items() if u == a.unit}
        seen = {r['function'] for r in rows}; texts = {}; hrows = []
        for r in csv.DictReader(open(a.inventory), delimiter='\t'):
            if r['file'] in own and r['function'] not in seen:
                hs = os.path.join(a.tree, r['file'])
                if hs not in texts:
                    texts[hs] = open(hs, errors='replace').read().split('\n')
                rg = def_range(texts[hs], r['function'], int(r['line']))
                if rg:
                    r = dict(r, line=str(rg[0] + 1), lines=str(rg[1] - rg[0] + 1))
                hrows.append(dict(r, src=hs)); seen.add(r['function'])
        hrows = select_rows(hrows, a.machine, a.all, only)
        print('headers: %d functions from %d files of this unit' % (len(hrows), len(own)))
        if hrows:
            kt = keep_tree(a, [r['function'] for r in hrows]); rt = os.path.realpath(a.tree)
            hrows = [dict(r, src=os.path.join(kt, os.path.relpath(os.path.realpath(r['src']), rt))) for r in hrows]
            rows = [dict(r, src=os.path.join(kt, os.path.relpath(os.path.realpath(r['src']), rt))) for r in rows]
            a.orig_tree = a.tree; a.tree = kt; src = '%s/driver/%s/%s.c' % (kt, a.soc, a.unit)
        rows += hrows
    obj = build_obj(a, a.tree, a.work, a.unit); wd = '%s/%s.specs' % (a.work, a.unit); os.makedirs(wd, exist_ok=True)
    a.noipa_obj = None
    if a.hand and any(spec_needs_noipa('%s/%s.spec' % (a.hand, r['function'])) for r in rows):
        a.noipa_obj = build_noipa_obj(a, a.tree, a.work, a.unit)
    if getattr(a, 'orig_tree', None) and os.path.exists(getattr(a, 'depfile', '')):
        # the nightly unit key hashes the files of this list: name the real tree, not the keep-table copy (which keeps
        # last night's text until the next run rebuilds it: stale unit cache hits, openimp #1453)
        d = open(a.depfile).read()
        open(a.depfile + '.tree', 'w').write(d.replace(os.path.realpath(a.tree), os.path.realpath(a.orig_tree)).replace(a.tree, a.orig_tree))
    allrows = rows; reused = {}; fkeys = None
    if a.fncache:          # per-function cache (openimp #1291): run only the functions whose key changed
        import oracle_fncache as fc
        fkeys = fn_keys(a, src, allrows, obj)
        prev = fc.load(a.fncache)
        rerun = fc.plan(fkeys, prev, [r['function'] for r in allrows])
        for r in allrows:
            fn = r['function']
            if fn not in rerun:
                k, ln, ro, row = prev[fn]
                reused[fn] = (fkeys[fn], int(r['line']), ro, row[:7] + [fc.shift_note(row[7], int(r['line']) - ln)])
        rows = [r for r in allrows if r['function'] in rerun]
        print('fncache: %d functions reused, %d to run%s' % (len(reused), len(rows), '' if fkeys is not None else ' (unit does not parse: all; %s)' % fc.LAST_FAIL[0]))

    def spec_runo(fn):
        p = '%s/%s.spec' % (wd, fn)
        return {h for ln in open(p) if ln.startswith('# RUN-OURS ') for h in ln.split()[2:]} if os.path.exists(p) else set()
    pending = set()

    def prove(rows):
        """generate + compare + mutant rounds + bars for ROWS: {function: final row}"""
        with cf.ThreadPoolExecutor(a.jobs) as ex:
            res = {r[0]: r for r in ex.map(lambda f: one(a, f, obj, wd), rows)}
        while a.fncache:          # a spec of a re-run function runs a reused helper (or the reverse): that one runs too
            ro = {fn: (spec_runo(fn) if res[fn][1] == 'EQUAL' else set()) for fn in res}
            ro.update({fn: e[2] for fn, e in reused.items()})
            more = fc.close(set(res), ro, [r['function'] for r in allrows]) - set(res)
            if not more:
                break
            print('fncache: %d more (RUN-OURS edges): %s' % (len(more), ','.join(sorted(more))[:200]))
            for fn in more:
                reused.pop(fn, None); pending.discard(fn)
            add = [r for r in allrows if r['function'] in more]; rows += add
            with cf.ThreadPoolExecutor(a.jobs) as ex:
                res.update({r[0]: r for r in ex.map(lambda f: one(a, f, obj, wd), add)})
        byname = {f['function']: f for f in rows}
        # mutant rounds: one compile per round, every EQUAL function mutated at its k-th site
        def mutant_obj(k, todo, tag=''):
            """compile the unit with every function of TODO mutated at its k-th site: (object, [(fn, site)]) or (None, [])"""
            mt = '%s/m%s%d' % (a.work, tag, k); shutil.rmtree(mt, ignore_errors=True); os.makedirs(mt)
            for e in os.listdir(a.tree):
                if e != 'driver':
                    os.symlink(os.path.join(a.tree, e), os.path.join(mt, e))
            shutil.copytree(os.path.join(a.tree, 'driver'), os.path.join(mt, 'driver'), symlinks=True)
            # every source file with a function of TODO (the unit, and with --headers the included files it owns) is
            # mutated in a copy and written over its place in the tree copy MT (openimp #1453)
            files = {}; done = []
            for fn in todo:
                files.setdefault(byname[fn]['src'], []).append(fn)
            orig = {}; now = {}; dmap = {}
            for fsrc, fns in files.items():
                tmp = '%s/m.tmp.%d' % (mt, len(orig)); shutil.copy(fsrc, tmp)
                for fn in sorted(fns, key=lambda x: -int(byname[x]['line'])):     # bottom-up: line numbers stay valid
                    f = byname[fn]
                    rc, out = sh(['python3', os.path.join(HERE, 'specgen.py'), 'mutate', '--src', tmp, '--func', fn, '--line', f['line'],
                                  '--lines', f['lines'], '--k', str(k), '--n', str(a.mut), '--out', tmp + '.o'])
                    if rc == 0:
                        shutil.move(tmp + '.o', tmp); done.append((fn, out.strip())); dmap[fn] = fsrc
                orig[fsrc] = open(fsrc, errors='replace').read().split('\n'); now[fsrc] = open(tmp, errors='replace').read().split('\n')
            dest = {fsrc: os.path.join(mt, os.path.relpath(os.path.realpath(fsrc), os.path.realpath(a.tree))) for fsrc in files}
            mo = '%s/w/%s/%s.base.o' % (mt, a.soc, a.unit)

            def line_of(fn, d):
                return dmap[fn], int(d.split(':')[0])
            for attempt in range(16):       # a mutant that does not compile is reverted line by line (errors name the lines)
                for fsrc in files:
                    if os.path.islink(dest[fsrc]):
                        os.remove(dest[fsrc])
                    open(dest[fsrc], 'w').write('\n'.join(now[fsrc]))
                env = dict(os.environ, FILE=a.unit, WT=mt, WORK=mt + '/w', MKBASE='1', CPUS=a.cpus)
                if os.path.exists(mo):
                    os.remove(mo)
                rc, out = sh(['bash', a.check_soc, a.soc], env, timeout=build_timeout())
                if os.path.exists(mo):
                    break
                bad = {(fsrc, int(x)) for fsrc in files
                       for x in re.findall(r'%s:(\d+):\d+: error' % re.escape(os.path.basename(fsrc)), out)}
                mutated = {line_of(fn, d) for fn, d in done}
                # a failed BUILD_BUG_ON names no source line (the assert symbol carries __COUNTER__), only "In function 'F'":
                # revert the mutants of F
                for fx in re.findall(r"In function .(\w+).:", out):
                    bad |= {line_of(fn_, d) for fn_, d in done if fn_ == fx}
                if not bad & mutated and done:
                    # the error does not name a mutated line (a BUILD_BUG_ON / static_assert elsewhere fails because a
                    # mutant changed a constant it checks, T21 2026-12-05: 3 of 4 rounds lost): revert half the mutants
                    bad = set(sorted(mutated)[:max(1, len(mutated) // 2)])
                elif not bad:
                    break
                for fsrc, ln in bad:
                    now[fsrc][ln - 1] = orig[fsrc][ln - 1]
                done = [(fn, d) for fn, d in done if line_of(fn, d) not in bad]
            if not os.path.exists(mo):
                print('mutant round %s%d does not build: %s' % (tag, k, out[-300:])); return None, []
            return mo, done

        # '# RUN-OURS' of every vendor-equal spec: functions of our unit that run inside another function's spec.  They are
        # never mutated together with the functions whose specs run them (a caller's spec would die of the helper's mutant
        # and credit the caller): main rounds leave them out, helpers-only rounds below mutate them (openimp #1291).
        runo = {}
        for fn, r in res.items():
            if r[1] == 'EQUAL':
                runo[fn] = {h for ln in open('%s/%s.spec' % (wd, fn)) if ln.startswith('# RUN-OURS ') for h in ln.split()[2:]}
        helpers = set().union(*runo.values()) if runo else set()
        fwd = {}; fkill = {}       # pure forwarder -> its callee (a RUN-OURS helper of its spec), kills through it (#1844)
        for fn in runo:
            f = byname.get(fn)
            h = forwarder_callee('\n'.join(stext[int(f['line']) - 1:int(f['line']) - 1 + int(f['lines'])])) if f else None
            if h and h in runo[fn]:
                fwd[fn] = h
        for k in range(a.mut):
            todo = [fn for fn, r in res.items() if r[1] == 'EQUAL' and fn not in helpers]
            if not todo:
                break
            mo, done = mutant_obj(k, todo)
            if mo is None:
                continue

            def runm(item):
                fn, desc = item
                rc, out = run_oracle(a, mo, '%s/%s.spec' % (wd, fn), 200)
                return fn, rc == 1, desc
            with cf.ThreadPoolExecutor(a.jobs) as ex:
                for fn, dead, desc in ex.map(runm, done):
                    r = res[fn]; d, n = (int(x) for x in r[6].split('/')); r[6] = '%d/%d' % (d + dead, n + 1)
                    if not dead:
                        r[7] = (r[7] + ' ' + survivor_tag(a.soc, fn, desc) + desc).strip()
        # helpers-only rounds: an ours-only helper (UNGEN NOVENDOR, the vendor inlined it) or a function of the unit that
        # runs inside another spec is mutated alone (with other helpers, never with its callers); a kill counts only from a
        # spec that runs no OTHER helper mutated in that round (its own spec, or a caller's).  An ours-only helper killed
        # through a caller is PROVEN 'via callers'.
        callers = {}
        for c, hs in runo.items():
            for h in hs:
                callers.setdefault(h, []).append(c)
        via = {h: sorted(cs)[:4] + sorted(c for c in cs if fwd.get(c) == h and c not in sorted(cs)[:4])   # + every forwarder (#1844)
           for h, cs in callers.items() if h in res and h in byname and
               (res[h][1] == 'EQUAL' or (res[h][1] == 'UNGEN' and res[h][7].startswith('NOVENDOR')))}
        vstat = {h: [0, 0, []] for h in via if res[h][1] != 'EQUAL'}; valive = {}   # valive: survivors not EQUIVALENT (#1943)
        for k in range(a.mut if via else 0):
            mo, done = mutant_obj(k, list(via), 'v'); kround = k
            if mo is None:
                continue
            mut = {fn for fn, _d in done}

            def runv(item):
                h, desc = item
                for c in ([h] if res[h][1] == 'EQUAL' else []) + via[h]:
                    if (c != h and c in mut) or (runo.get(c, set()) & (mut - {h})):
                        continue          # this spec also runs another mutant of the round: no evidence for h
                    rc, out = run_oracle(a, mo, '%s/%s.spec' % (wd, c), 200)
                    forwarder_kill(fkill, fwd, c, h, rc, kround)
                    if rc == 1:
                        for fc_ in [x for x in via[h] if fwd.get(x) == h and x != c and x not in fkill and x not in mut
                                    and not (runo.get(x, set()) & (mut - {h}))]:   # its forwarders need their own kill
                            forwarder_kill(fkill, fwd, fc_, h, run_oracle(a, mo, '%s/%s.spec' % (wd, fc_), 200)[0], kround)
                        return h, c, desc
                return h, None, desc
            with cf.ThreadPoolExecutor(a.jobs) as ex:
                for h, killer, desc in ex.map(runv, done):
                    if h in vstat:
                        vstat[h][1] += 1
                        if killer:
                            vstat[h][0] += 1; vstat[h][2].append(killer)
                        else:
                            t = survivor_tag(a.soc, h, desc); res[h][7] = (res[h][7] + ' ' + t + desc).strip()
                            if t == 'alive:':
                                valive[h] = valive.get(h, 0) + 1
                    else:                  # a vendor-equal function: its mutant score as in the main rounds
                        r = res[h]; d, n = (int(x) for x in r[6].split('/')); r[6] = '%d/%d' % (d + bool(killer), n + 1)
                        if not killer:
                            r[7] = (r[7] + ' ' + survivor_tag(a.soc, h, desc) + desc).strip()
        for h, (d, n, killers) in vstat.items():
            if d and not valive.get(h):
                res[h] = [h, 'PROVEN', 0, 0, 0, 0, '%d/%d' % (d, n), 'via callers %s (ours-only helper, no vendor function)' % ','.join(sorted(set(killers)))]
            elif d:                # #1943 strict: a surviving mutant that is not listed as equivalent -> WEAK
                res[h] = [h, 'WEAK', 0, 0, 0, 0, '%d/%d' % (d, n), 'via callers %s (ours-only helper) strict: %d alive mutant(s) not EQUIVALENT (openimp #1943): not booked' % (','.join(sorted(set(killers))), valive[h])]
            elif n:
                res[h][7] = (res[h][7] + ' (via callers %s: %d mutants, none dead)' % (','.join(via[h]), n)).strip()
        # guard (openimp #1294): a function whose lifted body keeps vendor instructions only as '/* asm: */' comments is not
        # the vendor code; it is never booked PROVEN (neither itself nor a helper credited through it), whatever the compare says
        def lost_asm(fn):
            f = byname.get(fn)
            return sum(l.count('/* asm:') for l in stext[int(f['line']) - 1:int(f['line']) - 1 + int(f['lines'])]) if f else 0
        for h, r in res.items():
            if r[1] == 'PROVEN' and r[7].startswith('via callers'):
                bad = [c for c in [h] + via.get(h, []) if lost_asm(c)]
                if bad:
                    r[1] = 'WEAK'; r[7] += ' lost-asm in %s (openimp #1294): not booked' % ','.join(bad)
        for r in res.values():
            if r[1] == 'EQUAL' and lost_asm(r[0]):
                r[1] = 'WEAK'; r[7] = (r[7] + ' lost-asm=%d (openimp #1294): not booked' % lost_asm(r[0])).strip(); continue
            if r[1] == 'DEVIATION' and lost_asm(r[0]):
                r[7] = 'LOST_ASM=%d lift bug (openimp #1294); ' % lost_asm(r[0]) + r[7]
            if r[1] == 'EQUAL':
                if not book_forwarder(r, fkill):      # #1844: a pure forwarder only through its callee's mutant
                    d = int(r[6].split('/')[0]); r[1] = 'PROVEN' if d >= 1 and 'empty' not in r[7] else 'WEAK'
                    # #1943 (user 2026-12-24, strict two-class rule): PROVEN only if every mutant died or each survivor
                    # is listed in mutant_equivalent.tsv; a pass that needs a tolerance is WEAK
                    if r[1] == 'PROVEN' and strict_alive(r[7]):
                        r[1] = 'WEAK'; r[7] += ' strict: %d alive mutant(s) not EQUIVALENT (openimp #1943): not booked' % strict_alive(r[7])
                # every case faulted on both sides at the same place (--faultequal): only the code before the fault was
                # compared, the rest of the function never ran: not a proof (openimp #1291, 15 of 28 T41 lifted 'PROVEN')
                fm = re.search(r'faults=(\d+)', r[7])
                if r[1] == 'PROVEN' and fm and int(fm.group(1)) >= int(r[2] or 0) > 0:
                    r[1] = 'WEAK'; r[7] += ' all cases fault (prefix only): not booked'
                # hand specs (#1173): a state spec that drives < 1/4 of the vendor branches both ways is a spec fault (e.g. a
                # byte flag packed at the wrong end of its word), not a proof
                if a.hand and os.path.exists('%s/%s.spec' % (a.hand, r[0])) and r[1] == 'PROVEN' and str(r[3]).isdigit() and str(r[4]).isdigit() and int(r[4]) * 4 < int(r[3]):
                    r[1] = 'WEAK'; r[7] = (r[7] + ' low-coverage').strip()
        # lifted (status machine) functions (Fable review 2026-12-13, #1291): equality plus one dead mutant is not enough for
        # code nobody has read; PROVEN needs >= 50 % of the vendor branch directions seen, >= 50 % non-faulting cases and at
        # least half of the mutants dead, else WEAK
        for r in res.values():
            if r[1] == 'PROVEN' and not r[7].startswith('via callers') and byname.get(r[0], {}).get('status') == 'machine':
                why = weak_lifted(r)
                if why:
                    r[1] = 'WEAK'; r[7] = (r[7] + ' lifted bar: %s: not booked' % why).strip()
        # 'via callers' credit only from a killer caller that is PROVEN itself (after every bar above)
        for r in res.values():
            if r[1] == 'PROVEN' and r[7].startswith('via callers'):
                ks = re.match(r'via callers (\S+)', r[7]).group(1).split(',')
                if not any((res[k] if k in res else reused[k][3] if k in reused else [0, ''])[1] == 'PROVEN' for k in ks):
                    r[1] = 'WEAK'; r[7] += ' (no killer caller is PROVEN): not booked'
        forwarder_log(res.values())
        return res

    if not a.fncache:
        out = list(prove(rows).values())
    else:                  # batches of --fn-batch functions; the cache is saved after each batch (a run cut by the window
        rowby = {r['function']: r for r in allrows}   # keeps the finished batches for the next run)
        pending = {r['function'] for r in rows}; nb = a.fn_batch or len(rows) or 1
        while pending:
            batch = [r for r in rows if r['function'] in pending][:nb]
            pending -= {r['function'] for r in batch}
            for fn, row in prove(batch).items():
                reused[fn] = ((fkeys or {}).get(fn) or '-', int(rowby[fn]['line']),
                              spec_runo(fn) if row[1] in ('EQUAL', 'PROVEN', 'WEAK') else set(), [str(x) for x in row])
            fc.save(a.fncache, reused)
            print('fncache: batch done, %d rows cached, %d functions left' % (len(reused), len(pending)), flush=True)
        fc.save(a.fncache, reused)
        out = [reused[r['function']][3] for r in allrows if r['function'] in reused]
    with open('%s/%s.result.tsv' % (a.work, a.unit), 'w') as fh:
        for r in out:
            fh.write('\t'.join(str(x) for x in r) + '\n')
    from collections import Counter
    print(a.unit, dict(Counter(r[1] for r in out)))


if __name__ == '__main__':
    main()
