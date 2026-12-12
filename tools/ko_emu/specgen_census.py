#!/usr/bin/env python3
"""specgen_census.py: why does the spec generator give up?  (openimp #1291)

  specgen_census.py --soc t41 --ko VENDOR.ko --tree WT --inventory INVENTORY.tsv --work DIR [--units u1,u2] [--check-soc SH]
                    [--reuse] [--tsv OUT.tsv]
Builds every driver unit object like oracle_auto.py (Kbuild flags, -fkeep-static-functions), runs 'specgen.py gen'
for every non-machine function and prints the UNGEN reason histogram (reason = first word of the generator output,
GEN = a spec was written).  No emulation: a cheap before/after measure of generator changes.  --reuse keeps
existing DIR/<soc>/<unit>.base.o objects.  --tsv writes function, unit, reason, detail.
"""
import argparse, collections, contextlib, csv, io, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import specgen  # noqa: E402

_cache = {}
_orig = specgen.elf_syms


def _elf_syms(path):          # one parse per object (gen() parses the vendor module and the unit per call)
    if path not in _cache:
        _cache[path] = _orig(path)
    return _cache[path]


specgen.elf_syms = _elf_syms


_inc = {}


def unit_of(tree, soc, f):
    """driver/<soc>/x.inc or .h: the first driver/<soc>/*.c that #includes it (its functions are compiled there)"""
    if f.endswith('.c') or not f.startswith('driver/%s/' % soc):
        return f
    if f not in _inc:
        d = '%s/driver/%s' % (tree, soc); b = os.path.basename(f); _inc[f] = f
        for c in sorted(os.listdir(d)):
            if c.endswith('.c') and re.search(r'#\s*include\s+"%s"' % re.escape(b), open(os.path.join(d, c), errors='replace').read()):
                _inc[f] = 'driver/%s/%s' % (soc, c); break
    return _inc[f]


def main():
    ap = argparse.ArgumentParser()
    for k in ('soc', 'ko', 'tree', 'inventory', 'work'):
        ap.add_argument('--' + k, required=True)
    ap.add_argument('--units', default=''); ap.add_argument('--reuse', action='store_true'); ap.add_argument('--tsv', default='')
    ap.add_argument('--check-soc', dest='check_soc', default='/mnt/NVMe/git/scratch-clones/session-110bf918/audit/delift/oracle-check-soc.sh')
    ap.add_argument('--cpus', default='4-15')
    ap.add_argument('--machine', action='store_true', help='also lifted (status machine) functions, .inc/.h ones in their including unit')
    a = ap.parse_args()
    inv = [r for r in csv.DictReader(open(a.inventory), delimiter='\t') if a.machine or r['status'] != 'machine']
    inv = [dict(r, file=unit_of(a.tree, a.soc, r['file']), def_file=r['file']) for r in inv]
    units = sorted({os.path.basename(r['file'])[:-2] for r in inv if re.match(r'^driver/%s/[^/]*\.c$' % a.soc, r['file'])})
    if a.units:
        units = [u for u in units if u in a.units.split(',')]
    hist = collections.Counter(); rows = []
    for u in units:
        o = '%s/%s/%s.base.o' % (a.work, a.soc, u)
        if not (a.reuse and os.path.exists(o)):
            ok = False
            for fl in ('-fkeep-static-functions', ''):
                env = dict(os.environ, FILE=u, WT=a.tree, WORK=a.work, MKBASE='1', CPUS=a.cpus, ORACLE_CFLAGS=fl)
                if subprocess.run(['bash', a.check_soc, a.soc], env=env, capture_output=True).returncode == 0 and os.path.exists(o):
                    ok = True; break
            if not ok:
                print('unit %s does not build' % u, file=sys.stderr); continue
        for r in inv:
            if not r['file'].endswith('/%s.c' % u):
                continue
            src = '%s/%s' % (a.tree, r['def_file'])      # an .inc/.h function: prototype and body live in that file
            rg = specgen.def_range(open(src, errors='replace').read().split('\n'), r['function'], int(r['line']))
            ln = rg[0] + 1 if rg else int(r['line'])
            ns = argparse.Namespace(ko=a.ko, obj=o, src=src, func=r['function'], line=ln, out='/dev/null')
            buf = io.StringIO()
            try:
                with contextlib.redirect_stdout(buf):
                    rc = specgen.gen(ns)
            except Exception as ex:      # a generator crash is a reason too
                rc = 9; buf.write('CRASH %s' % ex)
            txt = buf.getvalue().strip().split('\n')[-1] if rc else 'GEN'
            why = txt.split()[0] if txt else 'EMPTY'
            hist[why] += 1; rows.append((r['function'], u, why, txt[:300]))
    for k, v in hist.most_common():
        print('%6d %s' % (v, k))
    if a.tsv:
        with open(a.tsv, 'w') as f:
            for x in rows:
                f.write('\t'.join(x) + '\n')


if __name__ == '__main__':
    main()
