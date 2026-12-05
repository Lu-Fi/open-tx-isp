#!/usr/bin/env python3
"""Guard (openimp #1186/#1187/#1190/#1191): lost branch-delay-slot loads in lifted bit chains.

Stock MIPS code tests one mask bit per block and loads the next bit in the branch delay slot
(`beqz v0,next; ext v0,s3,N+1,1`).  Where the lift dropped that load, a taken branch carries the old
`v0` into the next block's test, so one clear (or set) bit skips every following block.  Pattern:
`int _bc_R_n = R == 0;` (or `!=`) directly followed by `if (_bc_R_n) { goto L; }` where the first
statement at label L tests R again.  Compiled code only (outside `#if 0` / `#ifndef REGTRACE_KERNEL_TREE_BUILD`).
Known sites are listed in BASELINE (per function count); a new site fails, a shrinking count is reported.
--mutate: an injected site must fail."""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from t41_anchor_1167_check import compiled_lines

FILES = ['t21/tx_isp_t21_recovered.c', 't23/tx_isp_t23_core.c', 't30/tx_isp_t30_recovered.c',
         't31/tx_isp_tuning.c', 't40/tx_isp_t40_recovered.c', 't41/tx_isp_t41_recovered.c']
BASELINE = {('t40/tx_isp_t40_recovered.c', 'tiziano_load_custom'): 7}   # openimp #1191 (T40, open)


def scan(text):
    src = text.split('\n')
    comp = {i for i, _ in compiled_lines(src)}
    hits = {}
    i = 0
    while i < len(src):
        m = re.match(r'^[A-Za-z_].*?\b(\w+)\s*\([^;]*$', src[i])
        if m and i + 1 < len(src) and src[i + 1] == '{' and i in comp:
            name, e = m.group(1), i + 1
            while e < len(src) and src[e] != '}':
                e += 1
            body = [src[j] for j in range(i + 2, e) if j in comp and src[j].strip()]
            lab = {mm.group(1): k for k, l in enumerate(body) for mm in [re.match(r'^(\w+):\s*$', l)] if mm}
            for k in range(len(body) - 1):
                mm = re.match(r'^\s*int (_bc_\w+) = (\w+) [!=]= 0;$', body[k])
                if not mm:
                    continue
                g = re.match(r'^\s*if \(%s\) \{ goto (\w+); \}$' % mm.group(1), body[k + 1])
                r = mm.group(2)
                if g and g.group(1) in lab and lab[g.group(1)] + 1 < len(body) and re.search(
                        r'^\s*(int _bc_\w+ = %s [!=]= 0;|if \(%s [!=]= 0\))' % (r, r), body[lab[g.group(1)] + 1]):
                    hits[name] = hits.get(name, 0) + 1
            i = e
        i += 1
    return hits


def check(texts, quiet=False):
    bad = 0
    for f, text in texts.items():
        for fn, n in sorted(scan(text).items()):
            base = BASELINE.get((f, fn), 0)
            if n > base:
                bad = 1
                if not quiet:
                    print('lifted_delay_slot_check: %s %s: %d lost delay-slot load(s) (baseline %d)' % (f, fn, n, base))
            elif n < base and not quiet:
                print('lifted_delay_slot_check: %s %s: %d < baseline %d (update BASELINE)' % (f, fn, n, base))
    return bad


def main():
    drv = os.path.join(HERE, '..', 'driver')
    texts = {f: open(os.path.join(drv, f), errors='replace').read() for f in FILES if os.path.exists(os.path.join(drv, f))}
    if check(texts):
        sys.exit(1)
    if '--mutate' in sys.argv:
        inj = ('int32_t t41_mut_probe(uint32_t a0)\n{\n    uint32_t v0 = a0 & 1;\n\nL1:\n'
               '    int _bc_v0_1 = v0 == 0;\n    if (_bc_v0_1) { goto L2; }\n    v0 = (a0 >> 1) & 1;\n\nL2:\n'
               '    int _bc_v0_2 = v0 == 0;\n    if (_bc_v0_2) { goto L3; }\n\nL3:\n    return 0;\n}\n')
        mut = dict(texts)
        mut['t41/tx_isp_t41_recovered.c'] = mut.get('t41/tx_isp_t41_recovered.c', '') + '\n' + inj
        if not check(mut, quiet=True):
            print('lifted_delay_slot_check: mutation (injected lost delay-slot load) not detected')
            sys.exit(1)
    print('lifted_delay_slot_check: ok (no new lost delay-slot loads in compiled lifted code)')


if __name__ == '__main__':
    main()
