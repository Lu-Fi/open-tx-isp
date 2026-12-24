#!/usr/bin/env python3
"""mutate_insn.py -- single-instruction mutants of one function of OUR object inside a running KoEmu oracle.

    from mutate_insn import mutate_run
    killed, alive, crashed = mutate_run(emu, "function", k, rnd, differs)

Mutants: an I-type immediate + 1 (addiu slti sltiu andi ori lui) or beq <-> bne.  `differs()` runs the oracle cases
and returns True when ours no longer equals the vendor.  Every mutant runs in a forked child, so a mutant that makes
the emulator itself crash cannot take the oracle down; such a mutant is reported as crashed, not as killed.
"""
import os, struct


def sites(e, fn):
    sym = [s for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]; a0 = e.symaddr[fn]; out = []
    for a in range(a0, a0 + sym["st_size"], 4):
        w = struct.unpack("<I", e.read(a, 4))[0]; op = w >> 26
        if op in (4, 5): out.append((a, w ^ (1 << 26)))
        elif op in (9, 10, 11, 12, 13, 15) and w: out.append((a, (w & ~0xffff) | ((w + 1) & 0xffff)))
    return out


def mutate_run(e, fn, k, rnd, differs):
    ms = sites(e, fn); rnd.shuffle(ms); ms = ms[:k] if k < len(ms) else ms; killed = 0; alive = []; crashed = []
    for ad, new in ms:
        pid = os.fork()
        if pid == 0:
            try:
                e.write(ad, struct.pack("<I", new)); e.uc.ctl_remove_cache(ad, ad + 4); r = 1 if differs() else 0
            except BaseException:
                r = 2
            os._exit(r)
        st = os.waitpid(pid, 0)[1]; name = "+%x" % (ad - e.symaddr[fn])
        if os.WIFEXITED(st) and os.WEXITSTATUS(st) == 1: killed += 1
        elif os.WIFEXITED(st) and os.WEXITSTATUS(st) == 0: alive.append(name)
        else: crashed.append(name)
    return killed, len(ms), alive, crashed


def report(fn, res):
    """prints the mutant line; True when at most a fifth of the mutants that ran to the end survived (survivors are
    expected: log-only code, addresses, paths the vendor cannot reach either; name them in the commit)"""
    killed, n, alive, crashed = res
    print("mutants %s: %d of %d killed; alive: %s; emulator crash: %s" % (fn, killed, n, " ".join(alive) or "-", " ".join(crashed) or "-"))
    print("mutant class %s: %s" % (fn, mutant_class(fn, killed, alive)))
    return len(alive) * 5 <= max(killed + len(alive), 1) and killed > 0


def mutant_class(fn, killed, alive, path=None):
    """openimp #1943 (user 2026-12-24, strict two-class rule): PROVEN only if a mutant died and every survivor is listed
    in mutant_equivalent.tsv (soc '*' or any, function, '+offset', reason); a pass of report() that needs its 20 %
    tolerance is WEAK (the check still passes; proof-gap / matrix do not count it as proven)"""
    eq = set()
    try:
        for ln in open(path or os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mutant_equivalent.tsv'), errors='replace'):
            c = ln.rstrip('\n').split('\t')
            if not ln.startswith('#') and len(c) >= 4 and c[1] == fn and c[3].strip():
                eq.add(c[2].strip())
    except OSError:
        pass
    left = [x for x in alive if x not in eq]
    return 'PROVEN' if killed > 0 and not left else 'WEAK (%d alive mutant(s) not EQUIVALENT: %s)' % (len(left), ' '.join(left)) if killed > 0 else 'WEAK (no mutant killed)'
