#!/usr/bin/env python3
"""check_lifted_hilo_1407.py [--mutate] [driver]   (Lu-Fi/openimp #1407)
Source guard: the machine lift of the T40/T41 units left MIPS HI/LO and sign/unaligned steps (div, divu, mflo, mfhi,
mult, madd, msub, mtlo, mthi, seh, seb, negu, lwl, lwr) and tail calls (jr.hb, openimp #1418) as `/* asm: ... */` comments, so quotients, remainders,
products, sign extensions and unaligned loads were never computed.  Fixed sites use the tx_isp_lift_div.h macros from
the vendor instruction sequence.  A function may keep such comments only if it is listed in
tests/lifted_hilo_1407_allow.txt ("<soc> <function> <max sites> <reason>": dead code awaiting removal, or a live
function still pending with its own issue); any other function, more sites than listed or a stale entry (fewer sites) fails.
--mutate: an asm div comment put back into tx_isp_vic_start / tisp_bcsh_interp_by_ct must fail the check, and so must a stale allow entry."""
import os, re, sys
mut = '--mutate' in sys.argv; args = [a for a in sys.argv[1:] if a != '--mutate']
d = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
allow_p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lifted_hilo_1407_allow.txt')
OPS = r'(?:divu?|mflo|mfhi|multu?|maddu?|msubu?|mtlo|mthi|seh|seb|negu|lwl|lwr|beql|bnel|beqzl|bnezl|blezl|bgtzl|bltzl|bgezl|jr\.hb|jr(?=\s+(?!ra\b)\w))'
PAT = re.compile(r'/\* asm:\s*[0-9a-f]+:\s*[0-9a-f]+\s+' + OPS + r'\b')
FDEF = re.compile(r'^[A-Za-z_][\w \t\*]*?\b(\w+)\s*\(')

def strip(l):
    l = re.sub(r'"(\\.|[^"\\])*"', '""', l); l = re.sub(r"'(\\.|[^'\\])*'", "''", l)
    return re.sub(r'/\*.*?\*/', '', re.sub(r'//.*', '', l))

def scan(text):
    cnt = {}; depth = 0; cur = None; pend = None
    for line in text.split('\n'):
        s = strip(line)
        if depth == 0:
            m = FDEF.match(line)
            if m and not s.rstrip().endswith(';'): pend = m.group(1)
            if '{' in s and pend: cur = pend; pend = None
        if depth > 0 and PAT.search(line): cnt[cur] = cnt.get(cur, 0) + 1
        depth += s.count('{') - s.count('}')
        if depth == 0 and '}' in s: cur = None
    return cnt

allow = {}
for l in open(allow_p):
    if l.strip() and not l.startswith('#'):
        soc, fn, n = l.split()[:3]; allow[(soc, fn)] = int(n)

def check(soc, text, quiet=False):
    bad = []; cnt = scan(text)
    for fn, n in sorted(cnt.items(), key=lambda x: str(x[0])):
        if n > allow.get((soc, fn), 0): bad.append('%s %s: %d asm HI/LO comment(s), allowed %d' % (soc, fn, n, allow.get((soc, fn), 0)))
    for (s, fn), n in sorted(allow.items()):  # #1407: stale entries hide nothing, keep the list exact
        if s == soc and cnt.get(fn, 0) < n: bad.append('%s %s: stale allow entry %d, now %d (tighten the allow-list)' % (soc, fn, n, cnt.get(fn, 0)))
    if not quiet:
        for b in bad: print('FAIL', b)
    return not bad

ok = True; texts = {}
UNIT = {'t40': 'tx_isp_t40_recovered', 't41': 'tx_isp_t41_recovered', 't23': 'tx_isp_t23_core'}
for soc in ('t40', 't41', 't23'):
    p = os.path.join(d, soc, UNIT[soc] + '.c'); texts[soc] = open(p).read()
    ok &= check(soc, texts[soc])
# the fixed sites keep their macros
# vic_mdma_irq_function0/1/2 are readable C since #1657: the 0x4824 divu/mfhi is the ring modulo, the 0x48e8 tail call
# the completion (both also pinned and oracle-checked by check_t40_mdma_irq_1657.sh)
# tx_isp_unlocked_ioctl is readable C since #539: the dual-buffer mode jump (was a jr through HI/LO garbage) is the
# switch on core + 0x2ec in tx_isp_ioctl_dualsensor_set_buf (oracle-checked by t40_unlocked_ioctl_539_oracle)
need = {'t40': ['*ring_index = (*ring_index + 1) % 5;',   # 0x1fcc (tx_isp_vic_start MIPI branch) left with the lift (#1699)
                'static int32_t tx_isp_ioctl_dualsensor_set_buf(uintptr_t dev, uint32_t arg)',
                '    switch (*(uint32_t *)(core + 0x2ec)) {',
                'private_complete((uintptr_t)vic + 672);',
                'int32_t sa[9], sb[9], sc[9], st[3], so[9];'],
        't23': [],  # the g_ctrl tail with the fixed site was removed (#539)
        't41': ['int64_t tisp_bcsh_interp_by_ct(uint32_t vinum, uint32_t unused1, uint32_t ct_arg, uint32_t unused3, uint32_t force)',
                'tisp_bcsh_interp_by_ct(channel, x, ct, ct2, 0);', 'return tisp_awb_set_lum_th_freq(channel); /* #1418'],}  # tisp_wdr_get_lum_s: readable C since #1407 (tx_isp_t41_wdr_fusion.h)
for soc, keys in need.items():
    for k in keys:
        if k not in texts[soc]: print('FAIL %s: fixed site missing: %s' % (soc, k)); ok = False
if mut:
    for soc, fn in (('t40', 'tx_isp_vic_start'), ('t41', 'tisp_bcsh_interp_by_ct')):
        t = texts[soc]; i = t.index('\n{', re.search(r'\nint64_t %s\([^;\n]*\)\n' % fn, t).start()) + 3
        m = t[:i] + '    /* asm: 1f3c:\t0043001a \tdiv\tzero,v0,v1 */\n' + t[i:]
        if check(soc, m, quiet=True): print('FAIL mutate: asm div in %s not detected' % fn); ok = False
    allow[('t40', 'tx_isp_vic_start')] = 1  # stale entry must fail
    if check('t40', texts['t40'], quiet=True): print('FAIL mutate: stale allow entry not detected'); ok = False
    del allow[('t40', 'tx_isp_vic_start')]
print('lifted_hilo_1407_check: %s' % ('ok' if ok else 'FAIL')); sys.exit(0 if ok else 1)
