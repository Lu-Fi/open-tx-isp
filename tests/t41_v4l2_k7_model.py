#!/usr/bin/env python3
"""t41_v4l2_k7_model.py <tx_isp_t41_v4l2_sensor.o built for a 7.x kernel> [--mutate]   (openimp #1820, #1604)

Model proof for the 7.x-only T41 V4L2 sensor bridge entry tx_isp_t41_v4l2_sensor_get() (t41_v4l2_sensor_get_locked is
inlined into it).  There is no vendor counterpart (the stock 4.4 driver has no V4L2 bridge), so the compiled object
runs in Unicorn (tools/ko_emu) against the behaviour written down here from the source:
  - every call takes t41_v4l2_sensor_lock first and drops it last, exactly once (#1604);
  - no adapter / no name / empty name: NULL, nothing else is called;
  - an active sensor is returned as it is, no module request, no lookup;
  - else request_module("%s", name), device_for_each_child(&adapter->dev, &lookup, t41_v4l2_lookup_client) with
    lookup = { name, NULL, NULL }; no subdev found: NULL, nothing allocated, the active pointer stays NULL;
  - subdev found but a mandatory control missing: one kzalloc, the name copied, the eight controls looked up in the
    source order, an error line, the state freed again, NULL, the active pointer stays NULL.
NOT modelled: the attach path after the control check (lane parsing, tx_isp_subdev_init, first sensor update) - it
needs a live V4L2 subdev; a mutant there survives and is counted as "outside the model".
--mutate: single-instruction mutants (tools/ko_emu/mutate_insn.py sites) at every instruction the model executes; a
mutant dies when the calls, any call argument, the freed state bytes or the result differ from the unmutated object
(which itself must match the model).  At most a fifth may survive (mutate_insn.py rule), survivors are printed; sites
the model does not reach are counted and reported, not proven.
Exit 0 = model holds (and K > 0 with --mutate), 1 = difference, 2 = SKIP (no unicorn / pyelftools)."""
import os, struct, sys
try:
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
    from ko_emu import KoEmu, STACK_TOP
    from mutate_insn import sites
    from unicorn import UC_HOOK_CODE
    from elftools.elf.relocation import RelocationSection
    from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_SP
except Exception as ex:
    print("t41_v4l2_k7_model: SKIP (%s)" % ex); sys.exit(2)

FN = 'tx_isp_t41_v4l2_sensor_get'
LOCAL_CALLEES = ('t41_v4l2_sensor_free',)    # module functions the modelled paths call (not inlined)
CIDS = [0x00980911, 0x009e0903, 0x009e0902, 0x009e0901, 0x00980914, 0x00980915, 0x009f0901, 0x009f0902]
#       EXPOSURE    ANALOGUE_GAIN HBLANK    VBLANK      HFLIP       VFLIP       LINK_FREQ   PIXEL_RATE
T = []; X = []; ST = {}     # T: layout-independent calls (the model); X: every argument / stored byte (mutant detection)


def a(e, i): return e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[i])
def cstr(e, p, n=64): return e.read(p, n).split(b'\0')[0].decode('latin1')
def w32(e, p): return struct.unpack('<I', e.read(p, 4))[0]
def lk(e, p): return 'LOCK' if p == e.symaddr['t41_v4l2_sensor_lock'] else '%#x' % p


def h_lock(e): T.append(('lock', lk(e, a(e, 0)))); X.append(('lock', a(e, 1), a(e, 2))); return 0
def h_unlock(e): T.append(('unlock', lk(e, a(e, 0)))); return 0
def h_reqmod(e): T.append(('request_module', cstr(e, a(e, 1)), a(e, 2) == ST['name'])); X.append(('rm', a(e, 0))); return 0


def h_foreach(e):
    lu = a(e, 1)
    T.append(('for_each_child', 0 <= a(e, 0) - ST['adap'] < 0x400, a(e, 2) == e.symaddr['t41_v4l2_lookup_client'],
              w32(e, lu) == ST['name'], w32(e, lu + 4), w32(e, lu + 8)))
    X.append(('fe', a(e, 0) - ST['adap'], lu & 3))
    if ST['hit']:
        e.write(lu + 4, struct.pack('<II', ST['client'], ST['vsd']))
    return 0


def h_kmalloc(e):
    n = a(e, 2); ST['s'] = e.alloc(n, b'\0' * n); ST['n'] = n; T.append(('kzalloc', n >= 828)); X.append(('kz', a(e, 1), n)); return ST['s']


def h_kfree(e):
    T.append(('kfree', a(e, 0) == ST.get('s')))
    if ST.get('s'): X.append(('kf', e.read(ST['s'], ST['n'])))
    return 0


def h_strscpy(e):
    d, s, n = a(e, 0), a(e, 1), a(e, 2); b = e.read(s, n).split(b'\0')[0][:n - 1]
    e.write(d, b + b'\0'); T.append(('strscpy', ST['s'] <= d < ST['s'] + 0x1000, s == ST['name'])); X.append(('sc', d - ST['s'], n)); return len(b)


def h_strncmp(e):
    x, y = e.read(a(e, 0), a(e, 2)).split(b'\0')[0], e.read(a(e, 1), a(e, 2)).split(b'\0')[0]
    X.append(('sn', x, y, a(e, 2)))
    return (x > y) - (x < y)


def h_kstrto(e):
    X.append(('ks', cstr(e, a(e, 0)), a(e, 1), a(e, 2) - ST.get('s', 0)))
    try:
        v = int(cstr(e, a(e, 0)), a(e, 1))
    except ValueError:
        return -22
    e.write(a(e, 2), struct.pack('<I', v & 0xffffffff)); return 0


def h_find(e):
    T.append(('ctrl_find', a(e, 1))); X.append(('cf', a(e, 0)))
    return e.alloc(0x100, b'\0' * 0x100) if a(e, 1) in ST['found'] else 0


def h_deverr(e):
    T.append(('dev_err',)); X.append(('de', a(e, 0) - ST['client'], cstr(e, a(e, 1), 96), a(e, 2))); return 0
def named(n): return lambda e: (T.append((n,)), 0)[1]


HLE = {'mutex_lock': h_lock, 'mutex_unlock': h_unlock, '__request_module': h_reqmod, 'device_for_each_child': h_foreach,
       '__kmalloc_cache_noprof': h_kmalloc, 'kfree': h_kfree, 'sized_strscpy': h_strscpy, 'strncmp': h_strncmp,
       'kstrtouint': h_kstrto, 'v4l2_ctrl_find': h_find, '_dev_err': h_deverr, '_printk': named('printk'),
       'module_put': named('module_put'), 'tx_isp_sinfo_sensor_unbind': named('sinfo_unbind')}
L, U = ('lock', 'LOCK'), ('unlock', 'LOCK')
RM, FE = ('request_module', '%s', True), ('for_each_child', True, True, True, 0, 0)
# case: (name, adapter?, sensor name or None, active word, lookup hit) -> (v0 kind, calls, active after)
CASES = [
    ('no adapter', 0, 'gc5603', 0, 0, ('null', [L, U], 0)),
    ('no name', 1, None, 0, 0, ('null', [L, U], 0)),
    ('empty name', 1, '', 0, 0, ('null', [L, U], 0)),
    ('active sensor', 1, 'gc5603', 0x61234560, 0, ('active', [L, U], 0x61234560)),
    ('active, no adapter', 0, 'gc5603', 0x61234560, 0, ('null', [L, U], 0x61234560)),
    ('lookup miss', 1, 'sc5336', 0, 0, ('null', [L, RM, FE, U], 0)),
    ('controls missing', 1, 'gc5603', 0, 1,
     ('null', [L, RM, FE, ('kzalloc', True), ('strscpy', True, True)] + [('ctrl_find', c) for c in CIDS] +
      [('dev_err',), ('kfree', True), U], 0)),
    ('controls missing, no gc name', 1, 'sc5336', 0, 1,
     ('null', [L, RM, FE, ('kzalloc', True), ('strscpy', True, True)] + [('ctrl_find', c) for c in CIDS] +
      [('dev_err',), ('kfree', True), U], 0)),
    # #1820: only the first control is missing: its test is the one that refuses (the all-missing cases cannot tell a
    # mutated first test from the following ones)
    ('first control missing', 1, 'gc5603', 0, 1,
     ('null', [L, RM, FE, ('kzalloc', True), ('strscpy', True, True)] + [('ctrl_find', c) for c in CIDS] +
      [('dev_err',), ('kfree', True), U], 0), CIDS[1:]),
]


def run(e):
    out = []; fine = []
    a0 = e.symaddr[FN]; sz = [x for x in e.elf.get_section_by_name('.symtab').iter_symbols() if x.name == FN][0]['st_size']
    tx = [(b, b + e.elf.get_section(i)['sh_size']) for i, b in e.secbase.items() if e.elf.get_section(i)['sh_flags'] & 4]   # SHF_EXECINSTR
    syms = {x.name: x for x in e.elf.get_section_by_name('.symtab').iter_symbols()}
    callee = [(e.symaddr[n], e.symaddr[n] + syms[n]['st_size']) for n in LOCAL_CALLEES]    # real calls of the function
    lo, hi = min(b for b, _ in tx), max(x for _, x in tx)
    for name, adap, sn, active, hit, *_ in CASES:
        found = set(_[1]) if len(_) > 1 else set()
        e.heap_reset(); del T[:]; del X[:]; ST.clear()
        ST['adap'] = e.alloc(0x800, b'\0' * 0x800); ST['client'] = e.alloc(0x800, b'\0' * 0x800)
        ST['vsd'] = e.alloc(0x800, b'\0' * 0x800); ST['hit'] = hit; ST['found'] = found
        ST['name'] = e.alloc(32, (sn or '').encode() + b'\0' * 8)
        act = e.symaddr['t41_v4l2_active_sensor']; e.write(act, struct.pack('<I', active))
        ran = set(); uc0 = e.uc; hk = uc0.hook_add(UC_HOOK_CODE, lambda uc, ad, sz_, ud: ran.add(ad), None, lo, hi)
        r = e.call(FN, ST['adap'] if adap else 0, ST['name'] if sn is not None else 0); uc0.hook_del(hk)    # e.uc may be a new one after a fetch fault
        # #1820: the stack is balanced at the return and no instruction outside the function ran (a branch that falls
        # through into the next section of the object must not look like an equal result)
        outside = sorted(x for x in ran if any(b <= x < t for b, t in tx) and not a0 <= x < a0 + sz and not any(b <= x < t for b, t in callee))
        spok = e.get_reg(UC_MIPS_REG_SP) == STACK_TOP - 0x1000
        kind = 'stop:%s' % r.stop if r.stop else ('null' if r.v0 == 0 else 'active' if r.v0 == active else '%#x' % r.v0)
        out.append((kind, list(T), w32(e, act))); fine.append((r.v0, list(X), spok, tuple(outside)))
    return out, fine


# alive mutants proven equivalent to the original: {'+offset': 'reason with disassembly'}; empty on purpose
EQUIVALENT = {}

def main():
    obj = [x for x in sys.argv[1:] if not x.startswith('--')]
    if len(obj) != 1:
        print(__doc__, file=sys.stderr); return 1
    e = KoEmu(obj[0], hle=HLE, fresh_after_fetch=True)    # #2377: a fetch fault must not crash the next run
    if FN not in e.symaddr:
        print("t41_v4l2_k7_model: FAIL (%s not in the object)" % FN); return 1
    want = [c[5] for c in CASES]; base = run(e); got = base[0]; bad = 0
    for c, f in zip(CASES, base[1]):
        if not f[2] or f[3]:
            bad += 1; print("t41_v4l2_k7_model: DIFF %s: stack balanced %s, instructions outside the function %r" % (c[0], f[2], f[3]))
    for c, g, w in zip(CASES, got, want):
        if tuple(g) != tuple(w):
            bad += 1; print("t41_v4l2_k7_model: DIFF %s\n  model  %r\n  object %r" % (c[0], w, g))
    if bad:
        print("t41_v4l2_k7_model: FAIL (%d of %d cases)" % (bad, len(CASES))); return 1
    print("t41_v4l2_k7_model: model ok (%s, %d cases: lock first / unlock last, early returns, active sensor, lookup miss, "
          "missing controls)" % (FN, len(CASES)))
    if '--mutate' in sys.argv:
        # mutants only at instructions the model executes (a code hook over the function during one more run); a site
        # the model never reaches (attach path) is counted separately and proves nothing
        seen = set(); a0 = e.symaddr[FN]; allm = sites(e, FN); hi = max(x for x, _ in allm) + 4 if allm else a0
        hk = e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, a0, hi); run(e); e.uc.hook_del(hk)
        # not a logic mutant: "+1" on the HI16 / LO16 half of an imported function's address (the call still lands in the
        # same stub of the emulator) - those sites are counted, not run
        imp = set()
        for sec in e.elf.iter_sections():
            if isinstance(sec, RelocationSection) and sec['sh_info'] in e.secbase:
                st = e.elf.get_section(sec['sh_link'])
                imp.update(e.secbase[sec['sh_info']] + r['r_offset'] for r in sec.iter_relocations()
                           if st.get_symbol(r['r_info_sym'])['st_shndx'] == 'SHN_UNDEF')
        cov = [m for m in allm if m[0] in seen and m[0] not in imp]; killed = 0; alive = []; crashed = []
        nimp = len([m for m in allm if m[0] in seen and m[0] in imp])
        for ad, new in cov:
            pid = os.fork()
            if pid == 0:
                try:
                    e.write(ad, struct.pack('<I', new)); e.uc.ctl_remove_cache(ad, ad + 4); rc = 1 if run(e) != base else 0
                except BaseException:
                    rc = 2
                os._exit(rc)
            st = os.waitpid(pid, 0)[1]; nm = '+%x' % (ad - a0)
            if os.WIFEXITED(st) and os.WEXITSTATUS(st) == 1: killed += 1
            elif os.WIFEXITED(st) and os.WEXITSTATUS(st) == 0: alive.append(nm)
            else: crashed.append(nm)
        print("t41_v4l2_k7_model: %d mutation sites, %d on the modelled paths, %d import-address halves left out, %d not "
              "reached (attach path, not proven)" % (len(allm), len(cov), nimp, len(allm) - len(cov) - nimp))
        print("t41_v4l2_k7_model: alive: %s; emulator crash: %s" % (' '.join(alive) or '-', ' '.join(crashed) or '-'))
        # every surviving mutant must make the target fail unless it is in EQUIVALENT (offset -> reason, proven by
        # disassembly). The list is empty: +170 +2a0 +534 survived once and are NOT proven equivalent.
        unlisted = [m for m in alive if m not in EQUIVALENT]
        if killed <= 0 or unlisted:
            print("t41_v4l2_k7_model: FAIL (%d of %d modelled-path mutants killed; alive and not listed as equivalent: %s)"
                  % (killed, killed + len(alive), ' '.join(unlisted) or '-')); return 1
        print("t41_v4l2_k7_model: %d of %d instruction mutants on the modelled paths killed" % (killed, killed + len(alive)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
