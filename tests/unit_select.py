#!/usr/bin/env python3
"""unit_select.py: leave out vendor-oracle / mutant units whose inputs did not change (tests/README.check-select.md).

  begin DIR TARGET..  before the units run (units = targets in a class of select_classes.txt): tree snapshot, DIR/sel.trace (units to trace), DIR/sel.unchanged ("unit id run")
  unit DIR UNIT       after a traced unit: DIR/UNIT.trace (strace) -> DIR/UNIT.io
  end DIR             after all units: prints the records of this run (UNITREC lines, read back by `ingest`)
  ingest STORE LOG RUN TREEHASH   gate side: records of a finished full check log of that tree -> STORE
  verify STORE LOG TREE           gate side: rc 1 unless every left-out unit of LOG has a valid record that fits TREE
Environment: CHECK_SEL=select|record, CHECK_SEL_STORE, CHECK_SEL_STRACE, CHECK_SEL_EXTRA (files that count for every unit, comma separated).
Fail-closed: whatever is unknown, unreadable, unresolved or too old means "run the unit"."""
import base64, fcntl, fnmatch, gzip, hashlib, json, os, re, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.realpath(__file__))
MNT = '/mnt/NVMe'
RMNT = os.path.realpath(MNT)
MAXAGE = 14 * 86400
KEEP = 4
HARNESS = ('unit_select.py', 'check_par_one.sh', 'skip_detect.sh')
CALLS = ('open,openat,openat2,creat,execve,execveat,stat,lstat,newfstatat,statx,access,faccessat,faccessat2,readlink,readlinkat,'
         'rename,renameat,renameat2,link,linkat,symlink,symlinkat,mkdir,mkdirat,truncate,chdir,fchdir,clone,clone3,fork,vfork')
VOLATILE = re.compile(r'^(PWD|OLDPWD|SHLVL|_|D|JOBS|P52_\w+|CHECK_\w+|CCACHE_NODIRECT|MAKE\w*|MFLAGS|SSH_\w+|XDG_\w+|DBUS_\w+|'
                      r'INVOCATION_ID|JOURNAL_STREAM|SYSTEMD_\w+|MANAGERPID\w*|MEMORY_PRESSURE_\w+|TERM\w*|COLORTERM|COLUMNS|LINES|'
                      r'DISPLAY|WAYLAND_DISPLAY|WINDOWID|LS_COLORS|HIST\w+|MAIL|HOSTNAME|DEBUGINFOD_\w+|LESSOPEN|'
                      r'T32O_JOBS|T32O_OUT|CC_SEL|CC_TARGS|CC_SCOPEV|CLAUDE\w*|GIT_EDITOR)$')
TMP = tuple(sorted({'/tmp', '/var/tmp', '/dev/shm', os.path.realpath(tempfile.gettempdir())}))
NOISE = ('/proc', '/sys', '/dev', '/run')
CCACHE = tuple(os.path.realpath(p) for p in (os.environ.get('CCACHE_DIR'), os.path.expanduser('~/.cache/ccache'),
                                             os.path.expanduser('~/.ccache')) if p)


MODULES = set(sys.stdlib_module_names) | {'unicorn', 'elftools', 'capstone', 'numpy', 'PIL', 'cv2'}
LISTS = re.compile(r'listdir|scandir|glob|iterdir|os\.walk|\.walk\(')
IMPORT = re.compile(r'^\s*(?:import|from)\s+(\w+)', re.M)


def listing(names, modules):
    """hash of a directory listing; modules: only the names that would shadow a python module from elsewhere"""
    ns = {n for n in names if n not in ('__pycache__', '.p52stamp') and (not modules or n.split('.')[0] in MODULES)}
    return sha('\n'.join(sorted(ns)))


def under(p, roots):
    return any(p == r or p.startswith(r + '/') for r in roots)


def canon(p):
    p = os.path.normpath(p)
    return MNT + p[len(RMNT):] if under(p, (RMNT,)) else p


def sha(b):
    return hashlib.sha256(b if isinstance(b, bytes) else b.encode('utf-8', 'surrogateescape')).hexdigest()


class Tree:
    """The tree W and the per-tree object dir of oracle_env.sh (rec-<tag>), both position independent in a record."""

    def __init__(self, w):
        self.w = canon(os.path.realpath(w))
        self.tests = self.w + '/tests'
        recs = set()
        for v in os.environ.values():
            m = re.match(r'(/\S*/rec-[^/\s]+)/[^/\s]+$', v)
            if m:
                recs.add(canon(m.group(1)))
        self.rec = recs.pop() if len(recs) == 1 else None
        self.cache = {}

    def key(self, p):
        if under(p, (self.w,)):
            return '@W' + p[len(self.w):]
        if self.rec and under(p, (self.rec,)):
            return '@rec' + p[len(self.rec):]
        return p

    def path(self, k):
        if k.startswith('@W'):
            return self.w + k[2:]
        if k.startswith('@rec'):
            return self.rec + k[4:] if self.rec else None
        return k

    def text(self, s):
        if self.rec:
            s = s.replace(self.rec, '@rec')
        return s.replace(self.w, '@W').replace(RMNT, MNT)

    def value(self, k):
        """current value of an input key 'f:PATH' content, 'd:PATH' listing, 'm:PATH' python modules in it, 'e:PATH' exists,
        'a:PATH' absent"""
        if k not in self.cache:
            try:
                self.cache[k] = self._value(k[0], self.path(k[2:]))
            except OSError:
                self.cache[k] = 'none'
        return self.cache[k]

    @staticmethod
    def _value(t, p):
        if p is None:
            return 'none'
        if t == 'f':
            h = hashlib.sha256()
            with open(p, 'rb') as f:
                while b := f.read(1 << 20):
                    h.update(b)
            return h.hexdigest() + ('x' if os.access(p, os.X_OK) else '')
        if t in 'dm':
            return listing(os.listdir(p), t == 'm')
        return 'yes' if os.path.lexists(p) else 'no'


def recipe(tr, unit):
    """What make would run for UNIT with everything remade (all variables expanded); a Makefile edit elsewhere is no input."""
    env = {k: v for k, v in os.environ.items() if k not in ('MAKEFLAGS', 'MAKELEVEL', 'MFLAGS')}
    r = subprocess.run(['make', '--no-print-directory', '-C', HERE, '-Bn', unit], capture_output=True, env=env, timeout=120)
    if r.returncode or not r.stdout.strip():
        return None
    return tr.text(r.stdout.decode('utf-8', 'surrogateescape'))


def makeglobal():
    """Makefile parts that reach every recipe: exports, shell settings, includes, and the check-par recipe itself."""
    out, on = [], False
    for ln in open(HERE + '/Makefile', errors='surrogateescape'):
        if ln.startswith('check-par:'):
            on = True
        elif on and not ln.startswith('\t'):
            on = False
        if on or re.match(r'\s*(-?include|sinclude|(un)?export|SHELL|\.SHELLFLAGS|\.ONESHELL|\.EXPORT_ALL|MAKEFLAGS|vpath|VPATH|\.POSIX)', ln) \
                or re.match(r'[^\t#][^:=]*:[^=]*\bexport\b', ln):
            out.append(ln)
    return ''.join(out)


def common(tr):
    """inputs every unit has"""
    env = '\n'.join('%s=%s' % (k, tr.text(v)) for k, v in sorted(os.environ.items()) if not VOLATILE.match(k))
    r = {'env:': sha(env), 'makeglobal:': sha(makeglobal()), 'extra:': sha(os.environ.get('CHECK_SEL_EXTRA', ''))}
    for p in [tr.tests + '/' + h for h in HARNESS] + [canon(x) for x in os.environ.get('CHECK_SEL_EXTRA', '').split(',') if x]:
        r['f:' + tr.key(p)] = tr.value('f:' + tr.key(p))
    return r


def recid(unit, run, t, inputs):
    return sha(json.dumps([unit, run, t, sorted(inputs.items())]))[:20]


def load(path):
    """store -> {unit: [(id, run, t, inputs)]}; a record that does not match its own id is dropped"""
    with gzip.open(path, 'rt') as f:
        st = json.load(f)
    out = {}
    for u, recs in st['units'].items():
        for r in recs:
            try:
                inp = dict(st['files'][i] for i in r['in'])
                if inp and recid(u, r['run'], r['t'], inp) == r['id']:
                    out.setdefault(u, []).append((r['id'], r['run'], r['t'], inp))
            except (KeyError, IndexError, TypeError, ValueError):
                continue
    return out


def save(path, units):
    files, idx = [], {}
    st = {'v': 1, 'files': files, 'units': {}}
    for u, recs in sorted(units.items()):
        for i, run, t, inp in sorted(recs, key=lambda r: -r[2])[:KEEP]:
            ids = []
            for kv in sorted(inp.items()):
                if kv not in idx:
                    idx[kv] = len(files)
                    files.append(kv)
                ids.append(idx[kv])
            st['units'].setdefault(u, []).append({'id': i, 'run': run, 't': t, 'in': ids})
    tmp = '%s.%d' % (path, os.getpid())
    with gzip.open(tmp, 'wt') as f:
        json.dump(st, f)
    os.replace(tmp, path)


def differs(tr, inputs, now, skip=()):
    """first input whose value is not the recorded one, or None"""
    for k, v in inputs.items():
        if k[0:2] in skip or k in skip:
            continue
        cur = now.get(k) if k.endswith(':') else tr.value(k)
        if cur != v or v == 'none':
            return k
    return None


def snapshot(w):
    snap = {}
    for d, ds, fs in os.walk(w):
        if d == w:
            ds[:] = [x for x in ds if x != '.git']
        ds[:] = [x for x in ds if x != '__pycache__']
        for n in ds + fs:
            p = os.path.join(d, n)
            try:
                snap[p] = os.lstat(p).st_ctime_ns
            except OSError:
                pass
    snap[w] = 0
    return snap


def eligible(targets):
    """the targets of the classes in select_classes.txt"""
    recipes, cur = {}, []
    for ln in open(HERE + '/Makefile', errors='surrogateescape'):
        if ln.startswith('\t'):
            for t in cur:
                recipes[t] = recipes.get(t, '') + ln
        elif re.match(r'[A-Za-z0-9_. -]+:([^=]|$)', ln):
            cur = ln.split(':')[0].split()
    got = set()
    for ln in open(HERE + '/select_classes.txt'):
        if not ln.strip() or ln.startswith('#'):
            continue
        kind, arg = ln.strip().split(None, 1)
        if kind == 'name':
            got |= set(fnmatch.filter(targets, arg))
        elif kind == 'recipe':
            got |= {t for t in targets if arg in recipes.get(t, '')}
        elif kind == 'list':
            r = subprocess.run(['make', '-s', '--no-print-directory', '-C', HERE, '--eval', 'sel-pp:;@echo $(%s)' % arg, 'sel-pp'],
                               capture_output=True, text=True, timeout=120, check=True)
            got |= set(r.stdout.split()) & set(targets)
        else:
            raise ValueError('select_classes.txt: unknown class ' + ln)
    return sorted(got)


def begin(d, targets):
    start = time.time_ns()
    units = eligible(targets)
    tr = Tree(HERE + '/..')
    mode = os.environ.get('CHECK_SEL', '')
    probe = d + '/sel.probe'
    st = os.environ.get('CHECK_SEL_STRACE') or 'strace'
    cmd = [st, '-f', '-y', '-qq', '-s', '4096', '--signal=none', '--seccomp-bpf', '-e', 'trace=' + CALLS, '-o', probe, 'cat', '/dev/null']
    try:
        ok = subprocess.run(cmd, capture_output=True, timeout=60).returncode == 0 and 'openat(' in open(probe).read()
    except (OSError, subprocess.SubprocessError):
        ok = False
    com = common(tr)
    rec = {}
    with ThreadPoolExecutor(8) as ex:
        for u, r in zip(units, ex.map(lambda u: recipe(tr, u), units)):
            if r is not None:
                rec[u] = sha(r)
    left, why = [], []
    if mode == 'select':
        try:
            store = load(os.environ['CHECK_SEL_STORE'])
        except Exception as e:   # noqa: BLE001 (any damage = no records)
            print('check-select: no usable record store (%s): every unit runs' % str(e)[:120])
            store = {}
        now = dict(com, **{'recipe:%s:' % x: h for x, h in rec.items()})
        for u in units:
            bad = 'no record'
            for i, run, t, inp in store.get(u, []):
                if u not in rec or not 0 <= time.time() - t <= MAXAGE:
                    bad = 'no recipe' if u not in rec else 'record too old'
                    continue
                bad = differs(tr, inp, dict(now, **{'recipe:': rec[u]}))
                if bad is None:
                    left.append((u, i, run))
                    break
            if bad:
                why.append((u, bad))
    json.dump({'start': start, 'snap': snapshot(tr.w), 'common': com, 'recipe': rec}, open(d + '/sel.json', 'w'))
    gone = {x[0] for x in left}
    with open(d + '/sel.trace', 'w') as f:
        f.writelines(u + '\n' for u in units if ok and u in rec and u not in gone)
    print('check-select: mode %s, %d units eligible, %d left out as unchanged, %d run%s (begin %.0f s)' % (
        mode, len(units), len(left), len(units) - len(left), '' if ok else ', NOT recorded (strace not usable)', (time.time_ns() - start) / 1e9))
    for u, b in why:
        print('CHECK-SELECTED %s %s' % (u, b))
    with open(d + '/sel.unchanged', 'w') as f:
        f.writelines('%s %s %s\n' % x for x in left)


LINE = re.compile(r'^(\d+)\s+(.*)$')
CALL = re.compile(r'^(\w+)\((.*)\)\s+= (-?\d+|\?)(?:<(.*?)>)?(?: (E\w+).*)?(?: \(.*\))?$', re.S)
RESUME = re.compile(r'^<\.\.\. \w+ resumed>(.*)$', re.S)
ATPATH = re.compile(r'(?:(AT_FDCWD|\d+)(?:<((?:[^>\\]|\\.)*)>)?, )?"((?:[^"\\]|\\.)*)"(\.\.\.)?')


def parse(lines, cwd0, snap, tr):
    """strace lines -> {'in': input keys, 'prod': products of others read, 'out': files written, 'bad': reason or None}"""
    cwd, pend, first, exe, pylist = {}, {}, None, {}, set()
    own, out, inp, prod, bad = set(), set(), set(), set(), []

    def istmp(p):
        return under(p, TMP) and not under(p, (tr.w,))

    def isown(p):
        return p in own or any(q in own for q in tmpparents(p))

    def tmpparents(p):
        while istmp(p) and p not in TMP:
            yield p
            p = os.path.dirname(p)

    def intree(p):
        return under(p, (tr.w,)) and not under(p, (tr.w + '/.git',))

    def write(p, fresh):
        p = canon(p)
        if under(p, NOISE + CCACHE) or '/__pycache__' in p or p in own:
            return
        if not fresh and not istmp(p):
            bad.append('modifies ' + p)
        if p in snap:
            bad.append('writes the source file ' + p)
        own.add(p)
        out.add(p)

    def read(p, kind):
        p = canon(p)
        if p.endswith(' (deleted)') or under(p, NOISE + CCACHE) or p in TMP or isown(p) or not p.startswith('/'):
            return
        m = re.match(r'(.*)/__pycache__(?:/([^/]+?)\.cpython-[^/]*)?$', p)
        if m:                                   # a cached module stands for its source
            if not m.group(2) or kind != 'f':
                return
            q = '%s/%s.py' % (m.group(1), m.group(2))
            p = q if os.path.exists(q) else p
        if kind == 'f' and os.path.isdir(p):    # a directory opened without O_DIRECTORY
            kind = 'd'
        if kind == 'a':
            while intree(p) and p != tr.w and os.path.dirname(p) not in snap:
                p = os.path.dirname(p)          # below a directory that is not there: the directory is what is absent
            inp.add('a:' + p)
        elif istmp(p):
            if kind == 'f':                     # fine when older than the run (checked in end), else no record
                inp.add('f:' + p)
        elif intree(p) and p not in snap:
            if kind != 'e' or not os.path.isdir(p):
                prod.add(p)
        else:
            inp.add(kind + ':' + p)

    for raw in lines:
        m = LINE.match(raw.rstrip('\n'))
        if not m:
            bad.append('trace line: ' + raw[:80])
            continue
        pid, s = m.groups()
        if first is None:
            first = pid
        if s.endswith('<unfinished ...>'):
            pend[pid] = s[:-len('<unfinished ...>')].rstrip()
            continue
        r = RESUME.match(s)
        if r:
            s = pend.pop(pid, '') + r.group(1)
        if s.startswith(('+++', '---')):
            continue
        c = CALL.match(s)
        if not c:
            if re.search(r'\)\s+= \?', s):      # the process ended inside the call
                continue
            bad.append('trace line: ' + s[:80])
            continue
        name, args, ret, rpath, err = c.groups()
        if pid not in cwd:                      # a child seen before the clone of its parent returned
            par = {cwd.get(q) for q, x in pend.items() if x.startswith(('clone', 'fork', 'vfork'))} if pid != first else {cwd0}
            cwd[pid] = par.pop() if len(par) == 1 else None
        ann = re.search(r'AT_FDCWD<(/[^>]*)>', args)
        if ann:
            cwd[pid] = ann.group(1)
        here = cwd[pid]
        if name in ('clone', 'clone3', 'fork', 'vfork'):
            if ret.isdigit():
                cwd[ret] = here
            continue
        if name == 'fchdir':
            q = re.match(r'\d+<(.*)>$', args)
            if ret == '0' and q:
                cwd[pid] = q.group(1)
            elif ret == '0':
                bad.append('fchdir to an unknown directory')
            continue
        paths = []
        for base, bdir, p, cut in ATPATH.findall(args)[:2 if name.startswith(('rename', 'link', 'symlink')) else 1]:
            if '\\' in p or cut:
                bad.append('odd path ' + p[:80])
                continue
            if p == '' and base:
                paths.append(None)              # AT_EMPTY_PATH: the descriptor itself, seen when it was opened
                continue
            if base and base != 'AT_FDCWD' and not bdir and not p.startswith('/'):
                bad.append('unknown directory of ' + p[:80])
                continue
            if not (bdir or here or p.startswith('/')):
                bad.append('unknown working directory for ' + p[:80])
                continue
            paths.append(os.path.join(bdir or here or '/', p))
        if ret == '?' or not paths:
            if ret != '?' and not ret.startswith('-') and not paths:
                bad.append('unresolved call: ' + s[:80])
            continue
        p = paths[0]
        if p is None:
            continue
        good = not ret.startswith('-')
        if name == 'chdir':
            if good:
                cwd[pid] = os.path.realpath(p)
        elif name.startswith(('rename', 'link')):
            if good:
                q = paths[-1]
                if len(paths) != 2 or q is None:
                    bad.append('unresolved ' + s[:80])
                    continue
                if os.path.isdir(q) and not os.path.islink(q) and name.startswith('rename') and not istmp(canon(q)):
                    bad.append('renames a directory to ' + q)
                if name.startswith('link'):
                    read(p, 'f')
                write(q, True)
        elif name.startswith('symlink'):
            if good:
                write(paths[-1], True)
        elif name.startswith('mkdir'):
            if good:
                write(p, True)
        elif name == 'truncate':
            write(p, False)
        elif name in ('open', 'openat', 'openat2', 'creat'):
            fl = args[args.rfind('"') + 1:]
            wr = name == 'creat' or 'O_WRONLY' in fl or 'O_RDWR' in fl
            if good:
                real = rpath or p
                if 'O_TMPFILE' in fl:
                    continue
                if pid == first and not wr and ('O_DIRECTORY' in fl or canon(real) == tr.tests + '/Makefile'):
                    continue                    # the unit's own make (Makefile, $(wildcard)): its part is the recipe hash
                if 'O_DIRECTORY' in fl and exe.get(pid, '').startswith('python') and intree(canon(real)) and canon(real) in snap:
                    pylist.add(canon(real))     # the import system, or the script itself: decided below
                    continue
                if wr:
                    write(real, name == 'creat' or 'O_TRUNC' in fl or 'O_EXCL' in fl or canon(real) in own)
                else:
                    read(real, 'd' if 'O_DIRECTORY' in fl else 'f')
            elif err in ('ENOENT', 'ENOTDIR'):
                read(p, 'a')
        elif name in ('execve', 'execveat'):
            if good:
                real = os.path.realpath(p)
                exe[pid] = os.path.basename(real)
                if not isown(canon(p)):
                    read(real, 'f')
                    try:
                        with open(real, 'rb') as f:
                            b = f.read(200)
                        if b[:2] == b'#!':
                            read(os.path.realpath(b[2:].split(b'\n')[0].split()[0].decode()), 'f')
                    except (OSError, IndexError, UnicodeDecodeError):
                        bad.append('interpreter of ' + p)
            elif err in ('ENOENT', 'ENOTDIR'):
                read(p, 'a')
        else:
            if good:
                read(p, 'e')
            elif err in ('ENOENT', 'ENOTDIR'):
                read(p, 'a')
    # python lists its script directory for every import.  When no script of the tree that this unit read lists directories
    # itself, only a name that shadows an imported module matters, and an imported name that is not there yet.
    if pylist:
        lists, names = False, set()
        for k in list(inp):
            p = k[2:]
            if k[0] == 'f' and intree(p) and p.endswith(('.py', '.sh')) or k[0] == 'f' and p == tr.tests + '/Makefile':
                try:
                    txt = open(p, errors='replace').read()
                except OSError:
                    lists = True
                    break
                lists = lists or bool(LISTS.search(txt))
                names |= set(IMPORT.findall(txt))
        for q in pylist:
            inp.add(('d:' if lists else 'm:') + q)
            for n in names if not lists else ():
                if q + '/' + n + '.py' not in snap and q + '/' + n not in snap:
                    inp |= {'a:%s/%s.py' % (q, n), 'a:%s/%s' % (q, n)}
    if first is None:
        bad.append('empty trace')
    return {'in': sorted(inp), 'prod': sorted(prod), 'out': sorted(out), 'bad': bad[0] if bad else None}


def unit(d, u):
    s = json.load(open(d + '/sel.json'))
    tr = Tree(HERE + '/..')
    t = '%s/%s.trace' % (d, u)
    with open(t, errors='surrogateescape') as f:
        r = parse(f, tr.tests, s['snap'], tr)
    json.dump(r, open('%s/%s.io' % (d, u), 'w'))
    os.unlink(t)


def end(d):
    s = json.load(open(d + '/sel.json'))
    tr = Tree(HERE + '/..')
    snap, start = s['snap'], s['start']
    io, writers = {}, {}
    for u in open(d + '/sel.trace').read().split():
        try:
            io[u] = json.load(open('%s/%s.io' % (d, u)))
        except (OSError, ValueError):
            continue
        for p in io[u]['out']:
            writers.setdefault(p, set()).add(u)
    ran = {u for u in io if open('%s/%s.res' % (d, u)).read().strip() == 'pass' and not os.path.exists('%s/%s.skip' % (d, u))}
    if common(tr) != s['common'] or 'none' in s['common'].values():
        print('check-select: environment, harness or extra file changed during the run or missing: nothing recorded')
        return
    state = {}

    def stable(k):
        """the value read during the run is the one hashed now"""
        if k in state:
            return state[k]
        t, p = k[0], k[2:]
        ok = True
        try:
            if p in snap:
                ok = t in 'dem' or os.lstat(p).st_ctime_ns == snap[p]
            elif t == 'f':
                ok = os.stat(p).st_ctime_ns < start
        except OSError:
            ok = False
        state[k] = ok
        return ok

    def value(k):
        t, p = k[0], k[2:]
        if t == 'a' and under(p, (tr.w,)):
            return 'yes' if p in snap else 'no'
        if t in 'dm' and under(p, (tr.w,)) and p in snap:
            return listing(names.get(p, ()), t == 'm')
        return tr.value(t + ':' + tr.key(p))

    names = {}
    for p in snap:
        names.setdefault(os.path.dirname(p), []).append(os.path.basename(p))
    recs, no = {}, []
    for u in sorted(io):
        if u not in ran:
            continue
        todo, seen, keys, bad = [u], set(), set(), None
        while todo and not bad:
            x = todo.pop()
            if x in seen:
                continue
            seen.add(x)
            bad = io[x]['bad']
            keys |= set(io[x]['in'])
            for p in io[x]['prod']:
                w = writers.get(p, set())
                if x in w:
                    continue
                if not w:
                    bad = bad or 'reads %s, made during the run by an untraced step' % p
                todo += w
        inp = dict(s['common'], **{'recipe:': s['recipe'][u]})
        for x in seen - {u}:
            inp['recipe:%s:' % x] = s['recipe'][x]
        for k in keys:
            if bad:
                break
            v = value(k)
            if not stable(k) or v == 'none' or (k[0] == 'a' and v != 'no'):
                bad = 'input changed during the run: ' + k
            inp[k[0] + ':' + tr.key(k[2:])] = v
        if bad:
            no.append((u, bad))
        else:
            recs[u] = inp
    for u, b in no:
        print('CHECK-NORECORD %s %s' % (u, b))
    files, idx, us = [], {}, {}
    for u, inp in recs.items():
        for kv in inp.items():
            if kv not in idx:
                idx[kv] = len(files)
                files.append(kv)
        us[u] = [idx[kv] for kv in inp.items()]
    b = gzip.compress(json.dumps({'t': int(start / 1e9), 'files': files, 'units': us}).encode())
    e = base64.b64encode(b).decode()
    for i in range(0, len(e), 4000):
        print('UNITREC ' + e[i:i + 4000])
    print('UNITREC-END %s units=%d norecord=%d' % (sha(b), len(us), len(no)))


def states(txt):
    st = {}
    for m in re.finditer(r'^ORACLE-RES (\S+) (ran|skip|fail|unchanged)(?: (\S+))?$', txt, re.M):
        st[m.group(1)] = (m.group(2), m.group(3))
    return st


def ingest(store, log, run, tree):
    lock = open(store + '.lock', 'w')
    fcntl.flock(lock, fcntl.LOCK_EX)
    txt = open(log, errors='replace').read()
    st = states(txt)
    m = re.findall(r'^UNITREC-END (\w+) units=(\d+)', txt, re.M)
    if re.findall(r'^V2TREE=(\S+)$', txt, re.M) != [tree] or not re.search(r'^ORACLE_ENV=1$', txt, re.M) or re.search(r'^CHECK_SCOPE=changed', txt, re.M) \
            or not re.search(r'^==== check summary: ', txt, re.M) or len(m) != 1:
        print('check-select ingest: REFUSED, %s is no finished full check bound to a tree' % log)
        return 1
    b = base64.b64decode(''.join(re.findall(r'^UNITREC (\S+)$', txt, re.M)))
    if sha(b) != m[0][0]:
        print('check-select ingest: REFUSED, records of %s are damaged' % log)
        return 1
    d = json.loads(gzip.decompress(b))
    try:
        units = load(store)
    except Exception as e:   # noqa: BLE001
        print('check-select ingest: new store (%s)' % str(e)[:100])
        units = {}
    run = re.sub(r'\s+', '_', run)
    n = 0
    for u, ids in d['units'].items():
        if st.get(u, ('',))[0] != 'ran':
            continue
        inp = dict(d['files'][i] for i in ids)
        r = (recid(u, run, d['t'], inp), run, d['t'], inp)
        units[u] = [x for x in units.get(u, []) if x[3] != inp] + [r]
        n += 1
    save(store, units)
    print('check-select ingest: %d records of run %s (%d units in the store)' % (n, run, len(units)))
    return 0


def verify(store, log, w):
    txt = open(log, errors='replace').read()
    un = {u: i for u, (s, i) in states(txt).items() if s == 'unchanged'}
    m = re.findall(r'^==== check unchanged: (\d+) ', txt, re.M)
    if not un and not m:
        print('check-select verify: OK, nothing left out')
        return 0
    bad = []
    if len(m) != 1 or int(m[0]) != len(un):
        bad.append('the log counts %s units as unchanged but names %d' % (m, len(un)))
    tr = Tree(w)
    try:
        st = load(store)
    except Exception as e:   # noqa: BLE001
        st = {}
        bad.append('no usable store: %s' % str(e)[:100])
    runs = {}
    for u, i in sorted(un.items()):
        r = [x for x in st.get(u, []) if x[0] == i]
        if not r:
            bad.append('%s: record %s is not in the store' % (u, i))
            continue
        _, run, t, inp = r[0]
        if not 0 <= time.time() - t <= MAXAGE + 86400:
            bad.append('%s: record too old' % u)
        # the runner judged its own /usr, HOME, environment and expanded recipe; here: the tree and the reference data
        k = differs(tr, {k: v for k, v in inp.items() if re.match(r'[f]:(@W/|/mnt/NVMe/)', k)}, {})
        if k:
            bad.append('%s: %s is not the recorded input' % (u, k))
        runs[run] = runs.get(run, 0) + 1
    if bad:
        print('check-select verify: REFUSED, %d faults: %s' % (len(bad), ' | '.join(bad[:5])))
        return 1
    print('check-select verify: OK, %d unchanged, proven by %s' % (len(un), ', '.join('%s (%d)' % x for x in sorted(runs.items()))))
    return 0


def main(a):
    if a[0] == 'begin':
        return begin(a[1], a[2:])
    if a[0] == 'unit':
        return unit(a[1], a[2])
    if a[0] == 'end':
        return end(a[1])
    if a[0] == 'ingest':
        return ingest(a[1], a[2], a[3], a[4])
    if a[0] == 'verify':
        return verify(a[1], a[2], a[3])
    if a[0] == 'calls':
        return print(CALLS)
    sys.exit(__doc__)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:] or ['help']))
