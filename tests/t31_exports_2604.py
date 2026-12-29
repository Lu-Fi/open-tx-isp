#!/usr/bin/env python3
"""t31_exports_2604.py [--mutate] [repo]   (openimp #2604)

TX_ISP_T31_EXPORT_ALL=y turns every EXPORT_SYMBOL of driver/t31 on.  An export of a function that is gone stops that build
and no other one sees it: each exported name needs a definition in driver/t31, driver/common or driver/include.
"""
import glob
import os
import re
import sys

EXP = re.compile(r'^[ \t]*EXPORT_SYMBOL(?:_GPL)?\((\w+)\)', re.M)
DEF = re.compile(r'^[A-Za-z_][\w \t*]*[ \t*\n](\w+)[ \t]*\([^;{}]*\)\s*\{', re.M)
VAR = re.compile(r'^[A-Za-z_][\w \t*]*[ \t*](\w+)[ \t]*(?:\[[^\]\n]*\][ \t]*)*(?:=|;|__)', re.M)


def stale(src):
    text = re.sub(r'/\*.*?\*/|//[^\n]*', '', src, flags=re.S)
    text = re.sub(r'^[ \t]*#line[^\n]*\n', '', text, flags=re.M)
    exp = sorted(set(EXP.findall(text)))
    have = set(DEF.findall(text)) | set(VAR.findall(text))
    out = [n for n in exp if n not in have]
    return exp, out


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    files = [f for d in ('t31', 'common', 'include') for f in sorted(glob.glob(os.path.join(repo, 'driver', d, '*.[ch]*')) + glob.glob(os.path.join(repo, 'driver', d, '*.inc')))]
    src = '\n'.join(open(f, errors='replace').read() for f in dict.fromkeys(files) if f.endswith(('.c', '.h', '.inc')))
    exp, bad = stale(src)
    if bad or len(exp) < 100:
        print('t31_exports_2604: FAIL %d exports, without a definition: %s' % (len(exp), ' '.join(bad)))
        return 1
    if '--mutate' in sys.argv:
        for m in ('\nEXPORT_SYMBOL(isp_mem_init);\n', '\nextern int gone_2604(int a);\nEXPORT_SYMBOL_GPL(gone_2604);\n'):
            if not stale(src + m)[1]:
                print('t31_exports_2604: mutant survived: ' + m.strip())
                return 1
    print('t31_exports_2604: ok (%d exports)' % len(exp))
    return 0


sys.exit(main())
