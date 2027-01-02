#!/usr/bin/env python3
"""t20_topics.py [--mutate] [DRIVER_DIR]: the topics of the T10 / T20 driver keep their state to themselves (openimp #1958, docs/DRIVER_LAYOUT.md).

The topics of a group are built as one unit, so the compiler does not notice a topic that uses a static variable or function
of its neighbour, or the state machine object of its neighbour in the firmware context.  This test reads the text:
  1. a static variable or function of one .c file is named in no other file
  2. a variable that several files may name is in SHARED, with the reason, and is declared in a header
  3. no .c file declares something of another one itself (extern, prototype): the header of the topic does
  4. the objects of the firmware context (struct t20_fsm_<name>, isp-><name>.) are used by their topics only (OBJECT, FIELD);
     hdr (state, interrupt mask) belongs to the dispatcher in irq and module.  A number as offset counts as well
"""
import glob, os, re, shutil, sys, tempfile

D = ('algo', 'core', 'input', 'chan')   # folders of driver/t20


def topic(b):
    """the topic of a firmware file 'algo/<topic>.c', else ''"""
    return b[5:-2] if b.startswith('algo/') else ''


def tree(d):
    """the sources of driver/t20 by path below it: the folders and the shared headers of the main folder"""
    fs = [f for x in D for f in glob.glob('%s/t20/%s/*.[ch]' % (d, x))] + glob.glob(d + '/t20/*.h')
    return sorted(f for f in fs if not f.endswith('.mod.c'))
TOPICS = 'ae af awb chan color debug input iqbin irq lsc module noise osdep raw sharp tone tunctl util wdr'.split()
SHARED = {  # variable: why it is no function
    'stab': 'the table of the tuning interface: stock layout, every topic and the library read and write it',
    '__fw': 'the memory of the firmware, stock layout; its parts belong to the topics (OBJECT)',
    't20_isp_top_lock': 'the one lock for the shared top registers',
    't20_trace_events': 'trace switch', 't20_trace': 'trace switch', 'isp_runtime_trace': 'trace switch',
}
SDK = {     # the header of the SDK declares them with its own types, the firmware does not include it
    'sensor_init', 'system_set_interrupt_handler', 'system_init_interrupt',
}
OBJECT = {  # object of the firmware context: its topics
    'sensor': 'input', 'cmos': 'ae', 'ae': 'ae', 'awb': 'awb', 'color_matrix': 'color', 'matrix_yuv': 'color', 'iridix': 'tone',
    'sharpening': 'sharp', 'flash': 'irq', 'general': 'irq module wdr', 'dis': 'chan', 'crop': 'chan', 'defect_pixel': 'raw',
    'noise_reduction': 'noise',
}
FIELD = {   # a field with a topic of its own
    'sensor.black_again_reg': 'ae', 'sensor.black_again_log2': 'ae', 'sensor.field_da': 'awb', 'sensor.field_f1': 'irq',
    'general.antifog_on': 'tone', 'general.antifog_preset': 'tone', 'general.scene_mode': 'tunctl module',
    'general.register_address': 'osdep', 'general.register_size': 'osdep', 'general.register_source': 'osdep module', 'general.sbus': 'osdep module',
}


def plain(t):
    """without comments, strings and preprocessor lines' text that is no code; the line numbers stay"""
    keep = lambda m: re.sub(r'[^\n]', ' ', m.group(0))
    return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', keep, t, flags=re.S)


def toplevel(t):
    """the text outside of { } and ( ), the rest as spaces"""
    out, d = [], 0
    for c in re.sub(r'(?m)^[ \t]*#(?:\\\n|.)*', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), t):
        if c in '{(':
            d += 1
            out.append(c if d == 1 else ' ')
        elif c in '})':
            out.append(c if d == 1 else ' ')
            d = max(d - 1, 0)
        else:
            out.append(c if d == 0 or c == '\n' else ' ')
    return ''.join(out)


def names(top, text=''):
    """{name: 'static' | 'global'} of the variables and functions a file defines, and the set of its extern names"""
    own, ext = {}, {}
    pos = 0
    for st in re.split(r'(?<=;)|(?<=\})(?=\s*\n\s*(?:[A-Za-z_]))', top):
        line = top.count('\n', 0, pos) + 1 + (len(st) - len(st.lstrip('\n \t'))and st[:len(st) - len(st.lstrip())].count('\n'))
        pos += len(st)
        s = ' '.join(re.sub(r'\{[^}]*\}', '{}', st).split())
        if not s or re.match(r'(typedef|MODULE_|module_|EXPORT_|_Static_assert|T20_CTX)\b', s):
            continue
        is_ext = re.match(r'extern\b', s)
        s1 = re.sub(r'__attribute__\s*\([^)]*\)|__section\s*\([^)]*\)', '', s.split('=')[0])
        f = re.search(r'(\w+)\s*\(\s*\)', s1)
        if f:
            if is_ext:
                ext[f.group(1)] = line
            elif s.rstrip().endswith('}') or '{}' in s:
                own[f.group(1)] = 'static' if re.search(r'\bstatic\b', s) else 'global'
            elif re.match(r'(?:\w+[\s*]+)+\w+\s*\(\s*\)\s*;$', s1.strip()):
                ext.setdefault(f.group(1), -line)    # a prototype
            continue
        if re.match(r'(struct|enum|union)\s+\w*\s*\{\}\s*;?$', s1.strip()) or re.match(r'(struct|enum|union)\s+\w+\s*;$', s1.strip()):
            continue
        for v in re.sub(r'\{\}', ' x ', s1.rstrip(';')).split(','):
            m = re.search(r'(\w+)\s*(?:\[[^\]]*\]\s*)*(?:\w*BSS\w*)?\s*$', v)
            if not m or re.fullmatch(r'\d+|struct|enum|x', m.group(1)):
                continue
            (ext if is_ext else own)[m.group(1)] = line if is_ext else 'static' if re.search(r'\bstatic\b', s) else 'global'
    for v in re.findall(r'\bDEFINE_[A-Z]+\((\w+)\)|\bDECLARE_\w+\((\w+)', text):
        own[v[0] or v[1]] = 'static'
    return own, ext


def check(d):
    bad, text, own, pro = [], {}, {}, []
    for f in tree(d):
        b = os.path.relpath(f, d + '/t20')
        text[b] = plain(open(f, errors='replace').read())
        if b in ('algo/fw.c', 'core/core.c'):
            continue
        o, e = names(toplevel(text[b]), text[b])
        if b.endswith('.c'):
            own[b] = o
            pro += [(b, n, l) for n, l in e.items()]
    for b, n, l in pro:     # an extern line, or the prototype of a function of another file here
        if l > 0 or any(n in o for c, o in own.items() if c != b) and n not in own[b] and n not in SDK:
            bad.append('%s:%d declares %s itself: include the header of its topic' % (b, abs(l), n))
    word = {b: {} for b in text}
    for b, t in text.items():
        for i, l in enumerate(t.split('\n'), 1):
            for w in set(re.findall(r'(?<![\w.>])[A-Za-z_]\w*', re.sub(r'->\s*', '->', l))):
                word[b].setdefault(w, i)
    funcs = {b: set(re.findall(r'(?m)^[A-Za-z_][^;{}=]*?\b(\w+)\s*\([^;{}]*\)\s*\{', t)) for b, t in text.items()}
    for b, o in own.items():
        for n, kind in o.items():
            fn = n in funcs[b]
            if (fn and kind == 'global') or n in SHARED:
                continue
            for c in text:
                if c not in (b, 'algo/fsm.h') and n in word[c] and n not in own.get(c, {}) and not re.search(r'(?m)^\s*#\s*define\s+%s\b' % n, text[c]):
                    if fn and re.search(r'(?m)^(T20_FW_FN|T20_CORE_FN)\b[^;]*\b%s\s*\(' % n, text[c]):
                        continue
                    bad.append('%s:%d names %s, private in %s' % (c, word[c][n], n, b))
    obj = '|'.join(OBJECT)
    use = re.compile(r'struct\s+t20_fsm_(%s)\b|(?<!\w)(%s)\s*\.\s*([a-zA-Z_]\w*)|(?<![\w.>])(%s)->(\w+)' % (obj, obj, obj))
    cnt = {}
    for b, t in text.items():
        tp = topic(b)
        if tp not in TOPICS:
            continue
        for i, l in enumerate(t.split('\n'), 1):
            for m in use.finditer(l):
                o = m.group(1) or m.group(2) or m.group(4)
                fld = m.group(3) or m.group(5)
                if m.group(4) and not re.search(r'struct t20_fsm_%s \*\s*%s\b' % (o, o), t):
                    continue
                if fld == 'hdr' or tp in FIELD.get('%s.%s' % (o, fld), OBJECT[o]).split():
                    continue
                if m.group(1) and any(tp in v.split() for k, v in FIELD.items() if k.startswith(o + '.')):
                    continue
                cnt.setdefault((tp, o), []).append('%s:%d uses %s%s, the state of %s' % (b, i, o, '.' + fld if fld else '', FIELD.get('%s.%s' % (o, fld), OBJECT[o])))
    # numbers instead of names: [0x1524 / 4], (char *)ctx + 0x1524
    at = [(int(a, 16), n) for n, a in re.findall(r'T20_CTX_FSM\(t20_fsm_\w+, (\w+), [^\n]*?/\* (0x\w+) \*/', open(d + '/t20/algo/fsm.h').read().replace('\t', ' '))]
    num = re.compile(r'\[(0x[0-9a-f]+) ?/ ?[124]\]|\b(?:ctx|isp|dev|api|base|owner) \+ (0x[0-9a-f]+)\b')
    assert len(at) == 14, at
    for b, t in text.items():
        if topic(b) in TOPICS:
            for i, l in enumerate(t.split('\n'), 1):
                for m in num.finditer(l):
                    v = int(m.group(1) or m.group(2), 16)
                    o = ([n for a, n in at if a <= v] or [None])[-1]
                    if v >= 0x100 and topic(b) not in OBJECT[o].split():
                        cnt.setdefault((topic(b), o), []).append('%s:%d reads 0x%x of the context, in %s, the state of %s' % (b, i, v, o, OBJECT[o]))
    for v in cnt.values():
        bad += v
    return bad


MUTANTS = [  # file, text, replacement: each reaches into another topic
    ('algo/ae.c', 't20_awb_ccm_frame_done();\n}', 't20_ccm_awb_updates = 0;\n}'),
    ('algo/ae.c', '	if (!on) {', '	if (!on && !t20_antifog_on) {'),
    ('algo/tone.c', 't20_ae_hist_total(ISP_CTX)', 'ISP_CTX->ae.hist_total'),
    ('algo/chan.c', 't20_ae_roi(c)', 't20_member(c, ae.roi)'),
    ('algo/wdr.c', 't20_ae_gain_log2((struct t20_isp_ctx *)base)', '(uint32_t)base[0x2cc / 4]'),
    ('algo/color.c', 't20_awb_color_temp(isp);', '((struct t20_fsm_awb *)&isp->awb)->color_temp;'),
    ('algo/irq.c', 't20_awb_set_speed(isp, 1, 1);', 't20_awb_last_rg = 1;'),
    ('algo/awb.c', 't20_color_ccm(isp)', 'isp->color_matrix.ccm_to'),
    ('algo/raw.c', '#include "int.h"\n', '#include "int.h"\nextern int t20_mesh_mode;\n'),
    ('core/tunctl.c', 'isp_frame_done_reset();', 'frame_done_cnt = 0;'),
    ('core/module.c', 'isp_set_interrupt_ops(sd);', 'use_to_intc_sd = sd;'),
    ('algo/ae.c', '#include "int.h"\n', '#include "int.h"\nvoid isp_frame_done_wakeup(void);\n'),
    ('input/sensor.c', '#include "../units.h"\n', '#include "../units.h"\nextern int t20_trace;\n'),
    ('core/tunctl.c', 't20_dpc_ratio_get()', 't20_dpc_ratio'),
]


def mutate(d):
    with tempfile.TemporaryDirectory() as w:
        for f in tree(d):
            os.makedirs(os.path.dirname(w + '/t20/' + os.path.relpath(f, d + '/t20')), exist_ok=True)
            shutil.copy(f, w + '/t20/' + os.path.relpath(f, d + '/t20'))
        for f, a, b in MUTANTS:
            p = w + '/t20/' + f
            t = open(p).read()
            if a not in t:
                return ['mutant not applied: %s: %s' % (f, a.strip())]
            open(p, 'w').write(t.replace(a, b, 1))
            if not check(w):
                return ['not noticed: %s: %s' % (f, b.strip())]
            open(p, 'w').write(t)
    return []


if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if x != '--mutate']
    d = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../driver')
    b = check(d) or ('--mutate' in sys.argv and mutate(d)) or []
    for l in b:
        print('FAIL: ' + l)
    print('t20_topics: ' + ('FAIL' if b else 'ok'))
    sys.exit(1 if b else 0)
