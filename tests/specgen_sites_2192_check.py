#!/usr/bin/env python3
"""specgen sites() must return offsets that are valid for the ORIGINAL line, also after a string literal (openimp #2192):
the old code searched a copy whose strings were shortened to "" and so shifted every later site left.
--mutate: the old masking (strings -> "") must fail the check."""
import os, re, sys
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', 'tools', 'ko_emu'))
import specgen
if '--mutate' in sys.argv:
    MUT = specgen.MUT
    def old_sites(line):        # the old rule: strings shortened to "" (offsets of the copy)
        code = re.sub(r'"(\\.|[^"\\])*"', '""', line).split('//')[0]
        return [(m.start(), m.end(), i, rep) for i, (rx, rep) in enumerate(MUT) for m in re.finditer(rx, code)]
    specgen = type('M', (), {'sites': staticmethod(old_sites)})
CASES = [
    ('\t\tprivate_seq_printf(seq, "%s\\n", *(void **)((char *)aisp + 0xc8));', ['+', '0xc8']),
    ('\tpr_info("a == b %d", x + 3);', ['+', '3']),
    ('\tx = a + 1;', ['+', '1']),
]
bad = 0
for line, want in CASES:
    got = [line[s:e].strip() for s, e, i, r in specgen.sites(line)]
    got = [g for g in got if g in want]
    if got != want:
        print('FAIL sites %r: %r, want %r' % (line, got, want)); bad += 1
    for s, e, i, r in specgen.sites(line):
        if line[s:e] != line[s:e].strip() and not line[s:e].strip():
            print('FAIL blank site'); bad += 1
print('specgen_sites_2192_check: %s (%d cases)' % ('FAIL' if bad else 'ok', len(CASES)))
if '--mutate' in sys.argv:
    sys.exit(0 if bad else 1)
sys.exit(1 if bad else 0)
