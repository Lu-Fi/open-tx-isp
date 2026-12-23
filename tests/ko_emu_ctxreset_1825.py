#!/usr/bin/env python3
# ko_emu_ctxreset_1825.py (Lu-Fi/openimp #1825): after a run that faults INSIDE a branch delay slot, the next call in
# the same Unicorn instance must run for real.  Without a context reset Unicorn keeps the "branch pending" state: the
# first instruction of the next function runs as that delay slot and control goes to the OLD branch target.
# Engines: tools/ko_emu/ko_emu.py KoEmu.call, optdiff.py Inst.run_raw, oracle_t41_vae_direct_1480.py kcall,
# tests/t20_fw/vdiff/emu.py Machine.call.  Self-contained: builds a tiny MIPS ELF object, no vendor input.
# --elf OUT KIND writes the tiny object only (f_fault: fault KIND in a delay slot, f_ref: a0 + 2).
# Prints one line per engine and "ko_emu_ctxreset_1825: N ok, M bad"; rc 1 if any engine reused stale state.
import os, struct, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "ko_emu")); sys.path.insert(0, os.path.join(HERE, "t20_fw", "vdiff"))
from unicorn import Uc, UcError, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN

NOP, JR = 0, 0x03e00008
B2 = 0x10000002                         # b +2: target = slot + 8 (the "jr ra" below)
# delay-slot faults: break, unmapped lw, unaligned lw (a0 picks the address)
TRAPS = {"break": (0x0000000d, 0x10), "lw unmapped": (0x8c820000, 0x7ff00010), "lw unaligned": (0x8c820001, 0x7000)}
REF = [0x24820001, 0x24420001, JR, NOP]  # f_ref: v0 = a0 + 2 (phantom run: a0 + 1)


def text(trap):
    t = [B2, trap, NOP, JR, NOP, NOP, NOP, NOP] + REF
    return struct.pack("<%dI" % len(t), *t)


def elf(path, trap):
    code = text(trap)
    strtab = b"\0f_fault\0f_ref\0"
    shstr = b"\0.text\0.symtab\0.strtab\0.shstrtab\0"
    sym = lambda n, v, sz, info, sh: struct.pack("<IIIBBH", n, v, sz, info, 0, sh)
    symtab = sym(0, 0, 0, 0, 0) + sym(1, 0, 0x20, 0x12, 1) + sym(9, 0x20, 0x10, 0x12, 1)   # GLOBAL FUNC in .text
    body = code + symtab + strtab + shstr
    off_t = 52; off_s = off_t + len(code); off_str = off_s + len(symtab); off_sh = off_str + len(strtab)
    shoff = (off_sh + len(shstr) + 3) & ~3
    sh = lambda n, t, fl, off, sz, link, info, al, es: struct.pack("<10I", n, t, fl, 0, off, sz, link, info, al, es)
    shdrs = (sh(0, 0, 0, 0, 0, 0, 0, 0, 0) + sh(1, 1, 6, off_t, len(code), 0, 0, 16, 0)
             + sh(7, 2, 0, off_s, len(symtab), 3, 1, 4, 16) + sh(15, 3, 0, off_str, len(strtab), 0, 0, 1, 0)
             + sh(23, 3, 0, off_sh, len(shstr), 0, 0, 1, 0))
    hdr = (b"\x7fELF\x01\x01\x01" + bytes(9) + struct.pack("<HHIIIIIHHHHHH", 1, 8, 1, 0, 0, shoff, 0x1000, 52, 0, 0, 40, 5, 4))
    with open(path, "wb") as f: f.write(hdr + body + bytes(shoff - 52 - len(body)) + shdrs)


def koemu(path):
    import ko_emu
    e = ko_emu.KoEmu(path, max_insns=3000)
    g = e.call("f_ref", 5); f = e.call("f_fault", TA); x = e.call("f_ref", 5)
    return (g.v0, g.stop), f.stop, (x.v0, x.stop)


def optdiff(path):
    import optdiff
    i = optdiff.Inst(path, 3000)
    run = lambda n, a: (i.run_raw(i.funcs[n], (a, 0, 0, 0), (), 0, 3000), i.stop)
    g = run("f_ref", 5); f = run("f_fault", TA)[1]; x = run("f_ref", 5)
    return g, f, x


def vae(path):
    import oracle_t41_vae_direct_1480 as V
    e = V.K0Emu(path, hooks=False); e.setup_k0(None); e.max_insns = 3000
    run = lambda n, a: (lambda r: (r[0], r[3]))(e.kcall(n, a))
    g = run("f_ref", 5); f = run("f_fault", TA)[1]; x = run("f_ref", 5)
    return g, f, x


def t20(path):
    import emu
    m = emu.Machine.__new__(emu.Machine)
    uc = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 + UC_MODE_LITTLE_ENDIAN)
    code = 0x00400000; uc.mem_map(code, 0x1000); uc.mem_write(code, text(TRAP)); uc.mem_map(emu.RET, 0x1000)
    uc.mem_map(emu.STACK, emu.STACK_SIZE)
    m.uc = uc; m.fault = None; m.entry_hooks = {}; m.where = lambda a: "%#x" % a
    m._ctx0 = uc.context_save()          # what _build_uc does (#1825); absent before the fix -> AttributeError = bad
    run = lambda a, x: (m.call(a, (x,), maxins=3000)[0], m.fault)
    g = run(code + 0x20, 5); f = run(code, TA)[1]; x = run(code + 0x20, 5)
    return g, f, x


if len(sys.argv) == 4 and sys.argv[1] == "--elf":         # tiny object for other guards: --elf OUT break|lw-unmapped|lw-unaligned
    elf(sys.argv[2], TRAPS[sys.argv[3].replace("-", " ")][0]); sys.exit(0)
ENGINES = (("ko_emu", koemu), ("optdiff", optdiff), ("vae_direct_1480", vae), ("t20_vdiff", t20))
if len(sys.argv) == 3 and sys.argv[1] == "--engine":      # one engine per process: optdiff rebinds ko_emu.BASE
    ok = bad = 0
    d = tempfile.mkdtemp(prefix="ctx1825.")
    for tk, (TRAP, TA) in TRAPS.items():
        p = os.path.join(d, "o.o"); elf(p, TRAP)
        try:
            g, f, x = dict(ENGINES)[sys.argv[2]](p)
            good = g[0] == 7 and g[1] is None and f is not None and x == g
            why = "first %r, fault %r, after fault %r" % (g, f, x)
        except Exception as ex:          # e.g. a missing pristine context
            good = False; why = "%s: %s" % (type(ex).__name__, ex)
        ok += good; bad += not good
        print("%-16s %-13s %s  %s" % (sys.argv[2], tk, "ok " if good else "BAD", why))
    os.unlink(os.path.join(d, "o.o")); os.rmdir(d)
    sys.exit(1 if bad else 0)
import subprocess
nbad = 0
for name, _ in ENGINES:
    r = subprocess.run([sys.executable, os.path.abspath(__file__), "--engine", name], capture_output=True, text=True)
    sys.stdout.write(r.stdout + r.stderr[-400:]); nbad += r.returncode != 0
print("ko_emu_ctxreset_1825: %d engines ok, %d bad" % (len(ENGINES) - nbad, nbad))
sys.exit(1 if nbad else 0)
