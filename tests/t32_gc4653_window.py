#!/usr/bin/env python3
"""Replay of the T32 gc4653 start after each flip mode, see check_t32_gc4653_window.sh (Lu-Fi/openimp#2577)."""
import re
import sys

NAME = 'check_t32_gc4653_window'
KEPT = (0x0347, 0x0a73)		# not reset by 0x03fe = 0xf0 (read on the PRJ007 module)


def strip(s):
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    return re.sub(r'//.*', '', s)


def reglist(s, name):
    m = re.search(r'struct regval_list %s\[\] = \{(.*?)\n\};' % name, s, re.S)
    if not m:
        raise ValueError('list %s not found' % name)
    return [(int(a, 16), int(b, 16)) for a, b in re.findall(r'\{\s*(0x[0-9a-fA-F]+)\s*,\s*(0x[0-9a-fA-F]+)\s*\}', m[1])]


def body(s, name):
    m = re.search(r'\nstatic int %s\([^)]*\) \{(.*?)\n\}' % name, s, re.S)
    if not m:
        raise ValueError('function %s not found' % name)
    return m[1]


def flip_regs(s, m):
    """registers of sensor_set_hvflip with a value per mode"""
    b = re.search(r'if \(m < 4\) \{(.*?)\n\t\}', body(s, 'sensor_set_hvflip'), re.S)[1]
    t = re.search(r'gc4653_flip_win\[4\]\[3\] = \{(.*?)\n\};', s, re.S)[1]
    win = [[int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', r)] for r in re.findall(r'\{([^{}]*)\}', t)]
    regs = {}
    for reg, val in re.findall(r'sensor_write\(sd, (0x[0-9a-f]+), ([^;]*)\);', b):
        i = re.fullmatch(r'gc4653_flip_win\[m\]\[(\d)\]', val)
        regs[int(reg, 16)] = win[m][int(i[1])] if i else {'m': m, '0x60 | m': 0x60 | m}[val]
    return regs


def check(src):
    s = strip(src)
    want = flip_regs(s, 0)
    if len(want) != 5:
        return 'flip function: %d registers per mode, expected 5' % len(want)
    calls = re.findall(r'sensor_write_(array|init)\(sd, wsize->regs\)', s)
    if len(calls) < 2:
        return 'fewer than 2 writers of the init list'
    if 'sensor_write_init' in s:
        b = body(s, 'sensor_write_init')
        if not re.search(r'int ret = sensor_write_array\(sd, regs\);\s*return ret \? ret : ', b):
            return 'sensor_write_init does not write the init list first'
        tail = [r for n in re.findall(r'sensor_write_array\(sd, (\w+)\)', b) if n != 'regs' for r in reglist(s, n)]
    lists = re.findall(r'struct regval_list (sensor_init_regs_\w+)\[\]', s)
    if len(lists) != 2:
        return '%d init lists, expected 2' % len(lists)
    for name in lists:
        ini = reglist(s, name)
        if (0x03fe, 0xf0) not in ini[:2]:
            return '%s: no soft reset at the head' % name
        for how in calls:
            for m in range(4):
                old = flip_regs(s, m)
                regs = {r: old[r] for r in KEPT}
                for r, v in ini + (tail if how == 'init' else []):
                    regs[r] = v
                for r, v in want.items():
                    # a register the soft reset clears reads its reset value: 0 for 0x0101
                    got = regs.get(r, 0)
                    if got != v:
                        return '%s after flip mode %d: 0x%04x = 0x%02x, unflipped 0x%02x' % (name, m, r, got, v)
    return None


def main():
    src = open(sys.argv[1]).read()
    e = check(src)
    if e:
        print('%s: %s' % (NAME, e))
        return 1
    print('%s: ok (2 init lists, 2 writers, 4 modes before the start)' % NAME)
    if '--mutate' not in sys.argv:
        return 0
    muts = (('\t{0x0347, 0x02},\n\t{0x0352', '\t{0x0352'), ('\t{0x0a73, 0x60},\n', ''), ('{0x0347, 0x02},', '{0x0347, 0x03},'),
            ('ret = sensor_write_init(sd, wsize->regs)', 'ret = sensor_write_array(sd, wsize->regs)'),
            ('ret += sensor_write_init(sd, wsize->regs)', 'ret += sensor_write_array(sd, wsize->regs)'),
            ('return ret ? ret : sensor_write_array(sd, gc4653_window_normal);', 'return ret;'),
            ('{ 0x02, 0x08, 0x08 },	/* normal */', '{ 0x03, 0x08, 0x08 },	/* normal */'))
    for a, b in muts:
        if a not in src:
            print('%s: mutation does not apply: %r' % (NAME, a))
            return 1
        try:
            alive = check(src.replace(a, b, 1)) is None
        except ValueError:
            alive = False
        if alive:
            print('%s: mutation survived: %r' % (NAME, a))
            return 1
    print('%s: --mutate ok (%d/%d)' % (NAME, len(muts), len(muts)))
    return 0


sys.exit(main())
