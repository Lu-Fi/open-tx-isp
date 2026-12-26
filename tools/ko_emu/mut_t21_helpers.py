#!/usr/bin/env python3
"""mut_t21_helpers.py VENDOR_T21_KO OUR_NOINL_O [--n 12] [--jobs 6]   (openimp #539)

Do the vendor oracles of the parents run the split-out T21 helpers?  Every single-instruction mutant (mutate_insn.py:
immediate + 1, beq <-> bne; instructions with a relocation left out, they form addresses) of each helper is written into
a copy of our no-inline object and must make the oracle of its parent fail.  First the unchanged object must pass.
Every survivor is red.
The two id predicates (*_noop) are run over all ids of the control id windows first: a mutant counts as equivalent only
when it answers every id that the parent hands on (= no case label of the parent) with the same truth value; else the
oracle runs on the first such id and must fail.  No list of exempted places.
"""
import argparse, concurrent.futures, os, re, struct, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_V0

HELPERS = (("t21_s_ctrl_core", "oracle_t21_s_ctrl.py"), ("t21_s_ctrl_noop", "oracle_t21_s_ctrl.py"), ("t21_g_ctrl_noop", "oracle_t21_g_ctrl.py"),
           ("t21_sensor_forward_ioctl", "oracle_t21_sensor_ioctl.py"))


def sites(e, name):
    sym = [s for s in e.get_section_by_name(".symtab").iter_symbols() if s.name == name and s["st_info"]["type"] == "STT_FUNC"]
    if len(sym) != 1: sys.exit("mut_t21_helpers: %d symbols %s in the object" % (len(sym), name))
    sym = sym[0]; sec = e.get_section(sym["st_shndx"]); d = sec.data(); rel = set(); out = []
    for r in e.iter_sections():
        if isinstance(r, RelocationSection) and r["sh_info"] == sym["st_shndx"]: rel |= {x["r_offset"] for x in r.iter_relocations()}
    for a in range(sym["st_value"], sym["st_value"] + sym["st_size"], 4):
        w = struct.unpack_from("<I", d, a)[0]; op = w >> 26
        if a in rel: continue
        if op in (4, 5): m = w ^ (1 << 26)
        elif op in (9, 10, 11, 12, 13, 14, 15, 35, 36, 37, 40, 41, 43) and w: m = (w & ~0xffff) | ((w + (4 if op in (35, 43) else 1)) & 0xffff)
        else: continue
        out.append((a - sym["st_value"], sec["sh_offset"] + a, m))
    return out


PARENT = {"t21_s_ctrl_noop": "L_apical_isp_core_ops_s_ctrl", "t21_g_ctrl_noop": "L_apical_isp_core_ops_g_ctrl"}
IDS = sorted({0x8000000 + i for i in range(0x200)} | {b + i for b in (0x9808f0, 0x9a08f0) for i in range(0x50)} | {(1 << k) + d & 0xffffffff for k in range(32) for d in (-1, 0, 1)})


def labels(parent):
    """case labels of the parent's switch (tx_isp_t21_adr_oem.inc)"""
    src = open(os.path.join(H, "../../driver/t21/tx_isp_t21_adr_oem.inc")).read()
    m = re.search(r"^static uint64_t %s\([^;{]*\)\n\{\n(.*?)^\}" % parent, src, re.S | re.M); out = set()
    if not m: sys.exit("mut_t21_helpers: %s not found in the source" % parent)
    for lo, hi in re.findall(r"\bcase (0x[0-9a-f]+)(?: \.\.\. (0x[0-9a-f]+))?:", m.group(1)): out |= set(range(int(lo, 16), int(hi or lo, 16) + 1))
    if len(out) < 20: sys.exit("mut_t21_helpers: only %d case labels in %s" % (len(out), parent))
    return out


class Pred:
    """one id predicate of our object in the emulator"""
    def __init__(self, path, name):
        self.e = KoEmu(path, max_insns=2000); self.va = self.e.symaddr[name]; self.name = name; self.ids = [i for i in IDS if i not in labels(PARENT[name])]; self.ref = list(self.all())
        if not 10 < sum(self.ref) < len(self.ref) // 10: sys.exit("mut_t21_helpers: %s accepts %d of %d ids" % (name, sum(self.ref), len(self.ref)))
    def all(self):
        for i in self.ids:
            r = self.e.call(self.name, i); yield None if r.stop is not None else bool(self.e.get_reg(UC_MIPS_REG_V0))
    def differs(self, off, w):
        """first id the mutant answers differently, else None"""
        old = self.e.read(self.va + off, 4); self.e.write(self.va + off, struct.pack("<I", w)); self.e.uc.ctl_remove_cache(self.va, self.va + 0x400)
        d = next((i for i, x, y in zip(self.ids, self.ref, self.all()) if x != y), None)
        self.e.write(self.va + off, old); self.e.uc.ctl_remove_cache(self.va, self.va + 0x400); return d


def run(a, script, path, only=None):
    r = subprocess.run([sys.executable, os.path.join(H, script), a.vendor, path, "--n", str(a.n if "sensor" not in script else a.n * 40)] + (["--only", hex(only)] if only is not None else []), capture_output=True, text=True, timeout=1800)
    return r.returncode, r.stdout.strip().split("\n")[-1][:150]


def mutant(a, blob, t):
    name, script, off, pos, w, only = t; b = bytearray(blob); struct.pack_into("<I", b, pos, w)
    with tempfile.NamedTemporaryFile(suffix=".o") as f:
        f.write(b); f.flush(); return name, off, run(a, script, f.name, only)[0] != 0


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=12); ap.add_argument("--jobs", type=int, default=6)
    a = ap.parse_args(); blob = open(a.ours, "rb").read(); e = ELFFile(open(a.ours, "rb")); todo = []
    for script in sorted({s for _, s in HELPERS}):
        rc, last = run(a, script, a.ours); print("mut_t21_helpers: %s unchanged object: %s" % (script, last))
        if rc: sys.exit("mut_t21_helpers: %s fails on the unchanged object" % script)
    eq = {}
    for name, script in HELPERS:
        p = Pred(a.ours, name) if name in PARENT else None
        for s in sites(e, name):
            d = p.differs(s[0], s[2]) if p else None
            if p and d is None: eq.setdefault(name, []).append("+%#x" % s[0]); continue
            todo.append((name, script) + s + (d,))
    alive = []; n = {}
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for name, off, dead in ex.map(lambda t: mutant(a, blob, t), todo):
            k = n.setdefault(name, [0, 0]); k[1] += 1; k[0] += dead
            if not dead: alive.append("%s+%#x" % (name, off))
    for name, (k, t) in n.items():
        print("mut_t21_helpers: %s %d/%d mutants killed%s" % (name, k, t, "; same answer for every id handed on: " + " ".join(eq[name]) if name in eq else ""))
    if len(n) != len(HELPERS): sys.exit("mut_t21_helpers: a helper without a mutant")
    if alive: sys.exit("mut_t21_helpers: alive: " + " ".join(alive))


if __name__ == "__main__":
    main()
