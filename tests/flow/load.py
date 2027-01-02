#!/usr/bin/env python3
"""load.py SOC DIR PARAMS.txt [--write] [--opts "name=value ..."]: the module as it ships is loaded and unloaded twice in the emulator.

Checks: init_module returns 0, no oops / WARN / missing kernel function, cleanup_module gives back everything the module
took (memory, interrupts, clocks, nodes, drivers, io regions), the second load behaves like the first, and every module
parameter has the default that its own description and PARAMS.txt name.  DIR = output of build_ko.sh."""
import re, struct, sys, time
from kmod import ARGS, Kernel, Missing, Stopped, offsets


def params(k):
    """name -> (value, description), from __param and .modinfo of the module"""
    e = k.e; sec = {e.secname[i]: (b | 0x80000000, e.elf.get_section(i)['sh_size']) for i, b in e.secbase.items()}
    types = {}; desc = {}
    for t in e.elf.get_section_by_name('.modinfo').data().split(b'\0'):
        t = t.decode('latin1')
        if t.startswith('parmtype='): n, v = t[9:].split(':', 1); types[n] = v
        elif t.startswith('parm='): n, v = t[5:].split(':', 1); desc[n] = v
    k.param = {}; k.dup = []; out = {}; a, n = sec.get('__param', (0, 0))
    size = next((z for z in (16, 20, 24) if n % z == 0 and all(re.fullmatch(r'[\w.]+', k.cstr(k.r32(a + i * z), 64)) for i in range(n // z))), None)
    if n and size is None: raise Missing('__param layout of this kernel not known')
    for i in range(n // size if n else 0):
        w = struct.unpack('<%dI' % (size // 4), e.read(a + i * size, size)); nm = k.cstr(w[0], 64)
        if '.' in nm: continue          # a parameter of the kernel's own objects
        t = types.get(nm, 'own handler'); p = w[-1]
        if t in ('int', 'uint', 'long', 'ulong'): v = struct.unpack('<i' if t in ('int', 'long') else '<I', e.read(p, 4))[0]
        elif t in ('bool', 'byte'): v = e.read(p, 1)[0]
        elif t in ('short', 'ushort'): v = struct.unpack('<h' if t == 'short' else '<H', e.read(p, 2))[0]
        elif t == 'charp': q = k.r32(p); v = '"%s"' % k.cstr(q) if q else 'NULL'
        elif t.startswith('array of'): v = 'array'
        else: v = t
        if nm in k.param: k.dup.append(nm)
        k.param[nm] = (p, t); out[nm] = (str(v), desc.get(nm, ''))
    return out


def documented(d):
    """the default a parameter description names, or None"""
    for r in (r'\bdefault(?:s to|:|=| is)?\s+(-?(?:0x[0-9a-f]+|\d+))\b(?!\s*[-.%/]\s*\d)(?!\s*(?:[kM]?Hz|[um]?s\b|%))', r'(?:^|[\s,;:(])(-?(?:0x[0-9a-f]+|\d+))\s*(?:=[^,;()]*?)?\(default\b'):
        m = re.findall(r, d, re.I)
        if len(set(m)) == 1: return int(m[0], 0)
    return None


def main():
    soc, d, plist = sys.argv[1:4]; bad = []; t = time.time()
    if soc in ('t10', 't20'): from cam20 import Load20; k = Load20(d + '/ship.o', offsets(d + '/offs.txt'), soc)          # with the V4L2 core of the kernel
    elif soc == 't21': from cam21 import Dev21, SOC; k = Dev21(d + '/tx-isp.ko', offsets(d + '/offs.txt'), SOC[soc], name=soc, strict=True)          # takes the kernel's function table
    else: k = Kernel(d + '/tx-isp.ko', offsets(d + '/offs.txt'), soc, strict=True)
    pa = params(k)
    if '--drop' in sys.argv: k.trap(sys.argv[sys.argv.index('--drop') + 1], lambda *_: 0)      # planted fault: the call has no effect
    if '--twice' in sys.argv:          # planted fault: registered twice
        n = sys.argv[sys.argv.index('--twice') + 1]; one = k.e.hle[n]
        def two(e):
            a = [e.get_reg(x) for x in ARGS]; one(e); e.jump = 0          # the first call may go on in a probe function
            for x, v in zip(ARGS, a): e.uc.reg_write(x, v)
            return one(e)
        k.e.hle[n] = two
    if '--write' in sys.argv:
        open(plist, 'w').write(''.join('%s %s\n' % (n, pa[n][0]) for n in sorted(pa))); print('wrote', plist, len(pa)); return 0
    try: want = dict(l.rstrip('\n').split(' ', 1) for l in open(plist) if l.strip() and l[0] != '#')
    except OSError as x: raise Missing(str(x))
    for n in sorted(set(want) | set(pa)):
        if n not in pa: bad.append('parameter %s is gone (users set it in modules.d)' % n)
        elif n not in want: bad.append('parameter %s=%s is new: add it to %s' % (n, pa[n][0], plist))
        elif want[n] != pa[n][0]: bad.append('parameter %s: default %s, listed %s' % (n, pa[n][0], want[n]))
    for n in k.dup: bad.append('parameter %s is registered twice: insmod fails with "File exists" (openimp #2744)' % n)
    if k.dup: print('\n'.join('%s: RED %s' % (soc, b) for b in bad)); return 1          # the kernel never gets to init_module
    told = 0
    for n, (v, txt) in pa.items():
        q = documented(txt)
        if q is None or not re.fullmatch(r'-?\d+', v): continue
        told += 1
        if q & 0xffffffff != int(v) & 0xffffffff: bad.append('parameter %s: default %s, its description says %d: %s' % (n, v, q, txt[:120]))
    opts = sys.argv[sys.argv.index('--opts') + 1] if '--opts' in sys.argv else ''
    runs = []
    for i in (1, 2):                    # the second load reuses the emulated kernel, like rmmod + insmod
        for b, x in k.img: k.e.uc.mem_write(b, x)
        k.log = []; k.fault = None
        k.set_params(opts); r = k.load(); took = {a: len(b) for a, b in k.res.items() if b}
        if r: bad.append('load %d: init_module returns %d' % (i, r)); print('\n'.join(str(x) for x in k.log[-8:]))
        left = k.unload() if not r else k.left()
        for a, b in left.items(): bad.append('load %d: %d %s not given back: %s' % (i, len(b), a, [(hex(x) if isinstance(x, int) else x, v) for x, v in list(b.items())[:3]]))
        if k.pending: bad.append('load %d: %d work items still queued after the exit' % (i, len(k.pending)))
        on = [k.clkname.get(a, hex(a)) for a, v in k.clk_on.items() if v > 0]
        if on: bad.append('load %d: clocks still on after the exit: %s' % (i, on))
        if k.fault: bad += ['load %d: %s' % (i, x) for x in k.faults()]
        runs.append((took, [x for x in k.log if x[0] != 'printk'], sorted({v for v in took})))
        k.res.clear(); k.pending.clear()
    if runs[0][:2] != runs[1][:2]: bad.append('second load differs from the first: %s / %s' % (runs[0][:2], runs[1][:2]))
    print('%s: took %s' % (soc, ' '.join('%s:%d' % x for x in sorted(runs[0][0].items()))))
    print('%s: %d parameters, %d with a default in their description, %.0f s' % (soc, len(pa), told, time.time() - t))
    if '--known' in sys.argv:           # listed faults: named, not hidden; a stale row is red
        for l in open(sys.argv[sys.argv.index('--known') + 1]):
            if l[0] == '#' or l.count('|') != 2: continue
            who, txt, no = (x.strip() for x in l.split('|')); who = who.split()
            if who[0] != soc or not all(x in opts.split() for x in who[1:]): continue
            hit = [b for b in bad if txt in b]; bad = [b for b in bad if txt not in b]
            if hit: print('%s: KNOWN FAULT %s: %s' % (soc, no, hit[0][:160]))
            else: bad.append('listed fault does not occur any more, delete its row: %s | %s' % (txt, no))
    for b in bad[:40]: print('%s: RED %s' % (soc, b))
    return int(bool(bad))


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'module stopped', x)); rc = 1
    sys.exit(rc)
