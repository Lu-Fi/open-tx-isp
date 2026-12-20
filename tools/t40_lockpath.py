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
        if m.group(2) not in ('R_MIPS_LO16', 'R_MIPS_26'): continue   # the lui half does not name the call register
        if re.search(r'_lock_irqsave$', s): funcs[cur][-1][3] = 'L'
        elif re.search(r'_unlock_irqrestore$', s): funcs[cur][-1][3] = 'U'
        continue
    m = re.match(r'^\s+([0-9a-f]+):\s+(\S+)\s*(.*)$', ln)
    if m: funcs[cur].append([int(m.group(1), 16), m.group(2), m.group(3), None])
BR = re.compile(r'^(b|beq|bne|beqz|bnez|bgez|bltz|bgtz|blez|bal|bc1t|bc1f|beql|bnel)$')
for fn, ins in funcs.items():
    if not any(i[3] == 'L' for i in ins): continue
    idx = {a: k for k, (a, *_r) in enumerate(ins)}
    # #1564: an L/U mark is on the addiu (LO16) that builds the callee address or on a jal (R_MIPS_26).  Follow the
    # register by forward data flow over the CFG (moves copy it, writes and calls kill it, s-registers survive calls)
    # and mark the jalr / tail-call jr that uses it: the scheduler may put the call far from the addiu or reuse the
    # register for a second call on another path.
    STORE = {'sb', 'sh', 'sw', 'swl', 'swr', 'sc', 'swc1', 'sdc1', 'sd'}
    NODST = {'mtc1', 'mthi', 'mtlo', 'ctc1', 'mult', 'multu', 'div', 'divu', 'madd', 'maddu', 'msub', 'msubu',
             'teq', 'tne', 'sync', 'nop', 'ssnop', 'ehb', 'cache', 'pref', 'break', 'syscall', 'eret'}
    CALLER = {'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7', 't8', 't9', 'at', 'ra'}
    ops = lambda k: [x.strip() for x in ins[k][2].split('<')[0].split(',') if x.strip()]
    isbr = lambda k: bool(BR.match(ins[k][1])) or ins[k][1] in ('j', 'jal', 'jalr', 'jalr.hb', 'jr', 'jr.hb')
    def nxt(k):
        if k > 0 and isbr(k - 1):   # k is a delay slot
            op = ins[k - 1][1]
            if op in ('jr', 'jr.hb') or (op == 'j'): return []
            if op in ('jal', 'jalr', 'jalr.hb'): return [k + 1] if k + 1 < len(ins) else []
            t = re.search(r'([0-9a-f]+) <', ins[k - 1][2]); out = []
            if t and int(t.group(1), 16) in idx: out.append(idx[int(t.group(1), 16)])
            if op != 'b' and k + 1 < len(ins): out.append(k + 1)
            return out
        return [k + 1] if k + 1 < len(ins) else []
    def step(k, st):
        st = dict(st); op = ins[k][1]; o = ops(k)
        if ins[k][3] and op in ('addiu', 'ori') and o: st[o[0]] = ins[k][3]
        elif op == 'move' and len(o) == 2: st[o[0]] = st.get(o[1]) if o[1] in st else None; st.pop(o[0], None) if st[o[0]] is None else None
        elif op not in STORE and op not in NODST and not isbr(k) and o: st.pop(o[0], None)
        if k > 0 and ins[k - 1][1] in ('jal', 'jalr', 'jalr.hb'):   # leaving the slot of a call
            for r in CALLER: st.pop(r, None)
        return st
    IN = {0: {}}; work = [0]
    while work:
        k = work.pop(); out = step(k, IN[k])
        for j in nxt(k):
            if j not in IN: IN[j] = out; work.append(j)
            else:
                m2 = {r: v for r, v in IN[j].items() if out.get(r) == v}
                if m2 != IN[j]: IN[j] = m2; work.append(j)
    mark = {}
    for k in range(len(ins)):
        op = ins[k][1]
        if op == 'jal' and ins[k][3]: mark[k] = ins[k][3]
        elif op in ('jalr', 'jalr.hb', 'jr', 'jr.hb') and k in IN:
            r = ops(k)[-1] if ops(k) else None
            if r != 'ra' and IN[k].get(r): mark[k] = IN[k][r]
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
