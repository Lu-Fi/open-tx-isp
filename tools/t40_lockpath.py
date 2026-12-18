#!/usr/bin/env python3
"""lockpath.py OBJDUMP OBJ: per function, is there a CFG path from a spin-lock call to a return without an unlock?
(path-insensitive; MIPS delay slots: the branch target/fallthrough is taken after the slot)"""
import re, subprocess, sys
od, obj = sys.argv[1], sys.argv[2]
txt = subprocess.run([od, '-dr', '--no-show-raw-insn', obj], capture_output=True, text=True).stdout
funcs = {}; cur = None
for ln in txt.split('\n'):
    m = re.match(r'^([0-9a-f]+) <(.+)>:$', ln)
    if m: cur = m.group(2); funcs[cur] = []; continue
    if cur is None: continue
    m = re.match(r'^\s+([0-9a-f]+): (R_MIPS_\S+)\s+(\S+)', ln)
    if m and funcs[cur]:
        s = m.group(3)
        if re.search(r'_lock_irqsave$', s): funcs[cur][-1][3] = 'L'
        elif re.search(r'_unlock_irqrestore$', s): funcs[cur][-1][3] = 'U'
        continue
    m = re.match(r'^\s+([0-9a-f]+):\s+(\S+)\s*(.*)$', ln)
    if m: funcs[cur].append([int(m.group(1), 16), m.group(2), m.group(3), None])
BR = re.compile(r'^(b|beq|bne|beqz|bnez|bgez|bltz|bgtz|blez|bal|bc1t|bc1f|beql|bnel)$')
for fn, ins in funcs.items():
    if not any(i[3] == 'L' for i in ins): continue
    idx = {a: k for k, (a, *_r) in enumerate(ins)}
    # an L/U mark is on the lui/addiu; the call happens at the next jalr: move the mark there
    mark = {}
    for k, i in enumerate(ins):
        if i[3]:
            for j in range(k, min(k + 8, len(ins))):
                if ins[j][1] in ('jalr', 'jalr.hb', 'jr', 'jr.hb') and ins[j][2] not in ('ra',):
                    mark[j] = i[3]; break
    def succ(k):
        op, arg = ins[k][1], ins[k][2]
        if op in ('jr', 'jr.hb') and arg == 'ra': return []
        if op in ('jr', 'jr.hb'): return []   # tail call
        if BR.match(op):
            t = re.search(r'([0-9a-f]+) <', arg)
            out = []
            if t and int(t.group(1), 16) in idx: out.append(idx[int(t.group(1), 16)])
            if op != 'b' and k + 2 < len(ins): out.append(k + 2)
            return [('slot', k + 1, o) for o in out]
        return [k + 1] if k + 1 < len(ins) else []
    bad = []
    for start, m in mark.items():
        if m != 'L': continue
        seen = set(); st = [start + 2]   # after the call's delay slot
        while st:
            k = st.pop()
            if k in seen or k >= len(ins): continue
            seen.add(k)
            if mark.get(k) == 'U': continue
            if mark.get(k) == 'L' and k != start: bad.append('relock@%x' % ins[k][0]); continue
            op, arg = ins[k][1], ins[k][2]
            if op in ('jr', 'jr.hb'):
                if arg == 'ra' or mark.get(k) != 'U': bad.append('exit@%x' % ins[k][0])
                continue
            for s in succ(k):
                if isinstance(s, tuple):
                    if mark.get(s[1]) == 'U': continue
                    st.append(s[2])
                else:
                    st.append(s)
    print(fn, 'OK' if not bad else 'PATH ' + ' '.join(sorted(set(bad))[:6]))
