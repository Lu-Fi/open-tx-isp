#!/usr/bin/env python3
"""user_format_scan.py <driver dir>...: printf-like calls whose format is not a constant of the source.

A format is constant when it is a string literal (also a macro that starts with one, or a ?: of them) or the name of a
const char array.  Prints "file:line: call" for every other one; exit 1 when there is one.
"""
import os
import re
import sys

FMT = {'sprintf': 1, 'snprintf': 2, 'scnprintf': 2, 'seq_printf': 1, 'kasprintf': 1, 'printk': 0, 'isp_printf': 1,
       'pr_err': 0, 'pr_warn': 0, 'pr_info': 0, 'pr_debug': 0, 'dev_err': 1, 'dev_warn': 1, 'dev_info': 1, 'panic': 0,
       'kthread_run': 2, 'kthread_create': 2, 'private_kthread_run': 2, 'request_module': 0, 'private_printk': 0,
       'private_sprintf': 1, 'private_snprintf': 2, 'private_seq_printf': 1, 'tx_isp_seq_printf': 1}
CALL = re.compile(r'(?<![\w.>])(%s)\s*\(' % '|'.join(FMT))


def strip(text):
    """comments and the inside of strings to blanks, line numbers kept"""
    def sub(m):
        t = m.group(0)
        return '"' + ' ' * (len(t) - 2) + '"' if t[0] == '"' else re.sub(r'[^\n]', ' ', t)
    return re.sub(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*', sub, text, flags=re.S)


def args(text, i):
    """top-level arguments of the call whose '(' is before position i"""
    out, depth, start = [], 0, i
    while i < len(text):
        c = text[i]
        if c in '([{':
            depth += 1
        elif c in ')]}':
            if depth == 0:
                return out + [text[start:i]]
            depth -= 1
        elif c == ',' and depth == 0:
            out.append(text[start:i])
            start = i + 1
        i += 1
    return out


bad = n = 0
for d in sys.argv[1:]:
    files = {}
    for root, _, names in os.walk(d):
        for f in sorted(names):
            if f.endswith(('.c', '.h', '.inc')):
                with open(os.path.join(root, f), encoding='utf-8', errors='replace') as h:
                    files[os.path.join(root, f)] = strip(h.read())
    all_text = '\n'.join(files.values())
    const = set(re.findall(r'\bconst\s+(?:unsigned\s+)?char\s+(?:\*\s*const\s+)?(\w+)\s*(?:\[[^\]]*\]\s*(?:__attribute__\s*\(\(.*?\)\)\s*)?)?=', all_text))
    const |= set(re.findall(r'^[ \t]*#[ \t]*define[ \t]+(\w+)(?:\([^)]*\))?[ \t]+(?:KERN_\w+[ \t]*)?\\?\n?[ \t]*"', all_text, re.M))
    for name, text in files.items():
        for m in CALL.finditer(text):
            line = text.rfind('\n', 0, m.start()) + 1
            head = text[line:m.start()]
            if re.match(r'\s*#\s*define', head) or re.search(r'\b(?:void|int|int32_t|uint32_t|char)\s*\*?\s*$', head):
                continue
            a = args(text, m.end())
            k = FMT[m.group(1)]
            if len(a) <= k:
                continue
            f = re.sub(r'\bKERN_\w+|KBUILD_MODNAME', ' ', a[k]).strip()
            n += 1
            parts = [p.strip() for p in f.split('?', 1)[1].split(':')] if '?' in f else [f]
            if all('"' in p[:1] or re.match(r'\(?\w+', p) and re.match(r'\(?(?:const char \*\)\(?)?(\w+)', p).group(1) in const or p.startswith('("')
                   for p in parts):
                continue
            bad += 1
            print('%s:%d: %s(... %s ...)' % (name, text.count('\n', 0, m.start()) + 1, m.group(1), ' '.join(f.split())[:90]))
if not n:
    print('no printf-like call found')
sys.exit(1 if bad or not n else 0)
