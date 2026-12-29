#!/usr/bin/env python3
"""specgen.py: SoC-generic spec generator for the binary oracle (tools/ko_emu/t33_binoracle.py), openimp #539.

A block costs no hand work: our whole driver unit (driver/<soc>/<unit>.c compiled with the Kbuild flags, as
deepcode/check-soc.sh does) is the "ours" side and runs in Unicorn next to the vendor tx-isp-<soc>.ko; no wrapper.

  specgen.py gen  --ko VENDOR.ko --obj UNIT.o --src UNIT.c --func NAME [--line N] --out SPEC
        writes the spec of one function: RET and ARG kinds from the C prototype, CALLS for every function the
        code calls (relocations of .rel.text.NAME of our object that the vendor module also has), GLOBAL for every
        writable data symbol both objects have with the same size, REGWIN when system_isp_* is called.
        Exit 3 = not generable (prototype not parsed / vendor symbol missing / callee unknown): the reason is printed.
  specgen.py mutate --src UNIT.c --func NAME --line N --lines L --k K --out UNIT.mK.c
        the K-th automatic mutant (one token of the function body: comparison flip, && <-> ||, constant +1,
        + <-> -, & <-> |, negated if): prints the mutated line; exit 3 if the function has no K-th site.
Kinds: pointer -> buf:512, u8/bool -> r:0:255/r:0:1, u16 -> r:0:65535, other scalars -> u32; a 64-bit result -> v0v1.
One-sided callees (openimp #1291): a vendor module function ours does not call (ours inlined it) runs natively on the vendor
side, an ours-only helper of our unit (no vendor counterpart, the vendor inlined it) runs on ours; their callees and data
are checked/compared like the function's own (depth RUN_DEPTH, at most RUN_MAX each; '# RUN-VENDOR' / '# RUN-OURS' lines).
Our callee X pairs with the vendor's private_X (kernel wrapper export: CALLS private_X|X), foo_isra_N / foo_part_N with
the vendor clone foo.isra.N / foo.part.N, regtrace_X with X; vendor lock wrappers (private_mutex_lock ...) are NOPs like
the SILENT kernel lock helpers on ours.
"""
import argparse, os, re, struct, sys

HLE_RUN = {'memcpy', 'memset', 'memmove', 'strlen', 'strcmp', 'strncmp', 'strcpy', 'strncpy', 'memcmp', '__udivdi3',
           '__umoddi3', '__divdi3', '__moddi3', '__ashldi3', '__lshrdi3', '__ashrdi3', '_mcount',
           'div64_u64', 'div_u64', '__div64_32'}     # kernel math64 imports: exact t33_binoracle KERNEL_HLE models (#1291)
SILENT = re.compile(r'^(arch_local_irq_(save|restore|disable|enable)|_raw_spin_\w+|mutex_(un)?lock\w*|_cond_resched|__might_sleep|(add|sub)_preempt_count|preempt_schedule)$')   # kernel locking/irq helpers: no state the oracle compares
QUIET = re.compile(r'^(printk|_printk|isp_printf|pr_\w+|dev_\w+|__dynamic_\w+|__stack_chk_fail|dump_stack|__warn_printk|warn_slowpath\w*|___ratelimit)$')   # ___ratelimit: pr_*_ratelimited back end (t33_binoracle HLE: suppress), openimp #539
KERNEL_DATA = {'init_net', 'jiffies', 'jiffies_64', 'nr_cpu_ids', 'cpu_online_mask', 'kmalloc_caches'}   # kernel data imports: their address is passed, not called (PTRSYM, openimp #539)


def elf_syms(path):
    from elftools.elf.elffile import ELFFile
    f = open(path, 'rb'); e = ELFFile(f)
    return e, {s.name: s for s in e.get_section_by_name('.symtab').iter_symbols() if s.name}


def parse_proto(src, func, line):
    txt = open(src, errors='replace').read().split('\n')
    head = ' '.join(txt[max(0, line - 4):line + 6])
    m = re.search(r'([\w\s\*]+?)\b%s\s*\(([^)]*)\)\s*\{' % re.escape(func), head)
    if not m:
        return None
    ret = ' '.join(m.group(1).split()[-4:]); args = m.group(2).strip()
    if args in ('', 'void'):
        al = []
    else:
        al = [a.strip() for a in args.split(',')]
    return ret, al


_ARITY = {}


# Kernel API callees declared only in kernel headers (not in our unit): their real arity, so that stale argument
# registers are not compared (openimp #1632: vmalloc(size) was logged with 2 arguments, $a1 held loop leftovers).
KERNEL_ARITY = {'vmalloc': 1, 'vzalloc': 1, 'vfree': 1, 'kfree': 1, 'kzalloc': 2, 'kmalloc': 2, '__kmalloc': 2}


def callee_arity(src, name):
    """Number of arguments (max 4) of callee NAME from its prototype/definition in our unit, else 2.  Comparing more
    argument registers than the callee takes compares leftover register garbage (triage 2026-12-05:
    tisp_s_mdns_ratio(int) was recorded with 2 arguments, $a1 held a different stale pointer on each side)."""
    if src not in _ARITY:
        _ARITY[src] = open(src, errors='replace').read()
    m = re.search(r'(?m)^[A-Za-z_][\w \t\*]*?\b%s\s*\(([^()]*)\)\s*[;{]' % re.escape(name), _ARITY[src])
    if not m:
        return KERNEL_ARITY.get(name, 2)
    a = m.group(1).strip()
    if '...' in a:
        return 2
    return 0 if a in ('', 'void') else min(4, a.count(',') + 1)


def kind_ret(r):
    r = re.sub(r'\b(static|inline|__attribute__\(\(.*?\)\)|noinline|notrace)\b', '', r).strip()
    if r.endswith('void') and '*' not in r:
        return 'none'
    if re.search(r'\b(u8|uint8_t|unsigned char|bool|_Bool)\b', r) and '*' not in r:
        return 'u8'
    if re.search(r'\b(u16|uint16_t|unsigned short)\b', r) and '*' not in r:
        return 'u16'
    if re.search(r'\b(s16|int16_t|short)\b', r) and '*' not in r:
        return 's16'
    if re.search(r'\b(u64|s64|uint64_t|int64_t|long long|unsigned long long)\b', r) and '*' not in r:
        return 'v0v1'       # o32: a 64-bit result in $v0:$v1, both compared (openimp #1291)
    return 'v0'


def kind_arg(a):
    if '...' in a:
        return None
    if '*' in a or '[' in a:
        return 'pbuf:512'
    if re.search(r'\b(u64|s64|uint64_t|int64_t|long long)\b', a):
        return 'u64'
    if re.search(r'\b(u8|uint8_t|char)\b', a):
        return 'r:0:255'
    if re.search(r'\b(bool|_Bool)\b', a):
        return 'r:0:1'
    if re.search(r'\b(u16|uint16_t|unsigned short)\b', a):
        return 'r:0:65535'
    return 'u32'


def relocs(e, func):
    sec = e.get_section_by_name('.rel.text.' + func)
    st = e.get_section_by_name('.symtab')
    if sec is None and e.get_section_by_name('.text.' + func) is not None:
        return []           # -ffunction-sections leaf without relocations (pure arithmetic): nothing to trap (openimp #1291)
    if sec is None:         # one shared .text (T10/T20 firmware object): the relocations inside the function's own byte range
        fs = next((s for s in st.iter_symbols() if s.name == func and s['st_info']['type'] == 'STT_FUNC'), None)
        if fs is None or not isinstance(fs['st_shndx'], int):
            return None
        rs = e.get_section_by_name('.rel' + e.get_section(fs['st_shndx']).name)
        if rs is None:
            return None
        lo = fs['st_value']; hi = lo + fs['st_size']
        return [st.get_symbol(r['r_info_sym']) for r in rs.iter_relocations() if lo <= r['r_offset'] < hi]
    sy = _symlist(e)
    return [_sec_func(e, sy[r['r_info_sym']]) for r in sec.iter_relocations()]


def _sec_func(e, s):
    """a relocation against the section symbol .text.NAME (gas does that for a call to a static function, e.g. with
    -fkeep-static-functions) names the function NAME: return that STT_FUNC symbol, so its callees, statics and pairing
    are followed like a named call (b2 triage 2026-12-22: tisp_s_dpc_str_internal hid the whole callee chain)"""
    if s['st_info']['type'] != 'STT_SECTION' or not isinstance(s['st_shndx'], int):
        return s
    k = ('secfn', id(e))
    if k not in _RC:
        m = {}
        for c in _symlist(e):
            if c['st_info']['type'] == 'STT_FUNC' and isinstance(c['st_shndx'], int) and c['st_value'] == 0:
                m.setdefault(c['st_shndx'], c)
        _RC[k] = m
    sec = e.get_section(s['st_shndx'])
    f = _RC[k].get(s['st_shndx'])
    return f if f is not None and sec.name == '.text.' + f.name else s


def _soc_col(c):
    """an optional trailing soc=<s1,s2> column (openimp #539): (columns without it, set of SoCs or None)"""
    if c and c[-1].startswith('soc='):
        return c[:-1], set(c[-1][4:].split(','))
    return c, None


def _alias():
    """tools/ko_emu/specgen_alias.tsv: <our static/global name> TAB <vendor symbol> [soc=<s,..>]: the same state under
    another name; a soc= row applies to those SoCs only and wins over a plain row (SOC_ALIAS_DATA)"""
    out = {}
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_alias.tsv')
    if os.path.exists(p):
        for ln in open(p):
            c, socs = _soc_col(ln.split('#')[0].split())
            if len(c) == 2 and '+' in c[0]:      # OURS+OFF VENDOR: one of our tables holds several vendor objects (#539)
                b, _, o = c[0].partition('+')
                for sc in (socs or {None}):
                    SPLIT_AL.setdefault(sc, {}).setdefault(b, []).append((int(o, 0), c[1]))
            elif len(c) == 2 and socs is None:
                out[c[0]] = c[1]
            elif len(c) == 2:
                for sc in socs:
                    SOC_ALIAS_DATA.setdefault(sc, {})[c[0]] = c[1]
    return out


SOC_ALIAS_DATA = {}   # soc -> {our name: vendor name} from soc= rows of specgen_alias.tsv
SPLIT_AL = {}         # soc (None = all) -> {our table: [(byte offset, vendor object)]} from OURS+OFF rows
ALIAS = _alias()
import t3x_alias                     # T32/T33 renames -> vendor symbols, per SoC (openimp #1453)
SOC_ALIAS = t3x_alias.load()
CUR_SOC = [None]                     # the SoC of the unit being generated (driver/<soc>/ of --src), set by gen()


def _globals_tsv():
    """tools/ko_emu/specgen_globals.tsv: <our name> TAB ptr|size TAB <bytes>.  ptr: a pointer global whose pointee the
    function reads (the tuning bank pointer): GLOBAL .. 4 p:0:<bytes> (the pointer gets <bytes> random bytes, same on both
    sides).  bank VSYM:SIZE: our pointer global points to what the vendor keeps in its array VSYM (GBANK).  set: an ours-only guard word (no vendor symbol) set to <bytes> before every call (SETO).  size: a big table global compared/seeded with <bytes> instead of the 4096-byte cap."""
    out = {}
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_globals.tsv')
    if os.path.exists(p):
        for ln in open(p):
            c, socs = _soc_col(ln.split('#')[0].split())
            # optional 4th column fn=<f,g> (openimp #1591, user OK 2026-12-20): the entry applies to those functions only
            fns = None
            if len(c) == 4 and c[3].startswith('fn='):
                fns = set(c[3][3:].split(',')); c = c[:3]
            dst = out if socs is None else None
            for d in ([dst] if dst is not None else [SOC_GLOBALS.setdefault(sc, {}) for sc in socs]):
                if len(c) == 3 and c[1] in ('ptr', 'size', 'set'):
                    if fns is not None:
                        FNSCOPE[c[0]] = fns
                    d[c[0]] = (c[1], int(c[2], 0))
                elif len(c) == 3 and c[1] == 'bank':      # bank: our pointer == the vendor array VSYM[+OFF]:SIZE (GBANK)
                    v, _, n = c[2].partition(':'); d[c[0]] = ('bank', (v, int(n, 0)))
                elif len(c) == 3 and c[1] == 'vptr':      # vptr (keyed by the VENDOR table): VPTR VSYM 0=TSYM[+ADD][*N[/STEP]],..
                    d[c[0]] = ('vptr', c[2])
    return out


SOC_GLOBALS = {}   # soc -> entries of soc= rows (openimp #539): win over the plain rows for that SoC
FNSCOPE = {}   # global name -> functions its specgen_globals.tsv entry is limited to (fn= column)
GLOBALS = _globals_tsv()


def _ret_none():
    """tools/ko_emu/specgen_ret_none.txt: functions that are `void` in the vendor module (the disassembly leaves $v0 as it
    was: the return value is stale register content) while ours returns int 0: the return value is not compared"""
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_ret_none.txt')
    return {w for ln in open(p) for w in ln.split('#')[0].split()} if os.path.exists(p) else set()


RET_NONE = _ret_none()


def _ours_nop():
    """tools/ko_emu/specgen_ours_nop.txt: ours-only void diagnostic hooks (heap/proc watchers, no vendor function) that
    touch only their own state: a call of one is a silent NOP on our side (spec ONOP) instead of UNGEN (openimp #1291)"""
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_ours_nop.txt')
    return {w for ln in open(p) for w in ln.split('#')[0].split()} if os.path.exists(p) else set()


OURS_NOP = _ours_nop()


def _arg_override():
    """tools/ko_emu/specgen_args.tsv: <function> TAB <ARG kinds...>: the arguments the callers can actually pass (a channel
    number 0..2 the ioctl layer checked, ...); outside that range ours may add guards (openimp #1051)"""
    out = {}
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_args.tsv')
    if os.path.exists(p):
        for ln in open(p):
            c = ln.split('#')[0].split()
            if len(c) >= 2:
                out[c[0]] = c[1:]
    return out


ARGS = _arg_override()
RUN_DEPTH = int(os.environ.get('SPECGEN_RUN_DEPTH', 6))   # one-sided callees run natively up to this call depth ...
RUN_MAX = int(os.environ.get('SPECGEN_RUN_MAX', 64))       # ... and at most this many functions per side (openimp #1291;
# 3/24 until 2026-12-12: the vendor's inlined tisp_*_api_* chains reach tisp_simple_intp_* / tisp_bcsh_* at depth 4-5)
VSILENT = re.compile(r'^_*private_(mutex_(un)?lock\w*|spin_(un)?lock\w*|raw_spin_\w*|local_irq_\w*)$')   # vendor lock wrappers


def vname(n, ksym, osym):
    """the vendor symbol of our function N: the same name, private_N (kernel wrapper export), a gcc clone our lifter spelled with '_' (foo_isra_3 ->
    foo.isra.3, foo_part_0 -> foo.part.0), a regtrace_ copy of a vendor function our unit does not define under the
    vendor name, or a function line of specgen_alias.tsv (openimp #1291), or a mapped row of t3x_alias.tsv for the unit's SoC (#1453)"""
    if n in ksym:
        return n
    m = re.match(r'^(\w+?)_(isra|constprop|part|cold)_(\d+)$', n)
    if m and '%s.%s.%s' % m.groups() in ksym:
        return '%s.%s.%s' % m.groups()
    if n.startswith('regtrace_') and n[9:] in ksym and n[9:] not in osym:
        return n[9:]
    for w in ('private_' + n, '__private_' + n):   # the vendor calls the kernel's private_* export of what ours calls directly
        if w in ksym and ksym[w]['st_shndx'] == 'SHN_UNDEF':     # (a wrapper inside the vendor module runs instead: RUN-VENDOR)
            return w
    v = ALIAS.get(n) or SOC_ALIAS.get(CUR_SOC[0], {}).get(n)
    return v if v in ksym and ksym[v]['st_info']['type'] == 'STT_FUNC' else n


def local_statics(oe, func):
    """(name, size, section) of the file-static data symbols a function reaches through HI16/LO16 relocations against
    a data section symbol: gas turns a reference to a static into section + offset; the offset sits in the immediates
    of the HI16/LO16 instructions and, when GCC keeps one base register for several statics, in the load/store
    displacements that follow ("la $v0,.data" then "lw $v1,11064($v0)"): those are followed per register (openimp #1051)."""
    rs = oe.get_section_by_name('.rel.text.' + func)
    if rs is None:
        return []
    ts = oe.get_section(rs['sh_info']); data = ts.data(); syms = _symlist(oe)
    rel = {}; lohi = {}; pend = {}
    for r in rs.iter_relocations():
        rel.setdefault(r['r_offset'], []).append(r)
        # HI16/LO16 pairing in RELOCATION TABLE order (gas moves each HI16 right before its LO16): two statics of one
        # section loaded back to back (HI16 .bss, HI16 .bss, LO16, LO16) paired by instruction order took the second
        # high part for both (T21 tiziano_*_params_refresh read tparams+0x8c18, oracle triage 2026-12-05)
        if r['r_info_type'] == 5:
            pend.setdefault(r['r_info_sym'], []).append(r['r_offset'])
        elif r['r_info_type'] == 6 and pend.get(r['r_info_sym']):
            h = pend.pop(r['r_info_sym'])[-1]
            lohi[r['r_offset']] = struct.unpack_from('<I', data, h)[0] & 0xffff
    objs = [c for c in syms if c['st_info']['type'] == 'STT_OBJECT']
    out = []

    def add(sec, off):
        for c in objs:
            if c['st_shndx'] == sec and c['st_value'] <= off < c['st_value'] + max(1, c['st_size']):
                if (c.name, c['st_size'], sec) not in out:
                    out.append((c.name, c['st_size'], sec))
                return
    weak = {}; hi = {}; base = {}                       # symbol index -> HI16 imm; register -> (section, offset)
    for off in range(0, len(data) - 3, 4):
        w = struct.unpack_from('<I', data, off)[0]; op = w >> 26; rsr = (w >> 21) & 31; rt = (w >> 16) & 31; imm = w & 0xffff
        simm = imm - 0x10000 if imm & 0x8000 else imm
        done = False
        for r in rel.get(off, []):
            t = r['r_info_type']; s = syms[r['r_info_sym']]
            if s['st_info']['type'] != 'STT_SECTION':
                continue
            if t == 5:
                hi[r['r_info_sym']] = imm
            elif t == 6:
                o = (lohi.get(off, hi.get(r['r_info_sym'], 0)) << 16) + simm
                done = True
                if op == 0x09:               # addiu rt, rs, %lo: rt now holds section + o (a base register until a displaced use)
                    before = len(out); add(s['st_shndx'], o); weak[rt] = out[before:]
                    base[rt] = (s['st_shndx'], o)
                else:
                    add(s['st_shndx'], o)
        if done:
            continue
        if rsr in base and op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2b, 0x09):
            sec, o = base[rsr]
            for w_ in weak.pop(rsr, []):             # the address was a base for displaced accesses, not a symbol of its own
                if w_ in out and not any(x[0] == w_[0] for x in out[:0]):
                    out.remove(w_)
            add(sec, o + simm)
            if op == 0x09:
                base[rt] = (sec, o + simm)
            elif op in (0x20, 0x21, 0x23, 0x24, 0x25):
                base.pop(rt, None)
        elif op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x09, 0x0f) and rt in base:
            base.pop(rt, None)
    return out


def gen(a):
    ke, ksym = elf_syms(a.ko); oe, osym = elf_syms(a.obj)
    m = re.search(r'(?:^|/)driver/(t\d+)/', os.path.abspath(a.src)); CUR_SOC[0] = getattr(a, 'soc', '') or (m.group(1) if m else None)
    G = dict(GLOBALS); G.update(SOC_GLOBALS.get(CUR_SOC[0], {}))      # soc= rows win for this SoC (openimp #539)
    AL = dict(ALIAS); AL.update(SOC_ALIAS_DATA.get(CUR_SOC[0], {}))
    vf = vname(a.func, ksym, osym)
    if vf not in ksym or ksym[vf]['st_info']['type'] != 'STT_FUNC':
        print('NOVENDOR %s' % a.func); return 3
    if a.func not in osym:
        print('NOOURS %s' % a.func); return 3
    pr = parse_proto(a.src, a.func, a.line)
    if not pr:                       # the inventory line is stale after edits of the unit: find the definition
        for i, l in enumerate(open(a.src, errors='replace').read().split('\n')):
            if re.match(r'^[A-Za-z_][^;{}()=]*\b%s\s*\(' % re.escape(a.func), l):
                pr = parse_proto(a.src, a.func, i + 1)
                if pr:
                    break
    if not pr:
        print('NOPROTO %s' % a.func); return 3
    ret, args = pr
    rk = kind_ret(ret); ak = [kind_arg(x) for x in args]
    if a.func in RET_NONE:
        rk = 'none'
    if a.func in ARGS:
        ak = ARGS[a.func]
    if rk is None or None in ak or len(ak) > 8:
        print('UNSUPPORTED_ARGS %s (%s)' % (a.func, ' | '.join(args))); return 3
    rl = relocs(oe, a.func)
    if rl is None:
        print('NORELSEC %s' % a.func); return 3
    calls = []; glob = []; regwin = False
    imports = KERNEL_IMPORTS(ke)
    from t33_binoracle import KERNEL_HLE
    # ours: callees defined in our unit with no vendor counterpart (helpers the vendor inlined) run instead of being
    # trapped; their relocations count as the function's own (openimp #1291).  The closure stays small (RUN_MAX).
    # A vendor-named function of our unit that the vendor function never calls (not even inside its RUN-VENDOR closure:
    # the vendor inlined it) runs on ours too (force_o, second pass).
    force_o = set()
    for _pass in range(3):
        rl_all = list(rl); ostat = list(local_statics(oe, a.func)); run_o = []; todo = [s_ for s_ in rl]
        while todo:
            s_ = todo.pop(0); n = s_.name
            if not n or n == a.func or n in run_o or s_['st_info']['type'] != 'STT_FUNC' or not isinstance(s_['st_shndx'], int):
                continue
            if n in OURS_NOP and vname(n, ksym, osym) not in ksym:
                continue
            if n not in force_o and (vname(n, ksym, osym) in ksym or n in imports or n in HLE_RUN or QUIET.match(n) or SILENT.match(n) or n.startswith('system_isp_')):
                continue
            sub = relocs(oe, n)
            if sub is None or len(run_o) >= RUN_MAX:
                continue
            run_o.append(n); rl_all += sub; todo += sub; ostat += local_statics(oe, n)
        ourcalls = {s_.name for s_ in rl_all}
        our_v = {vname(n, ksym, osym) for n in ourcalls if n not in run_o}
        # vendor: module callees ours does not call (ours inlined them, or calls the kernel function behind a private_*
        # wrapper) run natively on the vendor side; their callees are checked the same way (depth RUN_DEPTH); lock
        # wrappers (the ours side inlines the lock, SILENT) and printk wrappers are NOPs (openimp #1291)
        vcalls = vendor_callees(ke, ksym[vf])
        nops = set(); vmiss = []; run_v = []; seen = set(); todo = [(c, 0) for c in sorted(vcalls)]
        while todo:
            c, dep = todo.pop(0)
            if c in seen or c == vf:
                continue
            seen.add(c)
            local = c in ksym and ksym[c]['st_shndx'] != 'SHN_UNDEF'
            if QUIET.match(c):
                if local and c not in KERNEL_HLE:
                    nops.add(c)
                continue
            if local and VSILENT.match(c):           # first: ours' mutex_lock pairs with private_mutex_lock but is SILENT
                nops.add(c); continue
            if c in our_v or c in HLE_RUN or SILENT.match(c):     # SILENT: what ours inlines (irq save/restore, __might_sleep)
                continue
            if local and ksym[c]['st_info']['type'] == 'STT_FUNC' and dep < RUN_DEPTH and len(run_v) < RUN_MAX:
                run_v.append(c); todo += [(x, dep + 1) for x in sorted(vendor_callees(ke, ksym[c]))]; continue
            vmiss.append(c)
        more = {n for n in ourcalls if n not in run_o and n not in force_o and n != a.func and n in osym
                and osym[n]['st_info']['type'] == 'STT_FUNC' and isinstance(osym[n]['st_shndx'], int)
                and vname(n, ksym, osym) in ksym and vname(n, ksym, osym) not in seen
                and not (QUIET.match(n) or SILENT.match(n) or n in HLE_RUN or n.startswith('system_isp_'))}
        if not more:
            break
        force_o |= more
    nops = sorted(nops)
    if vmiss:
        print('VENDOR_ONLY_CALLEE %s %s' % (a.func, ','.join(sorted(vmiss)))); return 4
    onop = []
    for s in rl_all:
        n = s.name
        if not n or n == a.func or n.startswith('.') or n in HLE_RUN or n in run_o:
            continue
        if n in OURS_NOP and vname(n, ksym, osym) not in ksym:
            if n not in onop:
                onop.append(n)
            continue
        t = s['st_info']['type']
        if (QUIET.match(n) and n in KERNEL_HLE) or SILENT.match(n):
            continue
        if n.startswith('system_isp_'):
            regwin = True; continue
        if n in KERNEL_DATA and s['st_shndx'] == 'SHN_UNDEF':
            continue                                  # an address, not a callee (PTRSYM below)
        if t == 'STT_FUNC' or (t == 'STT_NOTYPE' and s['st_shndx'] == 'SHN_UNDEF'):
            v = vname(n, ksym, osym); item = n if v == n else '%s|%s' % (v, n)
            if item in calls:
                continue
            if v not in ksym and v not in imports:
                print('CALLEE_NOT_IN_VENDOR %s %s' % (a.func, n)); return 3
            calls.append(item)
        elif t == 'STT_OBJECT':
            sec = oe.get_section(s['st_shndx']) if isinstance(s['st_shndx'], int) else None
            vn = AL.get(n, n)
            if '+' in vn and vn.split('+')[0] in ksym:
                glob.append((vn, n, min(s['st_size'], 4096))); continue
            if sec is not None and (sec['sh_flags'] & 1) and vn in ksym and s['st_size'] and ksym[vn]['st_size'] and (vn == n) == (ksym[vn]['st_size'] == s['st_size'] or vn != n) and not any(g_[1] == n for g_ in glob):
                glob.append((vn, n, min(s['st_size'], ksym[vn]['st_size'], 4096)))
    for n, sz, sec in ostat:
        sc = oe.get_section(sec)
        vn = AL.get(n, n)
        if '+' in vn and vn.split('+')[0] in ksym and sz and not any(g_[1] == n for g_ in glob):
            glob.append((vn, n, min(sz, 4096))); continue
        if (sc['sh_flags'] & 1) and vn in ksym and sz and ksym[vn]['st_size'] and not any(g_[1] == n for g_ in glob):
            glob.append((vn, n, min(sz, ksym[vn]['st_size'], 4096)))
    split = dict(SPLIT_AL.get(None, {})); split.update(SPLIT_AL.get(CUR_SOC[0], {}))
    for n in sorted({s_.name for s_ in rl_all} | {n for n, _sz, _sec in ostat}):
        for off, vn in split.get(n, ()):       # one of our tables = several vendor objects: one GLOBAL per piece
            if vn in ksym and ksym[vn]['st_size'] and not any(g_[0] == vn for g_ in glob):
                glob.append((vn, '%s+%#x' % (n, off), min(ksym[vn]['st_size'], 4096)))
        glob = [g_ for g_ in glob if not (g_[1] == n and split.get(n))]
    vrefs = set().union(vendor_objrefs(ke, ksym[vf]), *[vendor_objrefs(ke, ksym[c]) for c in run_v]); ourrefs = {s.name for s in rl_all} | {n for n, _sz, _sec in ostat}
    banks = sorted((n, G[n][1][0], G[n][1][1]) for n in ourrefs if n in G and G[n][0] == 'bank'
                   and G[n][1][0].partition('+')[0] in vrefs and G[n][1][0].partition('+')[0] in ksym)
    vptr = sorted((n, G[n][1]) for n in vrefs if n in G and G[n][0] == 'vptr' and n in ksym)
    glob = [g_ for g_ in glob if not any(g_[1] == b[0] or g_[0] == b[1] for b in banks)]
    seto = sorted({s.name for s in rl_all if s.name in G and G[s.name][0] == 'set'} |
                  {n for n, _sz, _sec in ostat if n in G and G[n][0] == 'set'})
    out = ['%s %s %s %s' % (vf, a.func, rk, ' '.join(ak))]
    for n in seto:
        out.append('SETO %s %d' % (n, G[n][1]))
    for n, v, sz in banks:
        vb, _, vo = v.partition('+')
        out.append('GBANK %s %s %d' % (v, n, min(sz, ksym[vb]['st_size'] - (int(vo, 0) if vo else 0))))
    for n, w in vptr:
        out.append('VPTR %s %s' % (n, ' '.join(w.split(','))))
    pdata = sorted({s_.name for s_ in rl_all if s_.name in KERNEL_DATA and s_['st_shndx'] == 'SHN_UNDEF'} & imports)
    if pdata:
        out.append('PTRSYM ' + ' '.join(pdata))      # kernel data imports whose address the code passes (init_net)
    if run_o:
        out.append('# RUN-OURS %s' % ' '.join(run_o))       # ours-only helpers that run inside the call (no vendor counterpart)
    if run_v:
        out.append('# RUN-VENDOR %s' % ' '.join(run_v))     # vendor callees that run natively (ours inlined them)
    if regwin:
        out.append('REGWIN')
    if nops:
        out.append('NOP ' + ' '.join(nops))
    if onop:
        out.append('ONOP ' + ' '.join(onop))
    if calls:
        out.append('CALLS ' + ' '.join(('%s:0' % c) if QUIET.match(c.split('|')[-1]) else ('%s:%d' % (c, callee_arity(a.src, c.split('|')[-1]))) for c in calls))
        # gcc -fipa-ra keeps values in $v1 across calls into functions of the same unit (system_reg_write_ae,
        # openimp #1222): let 32-bit stubs leave $v1 alone when a callee is defined in our object
        if any(c.split('|')[-1] in osym and osym[c.split('|')[-1]]['st_shndx'] != 'SHN_UNDEF' for c in calls):
            out.append('KEEPV1')
    for vn, n, sz in glob:
        g = G.get(n)
        if g and n in FNSCOPE and a.func not in FNSCOPE[n]:
            g = None
        if g and g[0] in ('ptr', 'bank') and sz == 4:    # a bank pointer whose vendor side reads the pointer too
            out.append('GLOBAL %s %s 4 p:0:%d' % (vn, n, g[1] if g[0] == 'ptr' else g[1][1])); continue
        if g and g[0] == 'size' and vn in ksym and n in osym:
            sz = min(g[1], ksym[vn]['st_size'], osym[n]['st_size'])
        vn = vendor_dup_alias(ke, ksym[vf], vn) or vn
        out.append('GLOBAL %s %s %d' % (vn, n, sz))
    open(a.out, 'w').write('\n'.join(out) + '\n'); return 0


def vendor_dup_alias(ke, fs, name):
    """A vendor local data name that exists more than once (static _ev in two units of tx-isp-t21.ko, openimp
    #1222): return 'UNIQUE+0xOFF' for the instance the vendor function addresses through section-relative
    HI16/LO16 pairs, None when the name is unique or no instance is addressed."""
    import struct
    syms = [x for x in _symlist(ke) if x.name]
    inst = [x for x in syms if x.name == name and x['st_info']['type'] == 'STT_OBJECT']
    if len(inst) < 2:
        return None
    sh = ke.get_section(fs['st_shndx']); rs = ke.get_section_by_name('.rel' + sh.name); code = sh.data()
    if rs is None:
        return None
    lo, hi = fs['st_value'], fs['st_value'] + fs['st_size']; last_hi = {}; targets = set()
    for ro, rt, sy in _rels_in(ke, rs, lo, hi):
        if rt not in (5, 6):
            continue
        if sy['st_info']['type'] != 'STT_SECTION':
            continue
        imm = struct.unpack_from('<I', code, ro)[0] & 0xffff
        if rt == 5:
            last_hi[sy['st_shndx']] = imm
        elif sy['st_shndx'] in last_hi:
            targets.add((sy['st_shndx'], ((last_hi[sy['st_shndx']] << 16) + (imm - 0x10000 if imm & 0x8000 else imm)) & 0xffffffff))
    hit = [x for x in inst if any(sec == x['st_shndx'] and x['st_value'] <= t < x['st_value'] + max(x['st_size'], 1) for sec, t in targets)]
    if len(hit) != 1:
        return None
    x = hit[0]; names = {}
    for y in syms:
        names[y.name] = names.get(y.name, 0) + 1
    base = [y for y in syms if names[y.name] == 1 and y['st_shndx'] == x['st_shndx'] and y['st_info']['type'] == 'STT_OBJECT'
            and y['st_value'] <= x['st_value']]
    if not base:
        return None
    b = max(base, key=lambda y: y['st_value'])
    return '%s+0x%x' % (b.name, x['st_value'] - b['st_value'])


_RC = {}


def _symlist(e):
    """all symbols of E's .symtab, parsed once per object (get_symbol re-parses on every call)"""
    k = ('syms', id(e))
    if k not in _RC:
        _RC[k] = list(e.get_section_by_name('.symtab').iter_symbols())
    return _RC[k]


def _rels_in(e, rs, lo, hi):
    """(r_offset, r_info_type, symbol) of relocation section RS with lo <= offset < hi; the section is parsed once
    and kept sorted (the vendor module has one big .rel.text; it was re-read for every function, openimp #1291)"""
    import bisect
    k = ('rel', id(e), rs.name)
    if k not in _RC:
        sy = _symlist(e)
        rows = sorted(((r['r_offset'], r['r_info_type'], r['r_info_sym']) for r in rs.iter_relocations()), key=lambda x: x[0])
        _RC[k] = ([x[0] for x in rows], [(o, t, sy[i]) for o, t, i in rows])
    offs, rows = _RC[k]
    return rows[bisect.bisect_left(offs, lo):bisect.bisect_left(offs, hi)]


def vendor_callees(ke, fs):
    """names the vendor function calls (R_MIPS_26 relocations of its .text range)"""
    sh = ke.get_section(fs['st_shndx']); rs = ke.get_section_by_name('.rel' + sh.name)
    st = ke.get_section_by_name('.symtab'); lo = fs['st_value']; hi = lo + fs['st_size']; out = set()
    if rs is None:
        return out
    for _o, t, s in _rels_in(ke, rs, lo, hi):
        if t in (4, 5, 6):
            if s.name and not s.name.startswith('$') and (s['st_info']['type'] == 'STT_FUNC' or s['st_shndx'] == 'SHN_UNDEF' and s['st_info']['type'] == 'STT_NOTYPE'):
                out.add(s.name)
    return out


def vendor_objrefs(ke, fs):
    """names of the data objects the vendor function references (HI16/LO16 relocations against named symbols)"""
    sh = ke.get_section(fs['st_shndx']); rs = ke.get_section_by_name('.rel' + sh.name)
    st = ke.get_section_by_name('.symtab'); lo = fs['st_value']; hi = lo + fs['st_size']; out = set()
    if rs is None:
        return out
    for _o, t, s in _rels_in(ke, rs, lo, hi):
        if t in (5, 6):
            if s.name and s['st_info']['type'] == 'STT_OBJECT':
                out.add(s.name)
    return out


def KERNEL_IMPORTS(ke):
    from elftools.elf.elffile import ELFFile
    return {x.name for x in _symlist(ke) if x['st_shndx'] == 'SHN_UNDEF'}


MUT = [  # (regex, replacement) one token flips; applied to code outside strings/comments
    (r'(?<![=!<>&|+\-*/%^])==(?!=)', '!='), (r'!=(?!=)', '=='), (r'(?<![<-])<=(?!=)', '>'), (r'(?<![>-])>=(?!=)', '<'),
    (r'(?<![<>-])<(?![<>=])', '>='), (r'(?<![<>-])>(?![<>=])', '<='), (r'&&', '||'), (r'\|\|', '&&'),
    (r'(?<=[\w\)] )&(?![&=])', '|'), (r'(?<=[\w\)] )\|(?![|=])', '&'),
    (r'(?<=\w )\+ (?=\w)', '- '), (r'(?<=\w )- (?=\w)', '+ '),
    # literal: an integer suffix (0xffffffffU, 1U, 2UL) stays outside the match, so the mutant keeps it (a01 2026-12-24:
    # the old (?![\w.]) rejected every suffixed literal -> t23 tiziano_dmsc_init had no literal site at all)
    (r'(?<![\w.])(0x[0-9a-fA-F]+|[1-9]\d*)(?=[uUlL]*(?![\w.]))', None)
]


def lit_mutant(old):
    """value + 1; an all-ones 32-bit literal goes to value - 1 (+1 would widen 0xffffffffU to a 64-bit constant)"""
    v = int(old, 0); v = v - 1 if v == 0xffffffff else v + 1
    return hex(v) if old[:2] in ('0x', '0X') else str(v)   # hex stays hex: an unsuffixed decimal > INT_MAX is a long long


def sites(line):
    # same-length mask (openimp #2192): the offsets are applied to the ORIGINAL line, so string contents become blanks
    code = re.sub(r'"(\\.|[^"\\])*"', lambda m: '"' + ' ' * (len(m.group(0)) - 2) + '"', line)
    code = code.split('//')[0]
    if code.strip().startswith(('*', '/*', '#')) or re.search(r'\bBUILD_BUG_ON\b|\b_?[Ss]tatic_assert\b|^\s*case\b', code):
        return []      # layout asserts and case labels: a mutant there only fails to build (T21 run 2026-11-30)
    out = []
    for i, (rx, rep) in enumerate(MUT):
        for m in re.finditer(rx, code):
            out.append((m.start(), m.end(), i, rep))
    return out


def def_range(lines, func, hint=0):
    """(first, last) 0-based line indices of the DEFINITION of FUNC (header line .. closing brace), the one nearest to
    the 1-based HINT; None when there is none.  A prototype ('NAME(..);') never counts (openimp #1291: a stale inventory
    line made the old search take the prototype, and the mutants landed in whatever function followed it)."""
    # the name may start the line (return type on the line above, GNU style): openimp #1844, the shared tx_isp_math.h
    rx = re.compile(r'^(?:[A-Za-z_][^;{}()=]*)?\b%s\s*\(' % re.escape(func)); found = []
    for i, l in enumerate(lines):
        if not rx.match(l):
            continue
        tail = ' '.join(lines[i:i + 12]); k = tail.index('(', rx.match(l).end() - 1); depth = 0
        for q in range(k, len(tail)):
            depth += {'(': 1, ')': -1}.get(tail[q], 0)
            if depth == 0:
                break
        rest = re.sub(r'__attribute__\s*\(\(.*?\)\)|__asm__\s*\(".*?"\)|\b(__\w+|notrace|noinline)\b', '', tail[q + 1:]).lstrip()
        if rest.startswith('{'):
            found.append(i)
    if not found:
        return None
    first = min(found, key=lambda x: abs(x + 1 - hint)) if hint else found[0]
    depth = 0; seen = False
    for j in range(first, len(lines)):
        code = re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'|//.*', '', lines[j])
        depth += code.count('{') - code.count('}'); seen = seen or '{' in code
        if seen and depth <= 0:
            return first, j
    return None


def mutate(a):
    lines = open(a.src, errors='replace').read().split('\n')
    rg = def_range(lines, a.func, a.line)
    if rg is None:
        print('NODEF'); return 3
    a.line, a.lines = rg[0] + 1, rg[1] - rg[0] + 1      # the real definition, not the (maybe stale) inventory line
    cand = []
    skip = set(); i = 0                     # every line of a multi-line BUILD_BUG_ON / static_assert (#1291: the second
    while i < len(lines):                   # line 'offsetof(..) != 0x64);' was mutated and broke the build)
        if re.search(r'\bBUILD_BUG_ON\w*\b|\b_?[Ss]tatic_assert\b', lines[i]):
            depth = 0; j = i
            while j < len(lines):
                depth += lines[j].count('(') - lines[j].count(')'); skip.add(j)
                if depth <= 0 and ';' in lines[j]:
                    break
                j += 1
            i = j
        i += 1
    # guard (openimp #1405, 2026-12-12): a site inside a comment ('/* OEM li v0,1 */', an issue number) is no code
    # change and was booked as an alive mutant; mask /* */ and // regions (block comments may span lines)
    incom = False
    for ln in range(a.line - 1, min(len(lines), a.line - 1 + a.lines)):
        mask = []; t = lines[ln]; k = 0; instr = False
        while k < len(t):
            if incom:
                mask.append(True)
                if t.startswith('*/', k):
                    mask.append(True); k += 2; incom = False; continue
                k += 1; continue
            if t[k] == '"' and (k == 0 or t[k - 1] != '\\'):
                instr = not instr
            if not instr and t.startswith('/*', k):
                incom = True; mask += [True, True]; k += 2; continue
            if not instr and t.startswith('//', k):
                mask += [True] * (len(t) - k); break
            mask.append(False); k += 1
        if ln in skip:
            continue
        for st, en, i, rep in sites(lines[ln]):
            if lines[ln][:st].count('"') % 2 or any(mask[st:en]):
                continue
            cand.append((ln, st, en, i, rep))
    # skip the first brace-less header lines: prototypes carry no mutable code but may hold constants
    cand = [c for c in cand if c[0] > a.line - 1 or '(' not in lines[c[0]][:c[1]]]
    if not cand:
        print('NOSITE'); return 3
    k = a.k
    if k >= len(cand):
        print('NOSITE'); return 3
    step = max(1, len(cand) // (a.n if a.n else 4)); ln, st, en, i, rep = cand[(k * step) % len(cand)]   # distinct sites for k < n (was k*step+k: k 0 and 1 hit one site)
    old = lines[ln][st:en]
    if rep is None:
        rep = lit_mutant(old)
    new = lines[ln][:st] + rep + lines[ln][en:]
    lines[ln] = new
    open(a.out, 'w').write('\n'.join(lines))
    print('%d: %s -> %s' % (ln + 1, old.strip(), rep.strip())); return 0


def main():
    ap = argparse.ArgumentParser(); sp = ap.add_subparsers(dest='cmd', required=True)
    g = sp.add_parser('gen'); g.add_argument('--ko', required=True); g.add_argument('--obj', required=True)
    g.add_argument('--src', required=True); g.add_argument('--func', required=True); g.add_argument('--line', type=int, required=True)
    g.add_argument('--out', required=True); g.add_argument('--soc', default='', help='SoC of the unit (t3x_alias rows); default: driver/<soc>/ of --src')
    m = sp.add_parser('mutate'); m.add_argument('--src', required=True); m.add_argument('--func', required=True)
    m.add_argument('--line', type=int, required=True); m.add_argument('--lines', type=int, required=True)
    m.add_argument('--k', type=int, required=True); m.add_argument('--n', type=int, default=4); m.add_argument('--out', required=True)
    a = ap.parse_args()
    return gen(a) if a.cmd == 'gen' else mutate(a)


if __name__ == '__main__':
    sys.exit(main())
