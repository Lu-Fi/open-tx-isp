#!/usr/bin/env python3
"""plain_inline_regions.py <recovered .c>   (openimp #2505)

Every local include and all code of the file sits in a plain-inline region (driver/include/tx_isp/tx_isp_plain_inline.h),
and no kernel header is first read inside one: its inlines have to stay always_inline.  Exit 0 = ok, 1 = not.
"""
import re
import sys

OPEN, CLOSE = '#include "../include/tx_isp/tx_isp_plain_inline.h"', '#pragma pop_macro("inline")'
# read by the local headers in front of the kernel includes of the file
FIRST = ('types', 'errno', 'string', 'math64', 'compiler', 'bitops')
bad, on, seen, regions = [], False, [], 0
for i, l in enumerate(open(sys.argv[1], encoding='latin-1').read().split('\n'), 1):
    if l == OPEN:
        if on:
            bad.append('line %d: region opened twice' % i)
        if not regions:
            bad += ['<linux/%s.h> is first read inside a region' % w for w in FIRST if 'linux/%s.h' % w not in seen]
        on = True
        regions += 1
        continue
    if l == CLOSE:
        if not on:
            bad.append('line %d: region closed twice' % i)
        on = False
        continue
    m = re.match(r'\s*#\s*include\s*([<"])([^>"]+)', l)
    if m and m[1] == '<':
        if on:
            bad.append('line %d: kernel header <%s> inside a region' % (i, m[2]))
        seen.append(m[2])
    elif (m or re.match(r'(static|int|void|u?int\d+_t)\b.*[({]', l)) and not on and not l.endswith(';'):
        bad.append('line %d outside the regions: %s' % (i, l[:60]))
if not on:
    bad.append('the code at the end is not in a region')
for b in bad:
    print('plain_inline_regions: ' + b)
sys.exit(bool(bad))
