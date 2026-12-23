#!/usr/bin/env python3
"""oracle_auto keep-table guard (openimp #1841): keep_tree() must drop the names gcc reports as undeclared under any
locale.  gcc quotes them 'x' with LC_ALL=C and with U+2018/U+2019 under a UTF-8 locale; the ASCII-only pattern dropped
nothing there and the whole T41 recovered unit was booked UNIT_DOES_NOT_BUILD.
--mutate: the ASCII-only pattern must fail the check."""
import os, re, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import oracle_auto as oa

UTF8 = "u.c:168934:10: error: ‘VAE_ST’ undeclared here (not in a function)\nnote: ‘VAE_ST’ is a function-like macro"
ASCII = "u.c:7:3: error: 'tisp_foo' undeclared (first use in this function)\nu.c:9:1: error: 'bar' undeclared here"


def check(fn):
    if fn(UTF8) != {'VAE_ST'}: return 'UTF-8 quotes: %r' % sorted(fn(UTF8))
    if fn(ASCII) != {'tisp_foo', 'bar'}: return 'ASCII quotes: %r' % sorted(fn(ASCII))
    if fn("error: unknown type name 'u99'"): return 'matched a line without "undeclared"'
    if 'undeclared_names(err) & set(fns)' not in open(oa.__file__).read():
        return 'keep_tree does not use undeclared_names()'
    return None


err = check(oa.undeclared_names)
if err:
    print('oracle_auto_keepnames_check: FAIL ' + err); sys.exit(1)
if '--mutate' in sys.argv and check(lambda e: set(re.findall(r"'(\w+)' undeclared", e))) is None:
    print('oracle_auto_keepnames_check: mutant ASCII-only pattern survived'); sys.exit(1)
print('oracle_auto_keepnames_check: ok')
