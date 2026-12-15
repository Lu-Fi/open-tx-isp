#!/usr/bin/env python3
"""check_t41_fs_pm_1472.py [--mutate] [driver dir]  (openimp #1472)
Source guard: T41 fs_resume_module (vendor 0xfad4) / fs_suspend_module (0x1117c) return -EINVAL for NULL and error
pointers and compare state / count / channel state signed (slti / slt); suspend returns 0, not the printf result.
Unicorn proof vs the vendor: tests/t41_fs_pm_1472_oracle.py.  --mutate: every old-code variant must fail."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith('--')]
SRC = os.path.join(args[0] if args else os.path.join(HERE, '..', 'driver', 't41'), 'tx_isp_t41_recovered.c')
RULES = [
    ('int32_t fs_resume_module(uintptr_t fs_arg)\n{',
     ['(uintptr_t)-4095)\n        return -EINVAL;', '(int)fs->initialized < 2', 'i >= (int)fs->channel_count', '(int)channel->state < 3', '    int i;'],
     ['unsigned int i;', 'fs_arg >= (uintptr_t)-4095)\n        return 0;']),
    ('int32_t fs_suspend_module(uintptr_t fs_arg)\n{',
     ['int32_t ret = -EINVAL;', 'ret = 0;', '(int)fs->state < 2', 'return ret;'],
     ['ret = (uintptr_t *)', 'uintptr_t *ret', 'fs->state < 2) ']),
]
def body(s, head):
    i = s.find(head)
    return None if i < 0 else s[i:s.find('\n}\n', i) + 3]
def check(s):
    bad = []
    for head, req, forb in RULES:
        b = body(s, head)
        if b is None: bad.append('missing ' + head.split('(')[0]); continue
        bad += ['%s: lacks %r' % (head.split('(')[0], r) for r in req if r not in b]
        bad += ['%s: has %r' % (head.split('(')[0], f) for f in forb if f in b]
    return bad
s = open(SRC).read()
bad = check(s)
if '--mutate' in sys.argv:
    if bad: print('mutate: tree itself fails'); sys.exit(1)
    muts = [('(uintptr_t)-4095)\n        return -EINVAL;', '(uintptr_t)-4095)\n        return 0;'), ('(int)fs->initialized < 2', 'fs->initialized < 2'),
            ('i >= (int)fs->channel_count', 'i >= fs->channel_count'), ('(int)channel->state < 3', 'channel->state < 3'),
            ('    int32_t ret = -EINVAL;', '    int32_t ret = 0;'), ('(int)fs->state < 2', 'fs->state < 2'),
            ('    ret = 0;\n    /* Nothing to suspend', '    /* Nothing to suspend')]
    live = 0
    st = s.find(RULES[0][0])
    for a, b in muts:
        if a not in s[st:]: print('mutation target gone: %r' % a); live += 1; continue
        if not check(s[:st] + s[st:].replace(a, b, 1)): print('SURVIVED: %r' % a); live += 1
    print('mutants: %d/%d killed' % (len(muts) - live, len(muts))); sys.exit(1 if live else 0)
for m in bad: print('FAIL', m)
print('check_t41_fs_pm_1472: ' + ('FAIL' if bad else 'ok')); sys.exit(1 if bad else 0)
