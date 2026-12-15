#!/usr/bin/env python3
"""emu_prof.py - instructions per function for a KoEmu run (host-side profile of vendor code against ours).

    p = Prof(emu, funcs(path_of_the_object, emu))      # counts from now on
    p.c                                                # Counter: function name -> instructions
phases: optional (function name, [(offset, label), ...]) to split one function by address ranges.
"""
import bisect, collections
from unicorn import UC_HOOK_CODE
from elftools.elf.elffile import ELFFile


def funcs(path, emu):
    """sorted (address in the emulation, size, name) of the function symbols of an object"""
    out = []
    with open(path, "rb") as f:
        for s in ELFFile(f).get_section_by_name(".symtab").iter_symbols():
            if s["st_info"]["type"] == "STT_FUNC" and s["st_size"] and s.name in emu.symaddr:
                out.append((emu.symaddr[s.name], s["st_size"], s.name))
    return sorted(out)


class Prof:
    def __init__(self, emu, fl, phases=None):
        self.c = collections.Counter(); self.st = [x[0] for x in fl]; self.fl = fl; self.ph = phases
        self.cache = {}
        emu.uc.hook_add(UC_HOOK_CODE, self.hook)

    def name(self, addr):
        i = bisect.bisect_right(self.st, addr) - 1
        if i < 0 or addr >= self.fl[i][0] + self.fl[i][1]:
            return "?"
        n = self.fl[i][2]
        if self.ph and n == self.ph[0]:
            o = addr - self.fl[i][0]
            n = [p[1] for p in self.ph[1] if p[0] <= o][-1]
        return n

    def hook(self, uc, addr, size, ud):
        n = self.cache.get(addr)
        if n is None:
            n = self.cache[addr] = self.name(addr)
        self.c[n] += 1

    def table(self, per, top=22):
        return ["  %-44s %9d" % (n, c // max(1, per)) for n, c in self.c.most_common(top)]
