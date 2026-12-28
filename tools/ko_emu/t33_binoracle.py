#!/usr/bin/env python3
"""t33_binoracle.py OEM.ko OUR.o SPEC [--n 2000] [--seed 1] [--only NAME]

Generic binary oracle for single functions of the vendor tx-isp-t33.ko (openimp #99): the vendor function and our
C (driver/t32/tx_isp_t33_*.h, wrapped with the vendor's calling convention and built for mipsel into OUR.o by
tests/t33_binoracle/run.sh) run in Unicorn (tools/ko_emu/ko_emu.py) on the same inputs; compared are the return
value, every pointer argument's buffer after the call and the listed globals (vendor symbol / our symbol).
Calls to undefined symbols (kernel imports) use the ko_emu HLE helpers; any other import stops the run and counts
as a failure, so a function that needs more of the kernel says so instead of passing by accident.

SPEC: one function per line (from the block's .conf, FUNCS=):
    VENDOR OURS RET ARG ...
  RET:  v0 | u8 | u16 | s16 | v0v1 | none          (compared part of $v0 / $v0:$v1)
  ARG:  u32                     random word, edge values first (0, 1, 2^31-1, 2^31, 2^32-1, ...)
        r:LO:HI                 uniform integer in [LO, HI] (signed range allowed), edges LO / HI / 0
        sq:MAX                  n * n + n + d (d = -1, 0, 1) up to MAX: the rounding edges of square roots
        u64 | u64:BITS          64-bit value in an even register pair (o32), up to BITS bits
        buf:N                   pointer to N random bytes, compared after the call
        st:N:OFF=V1,V2:OFF=V..  like buf:N, but the LE u32 at each byte OFF is one of the listed values (struct flags,
                                sizes, modes; V may be hex), so the interesting branches are taken
        out:N                   pointer to N zero bytes, compared after the call
        bv:N                    a struct of N random bytes passed BY VALUE on the vendor side (o32: its words fill the next
                                argument registers, then the stack slots) and by pointer on ours (our C takes `T *`; the
                                vendor's `T v` callee spills $a0..$a3 and reads the copy, e.g. tisp_ae_s_at_list; #539)
        fn:NAME                 a code address (the same on both sides) that runs the CALLS entry NAME: callbacks the
                                function under test stores or calls through a pointer (e.g. a reg_init)
        kn:N:MAX                pointer to N ascending LE u32 in [0, MAX] (repeats allowed), compared
        kn16:N:MAX              the same with LE u16 entries (calibration curves of u16 tables)
        s32s:N:LO:HI            pointer to N LE s32 in [LO, HI], compared
        s16s:N:LO:HI            the same with LE s16 entries (filter taps)
        info:VSYM:SIZE          a block state of SIZE bytes (random words: full, below 2^8, below 2^12 or edge values):
                                the vendor gets channel 0 and the block's address in its global pointer array VSYM[0]
                                (e.g. mdnsInfo), ours gets the block's address; the block is compared after the call.
        info:VSYM:SIZE:W<M,..   the same with block word W (hex index) below M (e.g. table indices the vendor
                                takes from 8-bit IQ fields and does not mask)
        info:VSYM:SIZE:W@N,..   block word W (hex index) points at N random bytes (same address on both sides,
                                compared after the call): the section / parameter pointers a block state holds
  CALLS NAME[|ALT][:NARGS][@ARG:LEN]..[=RET] ...  (line; NAME|ALT: the vendor traps NAME, ours ALT, recorded as NAME:
                                a wrapper one side inlines; LEN may be aN = argument register N; =alloc: a fresh zeroed heap block of $a0 bytes, compared after the call) functions the code under test calls (vendor: a function of the module or a kernel
                                import; ours: an `extern` declaration in the wrapper with the SAME name): neither side runs
                                them, every call is recorded as (name, first NARGS of $a0..$a3; default 4) and returns RET (default 0; R1,R2,.. cycles through the values, by case number and call index, identical on both sides; =~R1,R2,.. holds one value per case, =^R1,R2,.. one per case and first argument (a register): polls that time out; =+R1,R2,.. R1 for the first call of NAME in a case, then R2,.. cycling: failures only after a first success); @ARG:LEN (repeatable) records the LEN bytes argument ARG points to instead of the pointer value (@ARG:LEN:sOFF,..: the LE u32 at each byte OFF is a string pointer, recorded as the string: descriptors that name a subdevice; @ARG:LEN:wOFF,..: only the LE u32 at these byte offsets: blocks partly uninitialised in the vendor code); the call
                                sequences are compared like the buffers.  Use it for callees that are ported elsewhere
                                or need hardware (register access, rcfg trigger, printk).
        nest:N:OFF=[SPEC]:OFF=V1,V2..   pointer chains (OFF=V..: word values as in st): N random bytes whose LE u32 at each OFF points at the block SPEC
                                describes (buf / out / st / nest again, in brackets); every block of the chain is
                                compared after the call (functions that dereference a pointer stored in an argument);
                                a value may also be &R (this block + R), ^R (parent + R), %R (grandparent + R) or
                                *O+R (the child block at OFF O + R): list heads and two-entry lists
  CALLS ... !ARG:LEN[:OFF=V1,V2..]   (after the NAME item, repeatable) the callee FILLS the LEN bytes ARG points to with
                                deterministic pseudo-random bytes (the LE u32 at each OFF one of the values), the same
                                on both sides: copy_from_user style callees whose result the code under test reads
  REGWIN                        (line) the ISP register window: system_isp_read/write_8/16/32 (vendor module functions / our
                                undefined imports) act on one byte bank with deterministic random initial content per (case,
                                offset); every access is recorded like a CALLS entry (R4 off / W4 off val) and compared
  GBANK VSYM OSYM SIZE          (line) the vendor's table VSYM (array of SIZE bytes) is what our pointer OSYM points to
                                (vendor tparams array vs our tparams_day bank pointer): same random content per case,
                                compared after the call like a GLOBAL
  SETO OSYM VALUE               (line) an ours-only global word (no vendor counterpart, e.g. a 'bin loaded' guard)
                                set to VALUE before every call of ours
  NOP NAME ...                  (line) vendor module functions (spin lock wrappers around a block state) that return 0
                                without running or being recorded; ours does not call them (an undefined import of ours with
                                the same name, e.g. isp_printf, returns 0 unrecorded too)
  MAP ADDR SIZE [OFF=V1,V2..]..  (line) map SIZE zero bytes at the fixed address ADDR on both sides (KSEG1 reads of a buffer
                                address: unicorn translates KSEG0/1, so 0x1000 serves 0xa0001000); the LE u32 at each OFF one of the values per case;
                                compared after the call.  A window of at most 16 bytes may lie inside the module image
                                (the image is loaded at 0x10000000, where KSEG1 addresses of the SoC's CPM words land:
                                0xb00000c4 reads image + 0xc4, different bytes on the two sides): its bytes then replace
                                the image bytes on both sides (openimp #539, T21 private_reset_tx_isp_module)
  SCRATCH ADDR SIZE             (line) map SIZE zero bytes at ADDR like MAP, but NOT compared: the ours-only work area
                                inside a state struct that a MAP window describes (e.g. a register word list)
  FN NAME ...                   (line) extra fn: callback names (CALLS entries) without an fn: argument: their code addresses
                                0x70000f00 + 0x10 * i (i = index in the sorted list of all fn names) may be used as
                                word values in st / nest blocks (callbacks a function loads from a struct)
  GP ADDR                       (line) $gp = ADDR on both sides (kernel current_thread_info(): flags +8, preempt_count +20 on MIPS);
                                map the thread_info with a MAP window at ADDR so it is compared after the call
  KEEPV1                        (line) CALLS stubs keep $v1 (ours may hold a value in $v1 across a call into the unit: -fipa-ra)
  POLL ADDR N1,N2..              (line) a status word inside a MAP window: the first N reads of a case (N one of the values)
                                see 0, later ones 1 (FIFO-empty / done polls that a callee would change on hardware)
  PTRSYM VSYM[|OSYM][:SIZE] ... (line) module symbols whose ADDRESS the code stores (fops, callbacks): in the compared
                                buffers, globals, call arguments and the return value ($v0/$v1) the address (with SIZE: any
                                address inside the object, e.g. a table entry) becomes a token (+ offset), the same on both
                                sides; an undefined symbol (a kernel data import such as init_net) uses its stub slot
                                address; .SECTION+OFF names an unnamed static (also in GLOBAL) (openimp #539).  A GLOBAL /
                                pointer-argument word the call left at its start value is never a token (that value is
                                the same on both sides but may fall into one side's object only: openimp #2269)
  VPTR VSYM OFF=TSYM[+ADD][*N[/STEP]] ..  (line) a vendor-only pointer table (no counterpart on ours, e.g. IspAeExp, whose
                                words point into ae_exp_th): before every vendor call the LE u32 at byte OFF of VSYM holds the
                                vendor address of TSYM + ADD; *N fills N words from OFF on, each STEP (default 4) bytes further
                                into TSYM.  Not compared (the vendor code reads through it into globals that are compared)
  GBANK VSYM[+OFF] OSYM SIZE [BOFF=V1,V2..]..  as GBANK above; +OFF: the bank sits OFF bytes into the vendor array (T31
                                tparams + 0x111c0 holds the active bank that our tparams_active points to); BOFF=V..: the LE
                                u32 at byte BOFF of the bank is one of the values per case (counts the stock loops over)
  VEC VENDOR V1 V2 ...          (line) fixed values for the scalar arguments of VENDOR (pointer arguments
                                generated as usual), run before the random cases
  STATE VSYM OSYM SIZE [w:BASE:STRIDE:N:O1,O2..].. [at:NAME,..]
                                (line) a module object that keeps its content across the cases (a queue the cases fill
                                and drain): never initialised by the oracle, compared after every call (PTRSYM tokens on
                                every compared word, no start-value rule: both sides start from the same state).  w:..
                                (several allowed) compares only the LE u32 at BASE + i * STRIDE + Oj (i < N), e.g. the
                                link words of list nodes whose other words hold the random event data; without w: the
                                whole object.  at:NAME,..: every recorded call of these CALLS entries also records a
                                digest of the compared words as they are at the call (a node state between two list
                                operations, e.g. the POISON words while a handler runs; openimp #2376)
  More than four argument words go to the stack (o32).
  GLOBAL VSYM[+OFF] OSYM[+OFF] SIZE [w:OFF:V1,V2,..] [p:OFF:N] [c:OFF]
                                (line) a module global of SIZE bytes: same random content before every call
                                on both sides, compared after.  Optional w:OFF:V1,V2,.. (several allowed): the LE
                                u32 at byte OFF is one of V1,V2,.. (random choice) instead of random, so mode
                                words / flags take their meaningful values.  p:OFF:N (several allowed): the LE u32 at
                                byte OFF is a pointer to N random bytes (allocated per case, same address on both
                                sides, compared after the call like the pointer arguments): for info structs that
                                point at parameter blocks.  c:OFF (several allowed): ours clears the u32 at OFF to 0 while
                                the vendor leaves its start value (a pointer that stays behind after its free): equal
                                only then, any other result of either side is a mismatch (openimp #2127)
                                q:OFF:N[:z][:bB=V1,V2..][:@O2=N2]..  (several allowed): like p:, z = zero bytes instead
                                of random (large list pages); bB=..: byte B of the block one of the values (flags);
                                @O2=N2[/B=V1,V2..]: the LE u32 at byte O2 of the block points to N2 random bytes (nested, compared; /B=..: byte B of the nested block one of the values; /pOFF=R1,R2..: the LE u32 at byte OFF of the nested block points R bytes into that block, one of the values: self pointers such as blc_para's channel pointers; /xOFF=HEX1,HEX2..: the bytes of the nested block from OFF on are one of the hex rows, fields that only make sense together such as a mode and its matrix);
                                @O2=N2f: the same from one randbytes call (fast, for large blocks such as a register window)
Exit 0 = all cases equal, 1 = mismatch (first 5 printed), 2 = setup error.
Nothing of the vendor module is stored here; point it at your own copy.
"""
import argparse, hashlib, os, random, re, struct, sys
from unicorn import UC_HOOK_CODE
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu  # noqa: E402

M32 = 0xffffffff


def _r(e, n):
    from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_SP
    if n >= 4:      # o32: argument words 5.. are on the caller's stack at sp + 16 (UC_MIPS_REG_A0 + 4 would be $t0)
        return struct.unpack('<I', bytes(e.read(e.get_reg(UC_MIPS_REG_SP) + 4 * n, 4)))[0]
    return e.get_reg(UC_MIPS_REG_A0 + n)


def _q(e, n):
    return _r(e, n) | _r(e, n + 1) << 32


def _udiv(n, d):
    q = n // d if d else 0
    return (q & M32, (q >> 32) & M32)


def _div64_32(e, p, d):
    n = struct.unpack('<Q', bytes(e.read(p, 8)))[0]
    q, rm = (n // d, n % d) if d else (0, 0)     # d == 0 like _udiv: both sides see the same value
    e.write(p, struct.pack('<Q', q)); return rm


def _rb(a):
    # initial content of ISP register byte a: deterministic per (case, address), identical on both sides
    x = (a * 0x9E3779B1 ^ caseno[0] * 0x85EBCA6B) & M32
    x ^= x >> 15; x = x * 0x2C1B3C6D & M32; x ^= x >> 13
    return x & 0xff


def regwin_handlers():
    """REGWIN: system_isp_read_N(off) / system_isp_write_N(off, val) over one byte bank; every access is logged
    (kind, size, offset[, value]) in call order, so the access sequence and all written values are compared."""
    h = {}
    for n in (1, 2, 4):
        def rd(e, n=n):
            a = _r(e, 0); b = regwin['b']
            v = sum((b.setdefault(a + k, _rb(a + k)) << (8 * k)) for k in range(n))
            calllog.append(('R%d' % n, a)); return v
        def wr(e, n=n):
            a = _r(e, 0); v = _r(e, 1); b = regwin['b']
            for k in range(n):
                b[a + k] = (v >> (8 * k)) & 0xff
            calllog.append(('W%d' % n, a, v & ((1 << (8 * n)) - 1))); return 0
        h['system_isp_read_%d' % (8 * n)] = rd; h['system_isp_write_%d' % (8 * n)] = wr
    return h


# kernel 64-bit division helpers the vendor module imports (linux/math64.h), besides ko_emu's libgcc set
KERNEL_HLE = {
    'div64_u64': lambda e: _udiv(_q(e, 0), _q(e, 2)),
    'div_u64': lambda e: _udiv(_q(e, 0), _r(e, 2)),
    # do_div() back end (arch/mips/include/asm/div64.h): u64 *n /= base in place, returns the remainder (openimp #1291)
    '__div64_32': lambda e: _div64_32(e, _r(e, 0), _r(e, 1)),
    # an error message only (e.g. isp_rdns_itp_update_ks with a zero range): no state, returns 0; list printk in
    # CALLS to compare it as a call instead
    'printk': lambda e: (0, 0),
    # scratch buffers of a function under test (do_mirror_flip's line buffer, openimp #727): a fresh heap block per
    # call, freed as a no-op (the heap is reset per case)
    'vmalloc': lambda e: (e.alloc(max(_r(e, 0), 4)), 0),
    '__kmalloc': lambda e: (e.alloc(max(_r(e, 0), 4)), 0),
    'vfree': lambda e: (0, 0),
    # copy_to_user / copy_from_user back end (MIPS __copy_user: $a0 dst, $a1 src, $a2 n; returns the bytes NOT copied in $a2): a
    # plain copy that succeeds; __might_sleep (inlined into copy_to_user) is silent (openimp #1051)
    '__copy_user': lambda e: (e.write(_r(e, 0), e.read(_r(e, 1), _r(e, 2))), e.set_reg(_UC_A2, 0), 0)[2],
    '__might_sleep': lambda e: (0, 0),
    # irq / spin lock helpers of a UP kernel (the vendor module inlines them): silent, flags return 0 (openimp #1051)
    'arch_local_irq_save': lambda e: (0, 0), 'arch_local_irq_restore': lambda e: (0, 0),
    'arch_local_irq_disable': lambda e: (0, 0), 'arch_local_irq_enable': lambda e: (0, 0),
    '_raw_spin_lock_irqsave': lambda e: (0, 0), '_raw_spin_unlock_irqrestore': lambda e: (0, 0),
    '_raw_spin_lock': lambda e: (0, 0), '_raw_spin_unlock': lambda e: (0, 0),
    '_raw_spin_lock_irq': lambda e: (0, 0), '_raw_spin_unlock_irq': lambda e: (0, 0),
    'kfree': lambda e: (0, 0),
    # printk_ratelimit() / pr_*_ratelimited back end: "suppress" (0), so no message is printed and no state the oracle
    # compares changes (ours-only rate-limited warnings, specgen QUIET; openimp #539)
    '___ratelimit': lambda e: (0, 0),
    # sleeping locks of a UP test run (specgen SILENT on ours; the vendor's private_mutex_* wrappers are NOPs): silent,
    # mutex_lock_interruptible / _killable succeed (openimp #1291)
    'mutex_lock': lambda e: (0, 0), 'mutex_unlock': lambda e: (0, 0), 'mutex_lock_nested': lambda e: (0, 0),
    'mutex_lock_interruptible': lambda e: (0, 0), 'mutex_lock_killable': lambda e: (0, 0), '_cond_resched': lambda e: (0, 0),
    # CONFIG_PREEMPT 3.10 (T21): the inlined spin_lock_irqsave / spin_unlock of ours calls these (openimp #539, tr-t21d-1222)
    'add_preempt_count': lambda e: (0, 0), 'sub_preempt_count': lambda e: (0, 0), 'preempt_schedule': lambda e: (0, 0),
}
from unicorn.mips_const import UC_MIPS_REG_A2 as _UC_A2  # noqa: E402
EDGE32 = [0, 1, 2, 3, 0x7fffffff, 0x80000000, 0xffffffff, 0xfffffffe, 0x100, 0x1000, 0x10000]


calls = {}   # CALLS: name -> (return values, nargs, derefs)
gbvals = {}  # GBANK index -> [(byte offset, [values])]
gbank = []  # GBANK: (vendor array symbol, our pointer symbol, size): the vendor's table == what our pointer points to
seto = {}   # SETO: ours-only state words set before every call of ours (name -> u32)
onops = set()  # ONOP: ours-only diagnostic hooks (specgen_ours_nop.txt) that return 0 unrecorded on our side
nops = set()  # NOP: module functions (spin lock wrappers) that return 0 unrecorded on the vendor side
caseno = [0]
calllog = []
allocd = []   # =alloc blocks of the current call, compared after it (#1173)
states = []   # STATE: (vendor symbol, our symbol, size, [compared byte offsets] or None, {CALLS names}) (#2376)
ptrsyms = []  # PTRSYM: (vendor symbol, our symbol) whose addresses the code stores (fops, callbacks)
vptrs = []    # VPTR: (vendor table symbol, byte offset, target symbol, addend) set before every vendor call
keepv1 = {'on': False}
polls = {'l': [], 'cur': [], 'cnt': {}}   # POLL: status words that read 0 for the first N reads of a case, then 1
kmaps = {'l': [], 'cur': [], 's': []}   # MAP: fixed address windows (KSEG1 views of buffer addresses), words chosen per case
regwin = {'on': False, 'b': {}}   # REGWIN: byte-addressed ISP register bank shared by system_isp_read/write_8/16/32


def _len(t):
    """a CALLS byte count: a number, or aN = the value of argument register N (capped at 0x1000): one callee
    (copy_to_user / copy_from_user) called with different sizes"""
    return ('a', int(t[1:])) if t[:1] == 'a' else int(t, 0)


def _lenof(e, ln):
    return min(_r(e, ln[1]), 0x1000) if isinstance(ln, tuple) else ln


def _deref(d):
    """CALLS @ARG:LEN[:sOFF,..]: (arg, len, string-pointer offsets)"""
    q = d.split(':')
    if len(q) > 2 and q[2][:1] == 'w':
        return (int(q[0], 0), _len(q[1]), [], [int(o, 0) for o in q[2][1:].split(',')])
    return (int(q[0], 0), _len(q[1]), [int(o, 0) for o in q[2][1:].split(',')] if len(q) > 2 and q[2][:1] == 's' else [])


def _derefrec(e, p, x):
    """the LEN bytes at p; with sOFF the LE u32 at each OFF is a string pointer, recorded as its string"""
    _, ln, so = x[:3]; ln = _lenof(e, ln)
    b = bytes(e.read(p, ln))
    if len(x) > 3:                  # wOFF,..: only these LE u32 (the rest is uninitialised in the vendor code)
        return ' '.join(b[o:o + 4].hex() for o in x[3])
    if not so:
        return b.hex()
    out = []
    for o in range(0, ln, 4):
        w = b[o:o + 4]
        if o in so:
            sp = struct.unpack('<I', w)[0]; s = bytes(e.read(sp, 64)) if sp else b''
            out.append(repr(s.split(b'\0', 1)[0]))
        else:
            out.append(w.hex())
    return ' '.join(out)


def parse(path):
    fns, gl, vec = [], [], {}
    calls.clear(); nops.clear(); onops.clear(); seto.clear(); del gbank[:]; gbvals.clear(); del vptrs[:]; del ptrsyms[:]; del states[:]
    for ln in open(path):
        t = ln.split('#', 1)[0].split()
        if not t:
            continue
        if t[0] == 'GLOBAL':
            gl.append((t[1], t[2], int(t[3], 0), [(w.split(':')[0], int(w.split(':')[1], 0), w.split(':', 2)[2]) if w.startswith('q:') else
                                                  ('c', int(w.split(':')[1], 0), [0]) if w.startswith('c:') else
                                                  (w.split(':')[0], int(w.split(':')[1], 0), [int(x, 0) for x in w.split(':')[2].split(',')]) for w in t[4:]]))
        elif t[0] == 'CALLS':
            for x in t[1:]:
                x, *fills = x.split('!')
                n, _, rv = x.partition('=')
                n, *deref = n.split('@')
                n, _, na = n.partition(':')
                hold = rv[:1] if rv[:1] in ('~', '^', '+') else ''; rv = rv.lstrip('~^+')
                fl = []
                for f in fills:
                    q = f.split(':')
                    fl.append((int(q[0], 0), _len(q[1]), [(int(o.split('=')[0], 0), [int(v, 0) for v in o.split('=')[1].split(',')]) for o in q[2:]]))
                calls[n] = (['alloc'] if rv == 'alloc' else [int(v, 0) for v in rv.split(',')] if rv else [0], int(na) if na else 4, [_deref(d) for d in deref], fl, hold)
        elif t[0] == 'REGWIN':
            regwin['on'] = True
        elif t[0] == 'PTRSYM':
            for x in t[1:]:     # VSYM[|OSYM][:SIZE]: SIZE > 1: every address inside the object becomes token + offset
                x, _, sz = x.partition(':'); v, _, o = x.partition('|')
                ptrsyms.append((v, o or v, int(sz, 0) if sz else 1))
        elif t[0] == 'STATE':       # STATE VSYM OSYM SIZE [w:BASE:STRIDE:N:O1,..].. [at:NAME,..] (openimp #2376)
            offs, at = set(), set()
            for x in t[4:]:
                if x.startswith('at:'):
                    at.update(x[3:].split(','))
                elif x.startswith('w:'):
                    _, b0, sd, nn, oo = x.split(':')
                    offs.update(int(b0, 0) + i * int(sd, 0) + int(o, 0) for i in range(int(nn, 0)) for o in oo.split(','))
                else:
                    raise SystemExit('t33_binoracle: STATE item %s' % x)
            if any(o & 3 or o + 4 > int(t[3], 0) for o in offs):
                raise SystemExit('t33_binoracle: STATE %s word offset outside %s bytes' % (t[1], t[3]))
            states.append((t[1], t[2], int(t[3], 0), sorted(offs) if offs else None, at))
        elif t[0] == 'VPTR':
            vptrs.extend(parse_vptr(t[1:]))
        elif t[0] == 'KEEPV1':
            keepv1['on'] = True
        elif t[0] == 'GP':
            kmaps['gp'] = int(t[1], 0)
        elif t[0] == 'FN':
            kmaps.setdefault('fn', set()).update(t[1:])
        elif t[0] == 'POLL':
            polls['l'].append((int(t[1], 0), [int(v, 0) for v in t[2].split(',')]))
        elif t[0] == 'MAP':
            kmaps['l'].append((int(t[1], 0), int(t[2], 0), [(int(x.split('=')[0], 0), [int(v, 0) for v in x.split('=')[1].split(',')]) for x in t[3:]]))
        elif t[0] == 'SCRATCH':     # SCRATCH ADDR SIZE: mapped zero bytes, NOT compared (ours-only work area of a state)
            kmaps['s'].append((int(t[1], 0), int(t[2], 0), []))
        elif t[0] == 'NOP':
            nops.update(t[1:])
        elif t[0] == 'ONOP':
            onops.update(t[1:])
        elif t[0] == 'GBANK':       # GBANK VSYM OSYM SIZE: vendor array VSYM (SIZE bytes) holds what our pointer OSYM points to
            gbank.append((t[1], t[2], int(t[3], 0)))
            # OFF=V1,V2.. (openimp #1788): the LE u32 at byte OFF of the bank is one of the values per case (loop counts
            # the stock trusts, e.g. the T31 AE zone counts: random words ran its zone loops off the module image)
            gbvals[len(gbank) - 1] = [(int(x.split('=')[0], 0), [int(v, 0) for v in x.split('=')[1].split(',')]) for x in t[4:]]
        elif t[0] == 'SETO':        # SETO OSYM VALUE: an ours-only global (e.g. tuning_bin_loaded) holds VALUE before every call
            seto[t[1]] = int(t[2], 0)
        elif t[0] == 'VEC':
            vec.setdefault(t[1], []).append([int(x, 0) for x in t[2:]])
        else:
            fns.append((t[0], t[1], t[2], t[3:]))
    return fns, gl, vec


def byval_words(b):
    """o32 struct by value: the LE words of the struct, padded to a whole word"""
    b = bytes(b) + bytes(-len(b) % 4)
    return [struct.unpack_from('<I', b, o)[0] for o in range(0, len(b), 4)]


def gbank_addr(e, vs):
    """GBANK VSYM[+OFF]: the vendor address of the bank"""
    b, _, o = vs.partition('+')
    return e.symaddr[b] + (int(o, 0) if o else 0)


def parse_vptr(toks):
    """VPTR VSYM OFF=TSYM[+ADD][*N[/STEP]] ..: [(VSYM, OFF, TSYM, ADD)], one row per pointer word"""
    out = []
    for x in toks[1:]:
        off, _, tgt = x.partition('=')
        tgt, _, rep_ = tgt.partition('*'); n, _, step = rep_.partition('/')
        ts, _, add = tgt.partition('+')
        for k in range(int(n, 0) if n else 1):
            out.append((toks[0], int(off, 0) + 4 * k, ts, (int(add, 0) if add else 0) + k * (int(step, 0) if step else 4)))
    return out


def sym_or_stub(e, name):
    """the address of a module symbol, of the stub slot of an undefined import (kernel data such as init_net), or of a
    section-relative object .SECTION+OFF (an unnamed vendor static, e.g. T21 ispmem = .bss+0x2010; openimp #539)"""
    if name in e.symaddr:
        return e.symaddr[name]
    if name in e.stubs:
        return e.stubs[name]
    sec, _, off = name.partition('+')
    for i, n in e.secname.items():
        if n == sec and i in e.secbase:
            return e.secbase[i] + (int(off, 0) if off else 0)
    raise KeyError(name)


def ptr_tokens(e, vendor):
    """PTRSYM: [(lo, size, token)] of one side"""
    return [(sym_or_stub(e, p[0 if vendor else 1]) & M32, p[2], 0xc0de0000 + (i << 12)) for i, p in enumerate(ptrsyms)]


def tok_of(rng, w):
    for lo, n, tk in rng:
        if lo <= w < lo + n: return tk + (w - lo)
    return w


def state_view(e, vendor, s):
    """STATE: the compared words of one side's object (PTRSYM tokens on every word), as bytes"""
    b = e.read(e.addr(s[0] if vendor else s[1]), s[2])
    ws = struct.unpack('<%dI' % (s[2] // 4), bytes(b[:s[2] & ~3]))
    if s[3] is not None:
        ws = [ws[o >> 2] for o in s[3]]
    if ptrsyms:
        rng = ptr_tokens(e, vendor)
        ws = [tok_of(rng, w) for w in ws]
    return struct.pack('<%dI' % len(ws), *ws)


def mapped_ranges(emu):
    """[(lo, hi)] of the memory the emulator has mapped (module image, stubs, stack, heap)"""
    return sorted((lo, hi + 1) for lo, hi, _ in emu.uc.mem_regions())


def one_sided(v, a_ranges, b_ranges):
    """v is an address mapped on exactly one side (openimp #1562 rule, user OK 2026-12-19): a random pointer there
    faults on one side only (the module images differ in size), which is a harness artefact, not a deviation"""
    inside = lambda rs: any(lo <= v < hi for lo, hi in rs)
    return inside(a_ranges) != inside(b_ranges)


class Gen:
    pool = []     # --harvest: immediates of the vendor function (+-1) as extra argument / buffer word values
    ranges = None  # (vendor ranges, ours ranges): random u32 arguments never point into memory only one side maps

    def __init__(s, rnd):
        s.r = rnd

    def value(s, a, case):
        v = s.value0(a, case)
        if a == 'u32' and s.ranges and isinstance(v, int):
            for _ in range(64):         # resample (edge values and non-addresses stay as they are)
                if not one_sided(v & M32, *s.ranges):
                    break
                v = s.r.getrandbits(32) if s.r.random() < .5 else s.r.getrandbits(s.r.randint(1, 31))
        return v

    def value0(s, a, case):
        r = s.r
        if a == 'u32' and s.pool and case >= len(EDGE32) and r.random() < .5:
            return r.choice(s.pool)
        if a.startswith('r:') and s.pool and r.random() < .4:
            lo, hi = (int(x, 0) for x in a[2:].split(':'))
            c = [x for x in s.pool if lo <= x <= hi or lo <= x - (1 << 32) <= hi]
            if c:
                x = r.choice(c); return x if lo <= x <= hi else x - (1 << 32)
        if a.startswith('one:'):             # one:V1,V2,..: each value once in order, then a random choice (ioctl commands)
            v = [int(x, 0) for x in a[4:].split(',')]
            return v[case] if case < len(v) else r.choice(v)
        if a == 'u32':
            return EDGE32[case] if case < len(EDGE32) else (r.getrandbits(32) if r.random() < .5 else r.getrandbits(r.randint(1, 31)))
        if a.startswith('r:'):
            lo, hi = (int(x, 0) for x in a[2:].split(':'))
            ed = [lo, hi, 0, 1, -1, lo + 1, hi - 1]
            ed = [x for x in ed if lo <= x <= hi]
            return ed[case] if case < len(ed) else r.randint(lo, hi)
        if a.startswith('sq:'):
            n = r.randint(0, int(int(a[3:], 0) ** .5))
            return n * n + n + r.choice((-1, 0, 1))
        if a.startswith('u64'):
            b = int(a[4:]) if ':' in a else 64
            e = [0, 1, 2, (1 << b) - 1, 1 << (b - 1)]
            return e[case] if case < len(e) else r.getrandbits(r.randint(1, b))
        raise ValueError(a)

    def buf(s, a, case):
        r = s.r; p = a.split(':')
        if p[0] in ('buf', 'out'):
            n = int(p[1], 0)
            if p[0] == 'out':
                return bytes(n)
            b = bytearray(r.getrandbits(8) for _ in range(n))
            if s.pool and n >= 4 and r.random() < .7:
                for _ in range(r.randint(1, 4)):
                    o = 4 * r.randrange(n // 4); b[o:o + 4] = struct.pack('<I', r.choice(s.pool) & M32)
            return bytes(b)
        if p[0] == 'st':     # st:N:OFF=V1,V2:OFF=V..   N random bytes, the LE u32 at each OFF one of the listed values
            n = int(p[1], 0); b = bytearray(r.getrandbits(8) for _ in range(n))
            for f in p[2:]:
                off, vals = f.split('=')
                b[int(off, 0):int(off, 0) + 4] = struct.pack('<I', r.choice([int(x, 0) for x in vals.split(',')]) & M32)[:max(0, n - int(off, 0))]
            return bytes(b[:n])
        if p[0] in ('kn', 'kn16'):
            n, mx = int(p[1], 0), int(p[2], 0)
            v = sorted(r.randint(0, mx) for _ in range(n))
            if case % 7 == 3 and n > 2:          # repeated knots (zero-width intervals)
                v[n // 2] = v[n // 2 - 1]
            return struct.pack('<%d%s' % (n, 'H' if p[0] == 'kn16' else 'I'), *v)
        if p[0] in ('s32s', 's16s'):
            n, lo, hi = int(p[1], 0), int(p[2], 0), int(p[3], 0)
            return struct.pack('<%d%s' % (n, 'h' if p[0] == 's16s' else 'i'), *(r.randint(lo, hi) for _ in range(n)))
        raise ValueError(a)


def is_ptr(a):
    if a.startswith('pbuf:'):
        return False
    return a.split(':')[0] in ('buf', 'out', 'kn', 'kn16', 's32s', 's16s', 'st')


def ptr_tree(g, n, depth=2):
    """pbuf:N (--auto): N random bytes of which a per-case fraction (0, .3, .7, 1) of the aligned words points at sub-blocks
    (two levels), so a function that dereferences struct members runs instead of faulting on both sides"""
    r = g.r; frac = r.choice((0, 0.3, 0.7, 1.0)); b = bytearray(g.buf('buf:%d' % n, r.randrange(1 << 30)) if not g.pool else g.buf('buf:%d' % n, 99)); subs = []
    if depth and frac:
        for o in range(0, n - 3, 4):
            if r.random() < frac:
                subs.append((o, ptr_tree(g, r.choice((64, 128, 256)), depth - 1)))
    return bytes(b), subs


def split_top(s, sep):
    """split s at sep outside of [...]"""
    out, d, cur = [], 0, ''
    for ch in s:
        if ch == '[':
            d += 1
        elif ch == ']':
            d -= 1
        if ch == sep and d == 0:
            out.append(cur); cur = ''
        else:
            cur += ch
    out.append(cur)
    return out


def nest_tree(g, spec, case):
    """nest:N:OFF=[SPEC]:OFF=[SPEC] -> (bytes, [(off, tree)]); any other kind -> (bytes, [])"""
    if not spec.startswith('nest:'):
        return g.buf(spec, case), []
    f = split_top(spec[5:], ':')
    b = bytearray(g.buf('buf:' + f[0], case)); subs = []; fix = []
    for x in f[1:]:
        off, _, child = x.partition('=')
        if child.startswith('['):
            subs.append((int(off, 0), nest_tree(g, child[1:-1], case)))
        else:                                   # OFF=V1,V2: the LE u32 at OFF is one of the values
            o = int(off, 0); v = g.r.choice(child.split(','))
            if v[:1] in ('&', '^', '%'):        # &R: this block + R (empty list heads), ^R: the parent block + R, %R: grandparent
                fix.append((o, (v[0], int(v[1:], 0))))
            elif v[:1] == '*':                  # *O+R: the child block at OFF O of this block + R (list entries)
                c, _, rel = v[1:].partition('+'); fix.append((o, ('*', int(c, 0), int(rel or '0', 0))))
            else:
                b[o:o + 4] = struct.pack('<I', int(v, 0) & M32)
    return (bytes(b), subs, fix) if fix else (bytes(b), subs)


def fill_bytes(case, idx, ln, offs):
    r = random.Random('fill:%d:%d' % (case, idx)); b = bytearray(r.getrandbits(8) for _ in range(ln))
    for o, vals in offs:
        b[o:o + 4] = struct.pack('<I', r.choice(vals) & M32)[:max(0, ln - o)]
    return bytes(b)


def info_block(r, size, lim=''):
    """random block state words: full 32 bit, small (< 2^8), medium (< 2^12) or edge values (so that equal /
    neighbouring words and the usual limits are frequent), chosen per case; lim 'W<M,..'"""
    n = size // 4; m = r.choice((32, 8, 12, 12, 0))
    if m:
        w = [r.getrandbits(m) for _ in range(n)]
    else:
        w = [r.choice((0, 1, 2, 3, 0x40, 0x7f, 0x80, 0xff, 0x100, 0x101, 0xffc, 0xffd, 0xffe, 0xfff, 0x1000,
                       0xffffffff, r.getrandbits(12))) for _ in range(n)]
    sub = []
    for c in filter(None, lim.split(',')):
        if '@' in c:            # W@N: word W is a pointer to N random bytes (patched in run_one)
            i, ln = c.split('@'); sub.append((int(i, 16), bytes(r.getrandbits(8) for _ in range(int(ln, 0)))))
            continue
        i, mx = c.split('<')
        w[int(i, 16)] %= int(mx, 0)
    return struct.pack('<%dI' % n, *w) + bytes(size - 4 * n), sub


faults = [0]


def harvest(e, fn):
    lo = e.symaddr[fn]; sz = next(s['st_size'] for s in e.elf.get_section_by_name('.symtab').iter_symbols() if s.name == fn)
    code = e.read(lo, sz); out = set(); hi = {}
    for i in range(0, sz - 3, 4):
        w = struct.unpack('<I', code[i:i + 4])[0]; op = w >> 26; imm = w & 0xffff; simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 15:
            hi[(w >> 16) & 31] = imm << 16; out.add(imm << 16)
        elif op in (8, 9, 10, 11):
            out.update(((simm + d) & M32) for d in (-1, 0, 1))
            if op in (8, 9) and abs(simm) >= 16:      # x + c range checks: the biased range starts at -c
                out.update(((-simm + k) & M32) for k in (0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32))
        elif op in (12, 13, 14):
            out.update({imm, (imm + 1) & M32, (imm - 1) & M32}); out.add(imm | hi.get((w >> 21) & 31, 0))
            if op == 12 and imm:
                out.add(imm & -imm)
    for v in list(out):
        for d in (-1, 1):
            out.add((v + d) & M32)
    return sorted(x for x in out if x not in (0, 1))[:400]


def run_one(e, fn, args, gl_init, gl_syms, gl_ptrs=(), vendor=False):
    """args: list of ('v', int) / ('v64', int) / ('p', bytes) / ('i', (vsym, bytes)); returns (v0, v1, [buffers],
    [globals], stop)"""
    e.heap_reset(); words = []; ptrs = []; del calllog[:]; regwin['b'].clear(); del allocd[:]
    for ka, kn, _ in kmaps['l'] + kmaps['s']:
        if ka not in getattr(e, 'kmapped', ()):
            if not kmaps['s']:
                try:
                    e.uc.mem_map(ka & ~0xfff, (ka + kn - (ka & ~0xfff) + 0xfff) & ~0xfff)
                except Exception:   # already mapped: a small window inside the module image (see MAP in the docstring)
                    if not (e.secbase and min(e.secbase.values()) <= ka and ka + kn <= e.end and kn <= 16):
                        raise
            else:   # SCRATCH windows may share a page with a MAP window: map page by page
                have = mapped_ranges(e)
                for pg in range(ka & ~0xfff, ka + kn, 0x1000):
                    if not any(lo <= pg < hi for lo, hi in have):
                        e.uc.mem_map(pg, 0x1000)
            e.kmapped = getattr(e, 'kmapped', set()) | {ka}
        e.uc.mem_write(ka, bytes(kn))
    for ka, kv in kmaps['cur']:
        e.uc.mem_write(ka, struct.pack('<I', kv & M32))
    polls['cnt'] = {pa: 0 for pa, _ in polls['l']}
    if polls['l'] and not getattr(e, 'pollhook', None):
        from unicorn import UC_HOOK_MEM_READ
        def ph(uc, acc, addr, size, val, ud):
            for (pa, _), n in zip(polls['l'], polls['cur']):
                if pa <= addr < pa + 4:
                    uc.mem_write(pa, struct.pack('<I', 0 if polls['cnt'][pa] < n else 1)); polls['cnt'][pa] += 1
        e.pollhook = e.uc.hook_add(UC_HOOK_MEM_READ, ph, None, min(p for p, _ in polls['l']), max(p for p, _ in polls['l']) + 3)
    e.gp = e.alloc(0x40, struct.pack('<8I', 0, 0, 0, 0, 0, 0, 0x80000000, 0))     # current_thread_info(): addr_limit = USER_DS (access_ok inlined by the vendor, #1051)
    for k, v in args:
        if k == 'i':
            sym, (blk, sub) = v
            blk = bytearray(blk); subp = []
            for wi, data in sub:
                pa = e.alloc(len(data) + 16, data + bytes(16)); subp.append((pa, len(data)))
                blk[4 * wi:4 * wi + 4] = struct.pack('<I', pa)
            blk = bytes(blk)
            ad = e.alloc(len(blk) + 16, blk + bytes(16)); ptrs.append((ad, len(blk))); ptrs += subp
            if vendor:
                e.write(e.addr(sym), struct.pack('<I', ad)); words.append(0)
            else:
                words.append(ad)
        elif k == 'n':
            def place(tree):         # children first (the order of ptrs and of the heap as before), then the block
                data, subs = tree[0], tree[1]
                kids = [(off, place(st)) for off, st in subs]
                ad = e.alloc(len(data) + 16, bytes(len(data) + 16)); ptrs.append((ad, len(data)))
                return (ad, kids)

            def put(tree, pl, parent, grand=0):
                data, subs = bytearray(tree[0]), tree[1]; ad, kids = pl; kad = {}
                for (off, st), (_, kpl) in zip(subs, kids):
                    put(st, kpl, ad, parent); data[off:off + 4] = struct.pack('<I', kpl[0]); kad[off] = kpl[0]
                for off, (kind, *x) in (tree[2] if len(tree) > 2 else ()):      # &R self, ^R parent, %R grandparent, *O+R child at O
                    val = {'&': lambda: ad + x[0], '^': lambda: (parent or 0) + x[0], '%': lambda: (grand or 0) + x[0],
                           '*': lambda: kad.get(x[0], 0) + x[1]}[kind]()
                    data[off:off + 4] = struct.pack('<I', val & M32)
                e.write(ad, bytes(data) + bytes(16))
            pl = place(v); put(v, pl, 0); words.append(pl[0])
        elif k == 'p':
            ad = e.alloc(max(len(v), 4) + 16, v + bytes(16)); ptrs.append((ad, len(v))); words.append(ad)
        elif k == 'b':          # bv:N: by value on the vendor side, a pointer to the same bytes on ours (not compared)
            if vendor:
                words += byval_words(v)
            else:
                words.append(e.alloc(max(len(v), 4) + 16, v + bytes(16)))
        elif k == 'v64':
            if len(words) & 1:
                words.append(0)
            words += [v & M32, (v >> 32) & M32]
        else:
            words.append(v & M32)
    for (sym, size), data in zip(gl_syms, gl_init):
        e.write(e.addr(sym), data)
    for sym, off, data, *sub in gl_ptrs:
        data = bytearray(data)
        for o2, d2, *sp in (sub[0] if sub else ()):      # q: nested blocks first, their address into the outer block
            a2 = e.alloc(len(d2) + 16, d2 + bytes(16)); ptrs.append((a2, len(d2)))
            for so, rel in (sp[0] if sp else ()):         # /pOFF=R: pointers into the nested block itself
                e.write(a2 + so, struct.pack('<I', (a2 + rel) & M32))
            data[o2:o2 + 4] = struct.pack('<I', a2)
        data = bytes(data)
        ad = e.alloc(len(data) + 16, data + bytes(16)); ptrs.append((ad, len(data)))
        e.write(e.addr(sym) + off, struct.pack('<I', ad))
    if kmaps.get('gp'): e.gp = kmaps['gp']
    if vendor:
        for vs, off, ts, add in vptrs:      # VPTR: vendor-only pointer table words -> vendor address of TSYM + ADD
            e.write(e.addr(vs) + off, struct.pack('<I', (e.addr(ts) + add) & M32))
    pre = [e.read(a, n + 16) for a, n in ptrs] if ptrsyms else []     # pointer-argument blocks as the call gets them (#2269)
    r = e.call(fn, *words[:4], stack_args=words[4:])
    bufs = [e.read(a, n + 16) for a, n in ptrs] + [e.read(ka, kn) for ka, kn, _ in kmaps['l']] + [e.read(ad, n) for ad, n in allocd]
    gls = [e.read(e.addr(sym), size) for sym, size in gl_syms]
    v0, v1 = r.v0, r.v1
    if ptrsyms:     # PTRSYM: a stored symbol address becomes a token, the same on both sides
        rng = ptr_tokens(e, vendor)
        def tokof(w): return tok_of(rng, w)
        v0, v1 = tokof(v0 & M32), tokof(v1 & M32)     # a returned symbol address (isp_mem_init returns &its block, #539)
        def canon(b, pre=None):
            b = bytearray(b)
            for o in range(0, len(b) - 3, 4):
                w = struct.unpack_from('<I', b, o)[0]
                if pre is not None and pre[o:o + 4] == b[o:o + 4]:
                    continue    # a word the call left as it was (random input, the same on both sides) is not a stored address (#2269)
                if tokof(w) != w: struct.pack_into('<I', b, o, tokof(w))
            return bytes(b)
        bufs = [canon(x, pre[k] if k < len(pre) else None) for k, x in enumerate(bufs)]; gls = [canon(x, gl_init[k] if k < len(gl_init) else None) for k, x in enumerate(gls)]
        calllog[:] = [tuple(tokof(v) if isinstance(v, int) else v for v in c) for c in calllog]
    gls = list(gls) + [state_view(e, vendor, s) for s in states]     # STATE: persistent objects, compared (#2376)
    stop = r.stop or ('max_insns' if r.insns >= e.max_insns else None)     # emu_start(count=) ends silently: a truncated run is a stop, not a result
    return v0, v1, bufs, gls, stop, list(calllog)


ORACLE_SOC = [None]   # the SoC of the vendor module (tx-isp-<soc>.ko): soc= rows of specgen_alias.tsv apply to it only


def _sym_alias():
    """specgen_alias.tsv (<our name>[+OFF] TAB <vendor symbol[+off]> [soc=..]): the same object under another name, for
    symtok.  OURS+OFF rows (openimp #539): bytes OFF.. of our table are the vendor object (one of our tables holds several
    vendor arrays): key (our name, OFF)."""
    out = {}
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'specgen_alias.tsv')
    if os.path.exists(p):
        for ln in open(p):
            c = ln.split('#')[0].split()
            if len(c) == 3 and c[2].startswith('soc='):
                if ORACLE_SOC[0] not in c[2][4:].split(','):
                    continue
                c = c[:2]
            if len(c) == 2:
                b, _, o = c[1].partition('+'); k, _, ko = c[0].partition('+')
                out[(k, int(ko, 0)) if ko else c[0]] = (b, int(o, 0) if o else 0)
    return out


def cut_object(base, size, name, alias):
    """symtok ranges [(addr, size, name, extra offset)] of one data object; OURS+OFF alias rows (key (name, OFF)) cut our
    table into the vendor objects it holds (openimp #539), a plain row renames the whole object"""
    cuts = sorted(k[1] for k in alias if isinstance(k, tuple) and k[0] == name and k[1] < size)
    if not cuts:
        nm, xo = alias.get(name, (name, 0))
        return [(base, size, nm, xo)]
    edges = ([0] if cuts[0] else []) + cuts + [size]; out = []
    for lo, hi in zip(edges, edges[1:]):
        nm, xo = alias.get((name, lo), ('%s+%#x' % (name, lo), 0))
        if hi > lo:
            out.append((base + lo, hi - lo, nm, xo))
    return out


def data_ranges(emu, alias=None):
    """(sorted (addr, size, name, extra offset) of the named data symbols (STT_OBJECT, size > 0), string-section ranges,
    emu) of one loaded object, for symtok.  alias (ours): our name -> (vendor name, offset inside the vendor object)."""
    st = emu.elf.get_section_by_name('.symtab'); out = []; strs = []
    for sym in st.iter_symbols():
        sh = sym['st_shndx']
        if sym.name and sym['st_info']['type'] == 'STT_OBJECT' and sym['st_size'] and isinstance(sh, int) and sh in emu.secbase:
            out += cut_object(emu.secbase[sh] + sym['st_value'], sym['st_size'], sym.name, alias or {})
    for i, s in enumerate(emu.elf.iter_sections()):
        if i in emu.secbase and s.name.startswith('.rodata.str'):
            strs.append((emu.secbase[i], s['sh_size']))
    return sorted(out), strs, emu


def symtok(rng, v):
    """symtok: an address inside a named data symbol -> (name, offset); inside a merged string section -> the string;
    else None.  Two values compare equal when both sides point at the same offset of the same-named object (or at the
    same string) although the two objects place it at different addresses (a global's address passed to a callee or
    returned; triage 2026-12-05: 'calls f(0x80,0x100a0000) vs f(0x80,0x1000c368)', __init_waitqueue_head name strings)."""
    import bisect
    if not isinstance(v, int) or not rng: return None
    syms, strs, emu = rng
    for lo, n in strs:
        if lo <= v < lo + n:
            b = bytes(emu.uc.mem_read(v, min(256, lo + n - v)))
            return ('str', b.split(b'\0')[0])
    i = bisect.bisect_right(syms, (v, 1 << 40, '', 0)) - 1
    if i >= 0 and syms[i][0] <= v < syms[i][0] + syms[i][1]:
        # gcc renames file statics name.NNNN, the lifter wrote them as name_NNNN: compare the base name (#539 2026-12-22)
        return (re.sub(r'_\d{4,}$', '', syms[i][2].split('.')[0]), v - syms[i][0] + syms[i][3])
    return None


def same_val(rv, ru, a, b):
    if a == b: return True
    if os.environ.get('ORACLE_NO_SYMTOK') or not (isinstance(a, int) and isinstance(b, int)): return False
    from ko_emu import STACK_TOP, STACK_SZ
    if STACK_TOP - STACK_SZ <= a < STACK_TOP and STACK_TOP - STACK_SZ <= b < STACK_TOP:
        return True     # both point into the caller's own stack frame (a local passed by address; frame layouts differ)
    ta = symtok(rv, a); return ta is not None and ta == symtok(ru, b)


def same_bytes(rv, ru, a, b):
    """Byte blocks (globals / pointer arguments after the call) equal, or every differing aligned word holds a pointer to
    the same offset of the same-named object / the same string on both sides (symtok; e.g. a *_now table pointer)."""
    if a == b: return True
    if os.environ.get('ORACLE_NO_SYMTOK') or len(a) != len(b): return False
    for o in range(0, len(a), 4):
        x, y = a[o:o + 4], b[o:o + 4]
        if x == y: continue
        if len(x) < 4 or not same_val(rv, ru, struct.unpack('<I', x)[0], struct.unpack('<I', y)[0]): return False
    return True


def same_calls(rv, ru, cv, cu):
    if cv == cu: return True
    if len(cv) != len(cu): return False
    return all(x[0] == y[0] and len(x) == len(y) and all(same_val(rv, ru, p, q) for p, q in zip(x[1:], y[1:])) for x, y in zip(cv, cu))


def ret_of(ret, v0, v1):
    return {'v0': v0, 'u8': v0 & 0xff, 'u16': v0 & 0xffff, 's16': v0 & 0xffff, 'v0v1': (v0, v1), 'none': None}[ret]


class BranchCov:
    """Branch-edge and instruction coverage of one vendor function from Unicorn's executed addresses (code hook limited to the
    function's range).  Conditional MIPS branches are decoded from the function's own words; an edge is covered when the
    instruction after the delay slot was the branch target (taken) or a+8 (not taken)."""
    def __init__(s, e, name):
        s.e = e; s.a = e.symaddr[name]
        sz = 0
        for sy in e.elf.get_section_by_name('.symtab').iter_symbols():
            if sy.name == name and sy['st_info']['type'] == 'STT_FUNC':
                sz = sy['st_size']; break
        s.sz = sz or 4; s.hit = set(); s.edges = set(); s.pend = None; s.br = {}
        for pc in range(s.a, s.a + s.sz, 4):
            w = struct.unpack('<I', e.read(pc, 4))[0]; op = w >> 26; rt = (w >> 16) & 31
            if (op == 4 and (w >> 21) & 31 == 0 and rt == 0) or (op == 1 and rt in (1, 17) and (w >> 21) & 31 == 0):
                continue                                    # b / bal: unconditional
            if op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and rt in (0, 1, 2, 3, 16, 17)):
                off = w & 0xffff; off -= 0x10000 if off & 0x8000 else 0
                s.br[pc] = (pc + 4 + (off << 2), op in (20, 21, 22, 23) or (op == 1 and rt in (2, 3)))
        s.h = None
    def _hook(s, uc, addr, size, ud):
        s.hit.add(addr)
        if s.pend:
            a, t, lk, st = s.pend
            if st == 0 and addr == a + 4:
                s.pend = (a, t, lk, 1)
            else:
                if addr == t: s.edges.add((a, 'T'))
                if addr == a + 8: s.edges.add((a, 'N'))
                s.pend = None
        if addr in s.br and not s.pend:
            t, lk = s.br[addr]; s.pend = (addr, t, lk, 0)
    def arm(s):
        s.pend = None
        if s.h is None: s.h = s.e.uc.hook_add(UC_HOOK_CODE, s._hook, None, s.a, s.a + s.sz - 1)
    def disarm(s): pass
    def result(s):
        n = len(s.br); tot = sum(1 if (v[0] == k + 8) else 2 for k, v in s.br.items())
        hit = sum(((k, 'T') in s.edges) + ((k, 'N') in s.edges and v[0] != k + 8) for k, v in s.br.items())
        return {'insns': s.sz // 4, 'insns_hit': len(s.hit), 'branches': n, 'edges': tot, 'edges_hit': hit}


alias_hits = {}


def alias_install(emu, side):
    """openimp #1801: the module image sits at 0x10000000 = physical address of the SoC's CPM/MMIO, and Unicorn hands
    KSEG0/1 loads (0xb00000c4) to the hooks already translated.  A data load from a byte of the module's own CODE
    (SHF_EXECINSTR sections: no module ever loads from its text) is therefore an MMIO read that aliased the image:
    vendor and ours read different code bytes (equal garbage or a false DEVIATION).  Record such loads unless a MAP
    window (kmaps) covers the word; main() fails the run (BINORACLE_ALIAS=warn: only prints, =off: no check)."""
    if os.environ.get('BINORACLE_ALIAS', 'fail') == 'off':
        return
    from unicorn import UC_HOOK_MEM_READ
    from unicorn.mips_const import UC_MIPS_REG_PC
    code = [(b, b + emu.elf.get_section(i)['sh_size']) for i, b in emu.secbase.items() if emu.elf.get_section(i)['sh_flags'] & 4]

    def h(uc, acc, addr, size, val, ud):
        if any(l <= addr < h_ for l, h_ in code) and not any(ka <= addr < ka + kn for ka, kn, _ in kmaps['l']):
            pc = uc.reg_read(UC_MIPS_REG_PC)
            fn = max(((a, n) for n, a in emu.symaddr.items() if a <= pc), default=(0, '?'))[1]
            alias_hits[(side, fn, addr)] = alias_hits.get((side, fn, addr), 0) + 1
    for lo, hi in code:     # one hook per code section: a hook over the data between them changes the run of the relocatable .o side
        emu.uc.hook_add(UC_HOOK_MEM_READ, h, None, lo, hi - 1)


UNINIT_PINS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'binoracle_uninit_pins.tsv')
pin_hits = {}


def uninit_pin_install(emu, soc):
    """openimp #2249: zero the ONE known uninitialised stock frame word of binoracle_uninit_pins.tsv (rows of this SoC
    only) at the entry of the vendor function: frame = $sp - N of its 'addiu sp,sp,-N' prologue.  A row whose function
    exists but has no such prologue, or whose offset lies outside the frame, is a setup error (no silent pin).
    BINORACLE_UNINIT_PIN=off = old harness (the selftest proves the unpinned run still differs)."""
    if os.environ.get('BINORACLE_UNINIT_PIN') == 'off' or not soc:
        return None
    from unicorn.mips_const import UC_MIPS_REG_SP
    for ln in open(UNINIT_PINS):
        f = ln.rstrip('\n').split('\t')
        if not ln.strip() or ln.startswith('#'):
            continue
        if len(f) < 4 or not f[2].isdigit() or not f[3].isdigit():
            return 'bad row in %s: %r' % (UNINIT_PINS, ln.strip())
        if f[0] != soc or f[1] not in emu.symaddr:
            continue
        ad = emu.symaddr[f[1]]; off = int(f[2]); p0 = struct.unpack('<I', emu.read(ad, 4))[0]
        if p0 >> 16 != 0x27bd or not p0 & 0x8000:
            return '%s %s: no addiu sp,sp,-N prologue at the entry (%08x), pin #%s not applied' % (soc, f[1], p0, f[3])
        fs = 0x10000 - (p0 & 0xffff)
        if off & 3 or off + 4 > fs:
            return '%s %s: frame offset %d outside the %d-byte frame (pin #%s)' % (soc, f[1], off, fs, f[3])

        def h(uc, addr, size, ud, fs=fs, off=off, key=(f[1], off)):
            emu.write(uc.reg_read(UC_MIPS_REG_SP) - fs + off, bytes(4)); pin_hits[key] = pin_hits.get(key, 0) + 1
        emu.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
    return None


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('oem'); ap.add_argument('our'); ap.add_argument('spec')
    ap.add_argument('--n', type=int, default=2000); ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--only', default=None)
    ap.add_argument('--cover', default=None, help='NAME[,NAME..]: branch coverage of these functions of the first '
                    '(vendor / old) object: both directions of every conditional branch, printed after the run')
    ap.add_argument('--harvest', action='store_true', help='add the immediates of the vendor function to the random argument values')
    ap.add_argument('--faultequal', action='store_true', help='both sides stopping with the same fault on a case count as equal (random pointers)')
    ap.add_argument('--max-fault-pct', dest='max_fault_pct', type=float, default=100.0,
                    help='with --faultequal: rc 2 when more than P %% of the cases of a function fault equally (only the prefix '
                         'before the fault was compared; openimp #1833); default 100 = off')
    ap.add_argument('--cov', action='store_true', help='alias of --cover for every function of the spec')
    ap.add_argument('--max-insns', type=int, default=20_000_000, help='instruction budget per call (a longer run counts as a stop)')
    ap.add_argument('--stop-first', action='store_true', help='stop at the first mismatch (mutant detection)')
    ap.add_argument('--show', type=int, default=5, help='mismatches printed per function (the count and the exit code do not change)')
    ap.add_argument('--report', default=None, help='write per-function JSON (mismatch kinds, observability, branch coverage of the vendor function)')
    a = ap.parse_args()
    rep = {}
    import re as _re
    _m = _re.search(r'(t\d+)', os.path.basename(a.oem)); ORACLE_SOC[0] = _m.group(1) if _m else None
    fns, gl, vec = parse(a.spec)
    try:
        kw = dict(hle=KERNEL_HLE, max_insns=a.max_insns, count_insns=False)   # only the cap is read from insns (#1670)
        oem = KoEmu(a.oem, **kw); our = KoEmu(a.our, **kw)
        rng_v, rng_u = data_ranges(oem), data_ranges(our, _sym_alias())
    except Exception as ex:  # noqa: BLE001
        print('t33_binoracle: setup error: %s' % ex); return 2
    from unicorn.mips_const import UC_MIPS_REG_A0 as A0
    alias_install(oem, 'vendor'); alias_install(our, 'ours')
    pe = uninit_pin_install(oem, ORACLE_SOC[0]) if a.oem.endswith('.ko') else None   # #2249: the vendor module only
    if pe:
        print('t33_binoracle: setup error: %s' % pe); return 2
    fnames = sorted({t[3:] for _f in fns for t in _f[3] if t.startswith('fn:')} | kmaps.get('fn', set()))
    for emu in (oem, our):
        for i, n in enumerate(fnames):          # fn: callbacks at one fixed address in the stub page on both sides
            emu.fnaddr = getattr(emu, 'fnaddr', {}); emu.fnaddr[n] = 0x70000f00 + 0x10 * i; emu.stubname[emu.fnaddr[n]] = n
    for emu, side in ((oem, 'vendor'), (our, 'ours')):
        emu.is_vendor = side == 'vendor'
        for n, (rv, na, dr, fl, hold) in calls.items():
            rec = n
            if '|' in n:            # V|O: the vendor side traps V, ours O (a wrapper our unit inlines, e.g.
                rec, o = n.split('|')   # private_kfree|kfree); recorded as V on both sides
                n = rec if side == 'vendor' else o
            if n in fnames:
                pass
            elif n not in emu.symaddr and n not in emu.stubs:
                if side == 'ours' and n in emu.stubs:
                    continue
                print('t33_binoracle: CALLS %s not found on the %s side' % (n, side)); return 2
            if n in emu.symaddr and n not in emu.stubs:      # a function of the module: trap its entry
                ad = emu.symaddr[n]; emu.stubname[ad] = n
            def mk(nm, r, k, d, fl, hd):
                def h(e):
                    calllog.append((nm,) + tuple('*' if i in [x[0] for x in d] else _r(e, i) for i in range(k)) + tuple(_derefrec(e, _r(e, x[0]), x) for x in d))
                    for s in states:            # STATE at:NAME: the object as it is at this call (#2376)
                        if nm in s[4]:
                            calllog[-1] += ('state:%s:%s' % (s[0], hashlib.sha1(state_view(e, e.is_vendor, s)).hexdigest()[:16]),)
                    for fa, fln, fo in fl:
                        e.write(_r(e, fa), fill_bytes(caseno[0], len(calllog), _lenof(e, fln), fo))
                    if r == ['alloc']:          # =alloc: a fresh heap block of $a0 bytes (kmalloc wrappers), same address both sides
                        ad = e.alloc(max(_r(e, 0), 4) + 16, bytes(max(_r(e, 0), 4) + 16)); allocd.append((ad, max(_r(e, 0), 4)))
                        return ad
                    if hd == '+':               # =+R1,R2,..: the first call of NAME in a case returns R1, later ones cycle R2,..
                        nth = sum(1 for c in calllog if c[0] == nm) - 1
                        return r[0] if nth == 0 or len(r) == 1 else r[1 + (caseno[0] + nth) % (len(r) - 1)]
                    rv = r[(caseno[0] + (_r(e, 0) if hd == '^' else 0 if hd else len(calllog))) % len(r)]
                    if keepv1['on']:            # KEEPV1: a 32-bit stub leaves $v1 alone (gcc -fipa-ra keeps values in $v1 across unit-local calls)
                        from unicorn.mips_const import UC_MIPS_REG_V1
                        return (rv, e.uc.reg_read(UC_MIPS_REG_V1))
                    return rv
                return h
            emu.hle[n] = mk(rec, rv, na, dr, fl, hold)
    if regwin['on']:
        for emu in (oem, our):
            for n, hf in regwin_handlers().items():
                if n in emu.symaddr:            # a function of the vendor module: trap its entry
                    emu.stubname[emu.symaddr[n]] = n; emu.hle[n] = hf
                elif n in emu.stubs:            # undefined import of our object
                    emu.hle[n] = hf
    for n in nops:                              # NOP: trap the vendor function's entry, return 0, not recorded
        if n not in oem.symaddr:
            print('t33_binoracle: NOP %s not found on the vendor side' % n); return 2
        oem.stubname[oem.symaddr[n]] = n; oem.hle[n] = lambda e: 0
        if n in our.stubs or n in our.symaddr:  # ... and ours of the same name (an import or a function of the unit: a log call): silent too (#1051)
            if n in our.symaddr and n not in our.stubs:
                our.stubname[our.symaddr[n]] = n
            our.hle[n] = lambda e: 0
    for n in onops:                             # ONOP: an ours-only diagnostic hook (no vendor function): return 0, not recorded
        if n in oem.symaddr:
            print('t33_binoracle: ONOP %s exists on the vendor side' % n); return 2
        if n in our.symaddr and n not in our.stubs:
            our.stubname[our.symaddr[n]] = n
        our.hle[n] = lambda e: 0
    for emu, ix in ((oem, 0), (our, 1)):         # GLOBAL SYM+OFF: a part of a bigger symbol (the vendor keeps a pair of words in one .bss local)
        for g in gl:
            nm = g[ix]
            if '+' in nm and nm not in emu.symaddr and nm.split('+')[0] in emu.symaddr:
                emu.symaddr[nm] = emu.symaddr[nm.split('+')[0]] + int(nm.split('+')[1], 0)
            elif nm.startswith('.') and nm not in emu.symaddr:     # .SECTION+OFF: an unnamed static (#539)
                try:
                    emu.symaddr[nm] = sym_or_stub(emu, nm)
                except KeyError:
                    pass
    for v, o, sz, _w in gl:
        # an undefined vendor data import (a kernel global of the vendor's built-in driver, e.g. the T23 Zeratul
        # lib's frame_channel1_nrvbs): its 16-byte stub slot serves as the variable (#1173)
        if v not in oem.symaddr and v in oem.stubs and sz <= 16:
            oem.symaddr[v] = oem.stubs[v]
        if v not in oem.symaddr or o not in our.symaddr:
            print('t33_binoracle: global %s / %s missing' % (v, o)); return 2
    for vs, _off, ts, _add in vptrs:
        if vs not in oem.symaddr or ts not in oem.symaddr:
            print('t33_binoracle: VPTR %s / %s missing on the vendor side' % (vs, ts)); return 2
    for bv, bo, _bn in gbank:
        if bv.partition('+')[0] not in oem.symaddr or bo not in our.symaddr:
            print('t33_binoracle: GBANK %s / %s missing' % (bv, bo)); return 2
    for pv, po, _sz in ptrsyms:
        for emu, n, side in ((oem, pv, 'vendor'), (our, po, 'ours')):
            try:
                sym_or_stub(emu, n)
            except KeyError:
                print('t33_binoracle: PTRSYM %s missing on the %s side' % (n, side)); return 2
    cov = cover_setup(oem, a.cover.split(',') if a.cover else [f[0] for f in fns]) if (a.cover or a.cov) else None
    bad = 0; total = 0; overfault = []
    for vfn, ofn, ret, argt in fns:
        if a.only and vfn != a.only:
            continue
        if vfn not in oem.symaddr or ofn not in our.symaddr:
            print('t33_binoracle: %s / %s missing' % (vfn, ofn)); return 2
        rnd = random.Random('%d:%s' % (a.seed, vfn)); g = Gen(rnd); nf = 0
        Gen.ranges = None if os.environ.get('ORACLE_ONESIDED_PTRS') else (mapped_ranges(oem), mapped_ranges(our))
        Gen.pool = harvest(oem, vfn) if a.harvest else []
        st = {'cases': 0, 'kinds': {}, 'rets': set(), 'modified': 0, 'with_calls': 0}; bcov = BranchCov(oem, vfn) if a.report else None
        fixed = vec.get(vfn, [])
        for case in range(a.n + len(fixed)):
            args = []; fv = list(fixed[case]) if case < len(fixed) else None
            for t in argt:
                if t.startswith('info:'):
                    _, sym, sz, lim = (t + ':').split(':')[:4]
                    if sym not in oem.symaddr:
                        print('t33_binoracle: %s missing' % sym); return 2
                    args.append(('i', (sym, info_block(rnd, int(sz, 0), lim))))
                elif t.startswith('fn:'):
                    args.append(('v', 0x70000f00 + 0x10 * fnames.index(t[3:])))
                elif t.startswith('pbuf:'):
                    args.append(('n', ptr_tree(g, int(t[5:], 0))))
                elif t.startswith('nest:'):
                    args.append(('n', nest_tree(g, t, case)))
                elif t.startswith('bv:'):
                    args.append(('b', g.buf('buf:' + t[3:], case)))
                elif is_ptr(t):
                    args.append(('p', g.buf(t, case)))
                else:
                    v = fv.pop(0) if fv else g.value(t, case - len(fixed))
                    args.append(('v64' if t.startswith('u64') else 'v', v))
            caseno[0] = case; gi = []; gpv = []; gpo = []
            kmaps['cur'] = [(ka + o, rnd.choice(vv)) for ka, _, ws in kmaps['l'] for o, vv in ws]
            polls['cur'] = [rnd.choice(nn) for _, nn in polls['l']]
            for (vs, os_, sz, ws) in gl:
                gb = bytearray(rnd.getrandbits(8) for _ in range(sz))
                for kind, off, vals in ws:
                    if kind == 'c':     # c:OFF, an output rule only: the random start value stays
                        continue
                    if kind == 'q':
                        f = vals.split(':'); n = int(f[0], 0); z = 'z' in f[1:]
                        pd = bytearray(n) if z else bytearray(rnd.getrandbits(8) for _ in range(n)); sub = []
                        for x in f[1:]:
                            if x.startswith('b'):
                                b, vv = x[1:].split('='); pd[int(b, 0)] = rnd.choice([int(v, 0) for v in vv.split(',')]) & 0xff
                            elif x.startswith('@'):
                                o2, _, n2 = x[1:].partition('=')
                                n2, *nb = n2.split('/')
                                d2 = rnd.randbytes(int(n2[:-1], 0)) if n2.endswith('f') else bytes(rnd.getrandbits(8) for _ in range(int(n2, 0)))
                                selfp = []
                                if nb:
                                    d2 = bytearray(d2)
                                    for y in nb:
                                        bb, vv = y.split('=')
                                        if bb.startswith('p'):      # pOFF=R1,..: the LE u32 at OFF = the block's address + R
                                            selfp.append((int(bb[1:], 0), rnd.choice([int(v, 0) for v in vv.split(',')])))
                                        elif bb.startswith('x'):    # xOFF=HEX1,HEX2..: the bytes from OFF on = one of the hex rows
                                            row = bytes.fromhex(rnd.choice(vv.split(','))); d2[int(bb[1:], 0):int(bb[1:], 0) + len(row)] = row
                                        else:
                                            d2[int(bb, 0)] = rnd.choice([int(v, 0) for v in vv.split(',')]) & 0xff
                                    d2 = bytes(d2)
                                sub.append((int(o2, 0), d2, selfp))
                        gpv.append((vs, off, bytes(pd), sub)); gpo.append((os_, off, bytes(pd), sub))
                        continue
                    if kind == 'p':
                        pd = bytes(rnd.getrandbits(8) for _ in range(vals[0])); gpv.append((vs, off, pd)); gpo.append((os_, off, pd))
                        continue
                    gb[off:off + 4] = struct.pack('<I', rnd.choice(vals) & M32)[:max(0, sz - off)]
                    del gb[sz:]
                gi.append(bytes(gb))
            if bcov: bcov.arm()
            gbd = [bytes(rnd.getrandbits(8) for _ in range(bn)) for _bv, _bo, bn in gbank]
            for bi, ov in gbvals.items():
                if ov:
                    b_ = bytearray(gbd[bi])
                    for off, vals in ov:
                        b_[off:off + 4] = struct.pack('<I', rnd.choice(vals) & 0xffffffff)
                    gbd[bi] = bytes(b_)
            for (bv, _bo, _bn), bd in zip(gbank, gbd): oem.uc.mem_write(gbank_addr(oem, bv), bd)
            ro = run_one(oem, vfn, args, gi, [(v, sz) for v, _, sz, _w in gl], gpv, vendor=True)
            if bcov: bcov.disarm()
            gbv = []
            for bi, (bv, bo, bn) in enumerate(gbank):
                bd = gbd[bi]; oa = 0x58000000 + bi * 0x100000
                if not getattr(our, 'gbank_mapped', None):
                    our.uc.mem_map(0x58000000, 0x100000 * max(1, len(gbank))); our.gbank_mapped = True
                our.uc.mem_write(oa, bd); our.uc.mem_write(our.symaddr[bo], struct.pack('<I', oa)); gbv.append((bv, oa, bn, bd))
            for sn, sv in seto.items():
                if sn in our.symaddr: our.uc.mem_write(our.symaddr[sn], struct.pack('<I', sv & M32))
            ru = run_one(our, ofn, args, gi, [(o, sz) for _, o, sz, _w in gl], gpo)
            if any(k_ == 'c' for g_ in gl for k_, _o, _v in g_[3]) and not (ro[4] or ru[4]):
                # GLOBAL ... c:OFF (openimp #2127): ours clears the word at OFF where the vendor leaves its start value (a freed
                # pointer that stays behind).  Equal only if ours is 0 and the vendor kept the start word; anything else differs.
                g3, r3 = list(ro[3]), list(ru[3])
                for k_, g_ in enumerate(gl):
                    for kind_, off_, _v in g_[3]:
                        if kind_ != 'c':
                            continue
                        iw, vw, ow = gi[k_][off_:off_ + 4], g3[k_][off_:off_ + 4], r3[k_][off_:off_ + 4]
                        nw = vw if (ow == bytes(4) and vw == iw) else bytes(x ^ 0xff for x in vw)
                        r3[k_] = r3[k_][:off_] + nw + r3[k_][off_ + 4:]
                ru = ru[:3] + (r3,) + ru[4:]
            total += 1; st['cases'] += 1; st['rets'].add(ret_of(ret, ro[0], ro[1]))
            st['with_calls'] += bool(ro[5])
            pin = [v + bytes(16) for k, v in args if k == 'p']
            st['modified'] += any(ro[3][k] != gi[k] for k in range(len(gi))) or any(b != x for b, x in zip(ro[2], pin))
            if gbank and not (ro[4] or ru[4]):
                gb_after = [(oem.read(gbank_addr(oem, bv), bn), our.read(oa, bn)) for bv, oa, bn, _bd in gbv]
                ro = ro[:3] + (list(ro[3]) + [x for x, _ in gb_after],) + ro[4:]; ru = ru[:3] + (list(ru[3]) + [y for _, y in gb_after],) + ru[4:]
            if a.faultequal and ro[4] and ro[4] == ru[4]:
                faults[0] += 1
                if os.environ.get('ORACLE_SHOW_FAULTS'):    # which cases end in the same fault on both sides (harness gaps)
                    print('FAULT case %d %s: %s calls %s' % (case, vfn, ro[4], [c[0] for c in ro[5]][-4:]))
                continue
            if ro[4] or ru[4]:
                kind = 'both_stop' if (ro[4] and ru[4]) else 'one_stop'
                diff = 'stopped: vendor %s, ours %s' % (ro[4], ru[4])
                if os.environ.get('ORACLE_SHOW_FAULTS'):
                    diff += ' (case %d; calls vendor %s .. %s ours %s .. %s)' % (case, ro[5][:4], [c[0] for c in ro[5]][-6:], ru[5][:4], [c[0] for c in ru[5]][-6:])
            elif ret_of(ret, ro[0], ro[1]) != ret_of(ret, ru[0], ru[1]) and not (ret == 'v0' and same_val(rng_v, rng_u, ro[0], ru[0])):
                kind = 'ret'; diff = 'return vendor %s ours %s' % (ret_of(ret, ro[0], ro[1]), ret_of(ret, ru[0], ru[1]))
            elif len(ro[2]) != len(ru[2]) or not all(same_bytes(rng_v, rng_u, x, y) for x, y in zip(ro[2], ru[2])):
                kind = 'ptr'
                if len(ro[2]) != len(ru[2]):    # e.g. one side allocated fewer =alloc blocks (early return)
                    diff = 'pointer/alloc block count vendor %d ours %d' % (len(ro[2]), len(ru[2]))
                else:
                    i = next(k for k in range(len(ro[2])) if not same_bytes(rng_v, rng_u, ro[2][k], ru[2][k]))
                    j = next((k for k in range(min(len(ro[2][i]), len(ru[2][i]))) if ro[2][i][k] != ru[2][i][k]), 0)
                    diff = 'pointer arg %d byte +%#x vendor %02x ours %02x (sizes %d/%d)' % (i, j, ro[2][i][j], ru[2][i][j], len(ro[2][i]), len(ru[2][i]))
                if os.environ.get('ORACLE_SHOW_FAULTS'):
                    diff += ' (case %d)' % case
            elif not same_calls(rng_v, rng_u, ro[5], ru[5]):
                kind = 'calls'; diff = 'calls vendor %s ours %s' % (['%s(%s)' % (c[0], ','.join(('%#x' % x) if isinstance(x, int) else x for x in c[1:])) for c in ro[5]],
                                                    ['%s(%s)' % (c[0], ','.join(('%#x' % x) if isinstance(x, int) else x for x in c[1:])) for c in ru[5]])
            elif len(ro[3]) != len(ru[3]) or not all(same_bytes(rng_v, rng_u, x, y) for x, y in zip(ro[3], ru[3])):
                kind = 'global'; i = next(k for k in range(len(ro[3])) if not same_bytes(rng_v, rng_u, ro[3][k], ru[3][k]))
                j = next((k for k in range(min(len(ro[3][i]), len(ru[3][i]))) if ro[3][i][k] != ru[3][i][k]), 0)
                gnames = [g[0] for g in gl] + ['STATE ' + s[0] for s in states] + [b[0] for b in gbank]
                diff = 'global %s differs at +%#x vendor %s ours %s' % (gnames[i] if i < len(gnames) else '?', j, ro[3][i][j & ~3:(j & ~3) + 4].hex(), ru[3][i][j & ~3:(j & ~3) + 4].hex())
            else:
                continue
            nf += 1; bad += 1; st['kinds'][kind] = st['kinds'].get(kind, 0) + 1
            if a.stop_first:
                print('MISMATCH %s: %s' % (vfn, diff)); print('t33_binoracle: stopped at first mismatch'); return 1
            if nf <= a.show:
                shown = ['%#x' % v if k in ('v', 'v64') else '<%d B>' % len(v if k in ('p', 'b') else (v[0] if k == 'n' else v[1][0])) for k, v in args]
                print('MISMATCH %s(%s): %s' % (vfn, ', '.join(shown), diff))
        print('%s: %d cases, %d mismatches' % (vfn, a.n + len(fixed), nf))
        if a.faultequal:
            print('FAULTS %s %d' % (vfn, faults[0]))
            nc = a.n + len(fixed)
            if nc and 100.0 * faults[0] / nc > a.max_fault_pct: overfault.append('%s %d/%d' % (vfn, faults[0], nc))
            faults[0] = 0
        if a.report:
            rep[vfn] = {'cases': st['cases'], 'mismatches': nf, 'kinds': st['kinds'], 'distinct_ret': len(st['rets']),
                        'modified_cases': st['modified'], 'cases_with_calls': st['with_calls'], 'cov': bcov.result()}
    print('t33_binoracle: %d cases, %d mismatches' % (total, bad))
    for (side, fn, ad), n in sorted(alias_hits.items()):
        print('ALIAS-MMIO %s %s reads %#x (%d times): physical address inside the module image, no MAP window' % (side, fn, ad, n))
    if alias_hits and os.environ.get('BINORACLE_ALIAS', 'fail') == 'fail':
        print('t33_binoracle: FAIL, MMIO read aliases the module image (openimp #1801): add a MAP window or BINORACLE_ALIAS=warn')
        return 3
    if cov:
        cover_report(cov)
    if a.report:
        import json
        json.dump(rep, open(a.report, 'w'), indent=1)
    if bad:
        return 1
    if total == 0:      # nothing compared is not a pass (openimp #1833)
        print('t33_binoracle: FAIL, no case ran'); return 2
    if overfault:
        print('t33_binoracle: FAIL, equal faults over %g %% of the cases (prefix only): %s' % (a.max_fault_pct, ', '.join(overfault))); return 2
    return 0


def _cond_branch(w, pc):
    """target of a MIPS32 conditional branch word at pc (beq/bne/blez/bgtz, their likely forms, REGIMM bltz/bgez
    (+likely, +al)), else None; beq x,x and bgezal $0 (b / bal) are unconditional"""
    op, rs, rt = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    off = ((w & 0xffff) ^ 0x8000) - 0x8000
    if op in (4, 20) and rs == rt:
        return None
    if op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and rt in (0, 1, 2, 3, 16, 17, 18, 19) and not (rs == 0 and rt in (1, 17))):
        return (pc + 4 + (off << 2)) & 0xffffffff
    return None


def cover_setup(emu, names):
    """hook the code of the named functions; returns the state cover_report() prints: every conditional branch
    with its taken target and fall-through (pc + 8), and the (branch, next pc) edges seen"""
    from unicorn import UC_HOOK_CODE
    st = {'fn': [], 'edges': set()}
    syms = {}
    for s in emu.elf.get_section_by_name('.symtab').iter_symbols():
        if s['st_info']['type'] == 'STT_FUNC' and s.name in names:
            syms[s.name] = s['st_size']
    for n in names:
        if n not in syms or n not in emu.symaddr:
            print('t33_binoracle: --cover %s not found' % n); continue
        lo = emu.symaddr[n]; hi = lo + syms[n]; br = {}
        code = emu.read(lo, hi - lo)
        for o in range(0, hi - lo, 4):
            tg = _cond_branch(struct.unpack_from('<I', code, o)[0], lo + o)
            if tg is not None:
                br[lo + o] = tg
        st['fn'].append((n, lo, br))
        prev = [0, 0]                       # the last two pcs inside the function

        def h(uc, addr, size, ud, br=br, prev=prev):
            p2, p1 = prev
            if p2 in br and p1 == p2 + 4:   # branch, its delay slot, now the next pc
                st['edges'].add((p2, addr))
            elif p1 in br and addr == p1 + 8:   # a branch-likely not taken: delay slot annulled
                st['edges'].add((p1, addr))
            prev[0], prev[1] = p1, addr
        emu.uc.hook_add(UC_HOOK_CODE, h, begin=lo, end=hi - 1)
    return st


def cover_report(st):
    for n, lo, br in st['fn']:
        seen = sum(((b, t) in st['edges']) + ((b, b + 8) in st['edges']) for b, t in br.items())
        miss = sorted('+%#x%s' % (b - lo, d) for b, t in br.items() for d, x in (('T', t), ('F', b + 8)) if (b, x) not in st['edges'])
        print('coverage %s: %d/%d branch directions (%.1f %%)%s' % (n, seen, 2 * len(br), 100.0 * seen / max(1, 2 * len(br)),
              (' missing ' + ' '.join(miss if os.environ.get('BINORACLE_COVER_ALL') else miss[:12]) + (' ..' if len(miss) > 12 and not os.environ.get('BINORACLE_COVER_ALL') else '')) if miss else ''))


if __name__ == '__main__':
    sys.exit(main())
