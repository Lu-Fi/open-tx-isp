#!/usr/bin/env python3
"""directpath.py INC FUNC [FUNC ...]   (openimp #1480)

Post-pass of gen.sh / gen_defog.sh: in the listed translated functions (the per-frame AE / defog work) every
guarded memory access vae_lw/lh/lhu/lb/lbu/sw/sh/sb(addr, pc) becomes the direct access vd_*(addr, pc)
(driver/t41/tx_isp_t41_vae.h: one load/store like the OEM instruction, no noinline range/alignment check).
Init / deinit / API / PM entry points keep the guard.  The pc argument (OEM instruction offset) stays as a
reference.  Idempotent; exits 1 when a listed function is missing.
tests/check_t41_vae_direct_1480.sh checks the result (source and object)."""
import re, sys

path, funcs = sys.argv[1], sys.argv[2:]
src = open(path).read()
acc = re.compile(r'\bvae_(lw|lhu|lh|lbu|lb|sw|sh|sb)\(')
missing = []
for f in funcs:
    m = re.search(r'^u64 noinline vae_%s\(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp\)\n\{\n(.*?)\n\}\n' % re.escape(f), src, re.S | re.M)
    if not m:
        missing.append(f)
        continue
    body = acc.sub(lambda x: 'vd_%s(' % x.group(1), m.group(1))
    src = src[:m.start(1)] + body + src[m.end(1):]
open(path, 'w').write(src)
if missing:
    sys.exit('directpath: not found in %s: %s' % (path, ' '.join(missing)))
