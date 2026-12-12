import re, subprocess, sys
od, base, new, lst = sys.argv[1:5]
def dis(o, fn):
    t = subprocess.run([od, '-dr', '--no-show-raw-insn', '-j', '.text.' + fn, o], capture_output=True, text=True).stdout
    out = []
    for l in t.split('\n')[6:]:
        if '\t' not in l: continue
        f = l.split('\t', 1)[1]
        f = re.sub(r'-?\b\d+\(', 'N(', f)                 # load/store displacement
        f = re.sub(r',-?\d+$', ',N', f)                     # addiu/lui/ori immediates
        f = re.sub(r'R_MIPS_\S+\s+\S+', 'REL', f)
        f = re.sub(r'\b[0-9a-f]+ <[^>]*>', 'T', f)          # branch targets
        out.append(f)
    return out
bad = []
names = [l.split()[1] for l in open(lst) if l.startswith('DIFF')]
for n in names:
    fn = n
    a, b = dis(base, fn), dis(new, fn)
    if not a or a != b: bad.append(n)
print('%d DIFF functions, %d differ beyond data offsets/immediates: %s' % (len(names), len(bad), ' '.join(bad[:20])))
