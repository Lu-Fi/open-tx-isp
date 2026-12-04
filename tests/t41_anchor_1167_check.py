#!/usr/bin/env python3
"""t41_anchor_1167_check.py [--mutate] [driver.c] [baseline]   (Lu-Fi/openimp #1167)

The T41 lift addressed stock tx-isp-t41.ko (md5 4bf4e6fb) .bss objects as `&ivdc_threshold_line (+ offset)`: the
lifter put the first stock .bss symbol (ivdc_threshold_line, .bss+0) in for the section base and often dropped the
addend.  In our object ivdc_threshold_line is a lone int module parameter, so every such access reads/writes
unrelated memory (#1132, #1165).  Fixed sites name the real stock .bss symbol (stock nm of 4bf4e6fb).

Guard: no compiled function may hold more `&ivdc_threshold_line` uses than the per-function baseline
(tests/t41_anchor_1167.baseline), and no function outside the baseline may hold any.  "Compiled" = outside
`#if 0` blocks and outside `#ifndef REGTRACE_KERNEL_TREE_BUILD` blocks (Kbuild defines it); other conditionals
count as compiled (conservative).  A shrinking count is reported, not failed (refresh with --write-baseline).
Second check (LESSONS 2026-12-03): after `r = (T *)&<object>;` the lift often added the stock .bss address of that
object (`r = r + 15960`).  Once the anchor is replaced by the real object, that addition is a second offset; any
`r = r + N` with N in the stock .bss address range 12000..20999 right after such an assignment fails
(the .data/.rodata anchors sclk_name / __pow2_lut are #1169 and excluded).
--mutate: a new anchor access in a compiled function must fail, the same text inside `#if 0` must pass, and a
double stock offset must fail.
#1169 (data_anchor_sites): the .data / .rodata anchors &sclk_name / &__pow2_lut may only appear as a plain
assignment (not followed by a stock section offset) or as the #1139 keep-alive operand; --mutate injects four
such accesses (must fail) and a field access inside sclk_name (must pass)."""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ANCHOR = '&ivdc_threshold_line'


def compiled_lines(lines):
    """yield (index, text) of lines the Kbuild build compiles (mini preprocessor, see module doc)"""
    stack = []          # per #if level: (active_now, parent_active, taken)
    active = True
    for i, l in enumerate(lines):
        s = l.strip()
        m = re.match(r'#\s*(if|ifdef|ifndef|elif|else|endif)\b\s*(.*)', s)
        if m:
            d, cond = m.group(1), re.sub(r'/\*.*?\*/|//.*', '', m.group(2)).strip()
            if d in ('if', 'ifdef', 'ifndef'):
                if d == 'if' and cond in ('0', '1'):
                    v = cond == '1'
                elif d == 'ifndef' and cond == 'REGTRACE_KERNEL_TREE_BUILD':
                    v = False
                elif d == 'ifdef' and cond == 'REGTRACE_KERNEL_TREE_BUILD':
                    v = True
                else:
                    v = None    # unknown: compiled (conservative), and so is its #else
                stack.append((active, v))
                active = active and v is not False
            elif d == 'elif':
                parent, v = stack[-1]
                active = parent and v is not True
            elif d == 'else':
                parent, v = stack[-1]
                active = parent and v is not True
            elif d == 'endif' and stack:
                active, _ = stack.pop()
            continue
        if active:
            yield i, l


def scan(text):
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    lines = [re.sub(r'//.*', '', l) for l in text.split('\n')]
    counts, fn = {}, None
    sig = re.compile(r'^[A-Za-z_][\w \t\*]*?\b(\w+)\s*\([^;]*$')
    for i, l in compiled_lines(lines):
        if l and not l[0].isspace() and l[0] not in '{}#':
            m = sig.match(l)
            if m:
                fn = m.group(1)
        if l.startswith('}'):
            pass
        n = l.count(ANCHOR)
        if n:
            counts[fn or '<file scope>'] = counts.get(fn or '<file scope>', 0) + n
    return counts


DOUBLE_EXCLUDE = ('ivdc_threshold_line', 'sclk_name', '__pow2_lut')   # #1169: .data/.rodata anchors


def double_offsets(text):
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    lines = [re.sub(r'//.*', '', l) for l in text.split('\n')]
    asg = re.compile(r'^\s*(\w+)\s*=\s*\([^)]*\)\s*&(\w+);\s*$')
    add = re.compile(r'^\s*(\w+)\s*=\s*(?:\([^)]*\))?\s*(\w+)\s*\+\s*(\d+)\s*;\s*$')
    cur, bad = {}, []
    for i, l in compiled_lines(lines):
        if l and not l[0].isspace() and l[0] not in '{}#' and '(' in l and not l.rstrip().endswith(';'):
            cur = {}
        m = asg.match(l)
        if m:
            cur[m.group(1)] = m.group(2)
            continue
        m = add.match(l)
        if m and m.group(1) == m.group(2) and m.group(1) in cur:
            if 12000 <= int(m.group(3)) < 21000 and cur[m.group(1)] not in DOUBLE_EXCLUDE:
                bad.append('line %d: %s = &%s, then + %s (stock .bss address added twice)'
                           % (i + 1, m.group(1), cur[m.group(1)], m.group(3)))
            cur.pop(m.group(1), None)
            continue
        m = re.match(r'^\s*(\w+)\s*=', l)
        if m:
            cur.pop(m.group(1), None)
    return bad


# openimp #1169: the same lift used the first stock .data / .rodata symbols (sclk_name, 12 B; __pow2_lut) for the
# section base.  Allowed compiled uses: the #1139 keep-alive operand `"r"((uintptr_t)(&__pow2_lut))` and a plain
# `r = (cast)&sclk_name;` / `r = (cast)&__pow2_lut;` that is not followed by `r = r + N` (N >= 12 for sclk_name,
# i.e. past the object) before r is reassigned.  Anything else (anchor + N, anchor as memcpy/memset/printk
# argument, anchor added to an index) fails: name the stock object (tx-isp-t41.ko 4bf4e6fb nm / section dump).
DATA_ANCHORS = {'sclk_name': 12, '__pow2_lut': 132}
KEEPALIVE = re.compile(r'"r"\(\(uintptr_t\)\(&__pow2_lut\)\)')


def data_anchor_sites(text):
    text = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    lines = [re.sub(r'//.*', '', l) for l in text.split('\n')]
    asg = re.compile(r'^\s*(\w+)\s*=\s*\([^)]*\)\s*&(sclk_name|__pow2_lut);\s*$')
    add = re.compile(r'^\s*(\w+)\s*=\s*(?:\([^)]*\))?\s*(\w+)\s*\+\s*(\d+)\s*;\s*$')
    cur, bad = {}, []
    for i, l in compiled_lines(lines):
        if l and not l[0].isspace() and l[0] not in '{}#' and '(' in l and not l.rstrip().endswith(';'):
            cur = {}
        m = asg.match(l)
        if m:
            cur[m.group(1)] = m.group(2)
            continue
        m = add.match(l)
        if m and m.group(1) == m.group(2) and m.group(1) in cur:
            if int(m.group(3)) >= DATA_ANCHORS[cur[m.group(1)]]:
                bad.append('line %d: %s = &%s, then + %s (stock section offset on the #1169 anchor)'
                           % (i + 1, m.group(1), cur[m.group(1)], m.group(3)))
            cur.pop(m.group(1), None)
            continue
        m = re.match(r'^\s*(\w+)\s*=', l)
        if m:
            cur.pop(m.group(1), None)
        if re.search(r'&(sclk_name|__pow2_lut)\b', KEEPALIVE.sub('', l)):
            bad.append('line %d: %s (#1169 anchor used other than a plain assignment)' % (i + 1, l.strip()[:100]))
    return bad


def load_baseline(path):
    b = {}
    for l in open(path):
        l = l.split('#')[0].split()
        if len(l) == 2:
            b[l[0]] = int(l[1])
    return b


def check(text, base, quiet=False):
    got = scan(text)
    bad = ['%s: %d &ivdc_threshold_line uses, baseline %d' % (f, n, base.get(f, 0))
           for f, n in sorted(got.items()) if n > base.get(f, 0)] + double_offsets(text) + data_anchor_sites(text)
    if not quiet:
        for b in bad:
            print('FAIL t41_anchor_1167: ' + b)
        shrink = [f for f in base if got.get(f, 0) < base[f]]
        if shrink:
            print('t41_anchor_1167: %d baseline entries shrank (refresh with --write-baseline): %s'
                  % (len(shrink), ' '.join(shrink[:8]) + (' ...' if len(shrink) > 8 else '')))
    return not bad, got


def main():
    args = sys.argv[1:]
    mutate = '--mutate' in args
    write = '--write-baseline' in args
    args = [a for a in args if not a.startswith('--')]
    src = args[0] if args else os.path.join(HERE, '../driver/t41/tx_isp_t41_recovered.c')
    bpath = args[1] if len(args) > 1 else os.path.join(HERE, 't41_anchor_1167.baseline')
    text = open(src, encoding='utf-8', errors='replace').read()
    if write:
        got = scan(text)
        with open(bpath, 'w') as f:
            f.write('# openimp #1167: compiled T41 functions that still use &ivdc_threshold_line (lifted stock .bss\n'
                    '# anchor), with the allowed count.  Only shrinks; see tests/t41_anchor_1167_check.py.\n')
            for k in sorted(got):
                f.write('%s %d\n' % (k, got[k]))
        print('t41_anchor_1167: baseline written, %d functions, %d uses' % (len(got), sum(got.values())))
        return 0
    base = load_baseline(bpath)
    ok, got = check(text, base)
    if not ok:
        return 1
    print('t41_anchor_1167: ok (%d compiled anchor uses in %d functions, baseline %d)'
          % (sum(got.values()), len(got), sum(base.values())))
    if not mutate:
        return 0
    # mutation 1: a new anchor access in a compiled function (tisp_bcsh_api_get_hue, a plain bcsh_info reader)
    m = re.search(r'int32_t tisp_bcsh_api_get_hue\(uint32_t a0, uintptr_t a1\)\n\{\n', text)
    if not m:
        print('FAIL t41_anchor_1167: mutation anchor tisp_bcsh_api_get_hue not found')
        return 1
    inj = '    *(uint32_t *)((char *)&ivdc_threshold_line + 16216) = 0;\n'
    if check(text[:m.end()] + inj + text[m.end():], base, quiet=True)[0]:
        print('FAIL t41_anchor_1167: mutation (new anchor access in a compiled function) not caught')
        return 1
    if not check(text[:m.end()] + '#if 0\n' + inj + '#endif\n' + text[m.end():], base, quiet=True)[0]:
        print('FAIL t41_anchor_1167: the same access inside #if 0 was counted as compiled')
        return 1
    dbl = '    v0 = (unsigned int *)&af_info;\n    v0 = v0 + 15960;\n'
    if check(text[:m.end()] + dbl + text[m.end():], base, quiet=True)[0]:
        print('FAIL t41_anchor_1167: mutation (double stock offset after a named object) not caught')
        return 1
    for name, inj in (('.rodata anchor + stock offset', '    v0 = (unsigned int *)&__pow2_lut;\n    v0 = v0 + 7236;\n'),
                      ('.data anchor + stock offset', '    v1 = (unsigned int *)&sclk_name;\n    v1 = v1 + 15488;\n'),
                      ('.rodata anchor as memcpy source', '    memcpy((void *)a1, (void *)(uintptr_t)&__pow2_lut, 20);\n'),
                      ('.data anchor as memcpy target', '    memcpy((void *)(uintptr_t)&sclk_name, (void *)a1, 92);\n')):
        if check(text[:m.end()] + inj + text[m.end():], base, quiet=True)[0]:
            print('FAIL t41_anchor_1167: mutation (#1169 %s) not caught' % name)
            return 1
    if not check(text[:m.end()] + '    v0 = (unsigned int *)&sclk_name;\n    v0 = v0 + 4;\n' + text[m.end():], base, quiet=True)[0]:
        print('FAIL t41_anchor_1167: a field inside sclk_name (+4) was flagged')
        return 1
    print('t41_anchor_1167: mutations ok')
    return 0


if __name__ == '__main__':
    sys.exit(main())
