#!/usr/bin/env python3
"""oracle_t41_ae_limits_539r.py VENDOR_T41_KO OUR_T41_O [--n 400] [--seed 41] [--show K] [--mutate K]

The five vendor functions tisp_ae_init runs to set up exposure limits, the exposure list and the statistics grid
(tisp_ae_sensor_par_ctrls_update, tisp_ae_short_sensor_par_ctrls_update, tisp_ae_init_par_calc, tisp_ae_par_calc,
tisp_ae_set_hardware_param of tx-isp-t41.ko) against the C tisp_ae_init calls since openimp #1709 (t41ae_sensor_par_ctrls_update,
t41ae_short_sensor_par_ctrls_update, t41ae_par_calc, t41ae_fps_calc_max_exp of driver/t41/tx_isp_t41_ae_c.inc and
tisp_ae_init_par_calc, tisp_ae_set_hardware_param of tx_isp_t41_recovered.c) in Unicorn.
OUR_T41_O: tx_isp_t41_recovered.o + tx_isp_t41_math.o (ld -r), built with the Kbuild flags plus -fno-inline, so the
static functions are callable symbols.
State per case: channel 0/1; the AE parameter block, the AE state block, the AE cache block, sensor_ctrl_main and
tisp_par_info, all random (small values in part of the cases, so equal neighbours in the exposure list and every
clamp branch occur); the fixed-point shift is 0..31, frame rates and list times are not 0 (the vendor divides
without a check, ours answers 0 with a guard note); cases in which the vendor still divides by 0 are dropped.  All helpers run as real code on both sides.
The vendor gets sensor_ctrl_main by value (a1..a3 + stack) as its callers pass it; ours reads it in place.
tisp_ae_set_hardware_param (the statistics grid registers): system_reg_write is trapped on both sides and the ordered
(register, value) list compared; grid counts are 0..15 (ours stops at the 15 entries of the step tables, the vendor
writes on).
Compared: every byte of the data region after the call.  Not compared: the return value (vendor: void / 0).
Coverage: all vendor instructions of the five functions must have run, except the two isp_printf warnings of
tisp_ae_sensor_par_ctrls_update about a frame-rate numerator of 0 when --no-zero-fps is given.
Nothing of the vendor module is stored here.
--old: OUR_T41_O is an object from before the change (the three functions under their vendor names, channel only).
--mutate K (1..12): the case data handed to OUR side is changed at one input the functions must honour; every
mutant has to show mismatches (self-test of the comparison).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

KVA = 0x81000000; KSZ = 0x6000; M = 0xffffffff
PAR, STATE, CACHE, INFO, SC, PI = 0, 0x1000, 0x4000, 0x5000, 0x5100, 0x5400
SC_SZ, PI_SZ = 424, 320
FNS = (("tisp_ae_sensor_par_ctrls_update", "t41ae_sensor_par_ctrls_update", True),
       ("tisp_ae_short_sensor_par_ctrls_update", "t41ae_short_sensor_par_ctrls_update", True),
       ("tisp_ae_par_calc", "t41ae_par_calc", False),
       ("tisp_ae_init_par_calc", "tisp_ae_init_par_calc", False),
       ("tisp_ae_set_hardware_param", "tisp_ae_set_hardware_param", False))


class Side:
    def __init__(self, path, vendor, old=False):
        self.old = old; self.e = e = KoEmu(path, max_insns=2_000_000); e._regions = lambda: []; self.vendor = vendor
        def sym(*names):
            for n in names:
                if n in e.symaddr: return e.symaddr[n]
            sys.exit("%s: no symbol %s" % (path, names[0]))
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.hle["isp_printf"] = lambda e_: 0; self.notes = 0
        e.hle["printk"] = lambda e_: self.note()          # ours: the divide-by-zero guard note
        e.hle["system_reg_write"] = lambda e_: self.regw()
        if "system_reg_write" in e.symaddr: e.stubname[e.symaddr["system_reg_write"]] = "system_reg_write"
        if "isp_printf" in e.symaddr: e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
        size = {s.name: s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s["st_info"]["type"] == "STT_FUNC"}
        self.fn = [(sym(v if vendor or old else o), size[v if vendor or old else o]) for v, o, _ in FNS]
        self.sc = sym("sensor_ctrl_main", "sensor_ctrl_main_storage"); self.pi = sym("tisp_par_info", "tisp_par_info_storage")
        if vendor:
            base = lambda sec: [b for i, b in e.secbase.items() if e.secname[i] == sec][0]
            self.cache_tab = base(".rodata") + self.sec_off(".rodata"); self.info_tab = sym("ae_info")
        else:
            self.cache_tab = sym("ae_cache"); self.info_tab = sym("ae_info")
        self.seen = set(); self.div0 = 0
        if vendor:                                    # a vendor divide by 0 has no defined result on the CPU: such cases are dropped
            d = sym("fix_point_div_32"); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, s, ud: self.zero(), None, d, d)
        for va, sz in self.fn: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, s, ud: self.seen.add(ad), None, va, va + sz - 1)
    def note(self): self.notes += 1; return 0
    def regw(self): self.regs.append((self.e.get_reg(UC_MIPS_REG_A0), self.e.get_reg(UC_MIPS_REG_A1))); return 0
    def zero(self):
        if not self.e.get_reg(UC_MIPS_REG_A2): self.div0 += 1
    def sec_off(self, sec):
        """Addend of the first R_MIPS_HI16/LO16 pair against section sec inside the vendor tisp_ae_par_calc (cache pointer table)."""
        e = self.e; elf = e.elf; symtab = elf.get_section_by_name(".symtab"); text = [b for i, b in e.secbase.items() if e.secname[i] == ".text"][0]
        va, size = self.fn[2]; hi = None
        for r in sorted(elf.get_section_by_name(".rel.text").iter_relocations(), key=lambda r: r["r_offset"]):
            ad = text + r["r_offset"]
            if not va <= ad < va + size: continue
            s = symtab.get_symbol(r["r_info_sym"])
            if s["st_info"]["type"] != "STT_SECTION" or elf.get_section(s["st_shndx"]).name != sec: continue
            insn = struct.unpack("<I", elf.get_section_by_name(".text").data()[r["r_offset"]:r["r_offset"] + 4])[0]
            if r["r_info_type"] == 5: hi = insn & 0xffff
            elif r["r_info_type"] == 6 and hi is not None: return (hi << 16) + ((insn & 0xffff) ^ 0x8000) - 0x8000
        sys.exit("oracle: no %s relocation pair in the vendor tisp_ae_par_calc" % sec)
    def run(self, c, mem=None):
        e = self.e; mem = mem or c["mem"]; k = c["fn"]; self.regs = []
        e.write(KVA, mem); e.write(self.sc, mem[SC:SC + SC_SZ]); e.write(self.pi, mem[PI:PI + PI_SZ])
        e.write(self.cache_tab, struct.pack("<2I", KVA + CACHE, KVA + CACHE)); e.write(self.info_tab, struct.pack("<2I", KVA + INFO, KVA + INFO))
        if not FNS[k][2] or self.old: r = e.call(self.fn[k][0], c["ch"], 0)
        elif self.vendor:
            w = struct.unpack("<%dI" % (SC_SZ // 4), mem[SC:SC + SC_SZ]); r = e.call(self.fn[k][0], c["ch"], w[0], w[1], w[2], stack_args=w[3:])
        else: r = e.call(self.fn[k][0], c["ch"], self.sc)
        return (r.stop, e.read(KVA, KSZ) + repr(self.regs).encode(), self.notes)


def gen(rnd, n, zero_fps):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    rd = lambda off: struct.unpack("<I", mem[off:off + 4])[0]
    small = rnd.random() < 0.4; chan = ch([0, 0, 1]); sh = ch([0, 6, 8, 10, 10, 16, 16, 31, rnd.randrange(32)])
    if small:
        for off in range(CACHE + 600, CACHE + 940, 4): w(off, rnd.randrange(4))
        for off in range(PAR + 600, PAR + 848, 4): w(off, rnd.randrange(1, 4))
        for off in range(PAR + 440, PAR + 504, 4): w(off, rnd.randrange(2000))
        for off in range(SC, SC + SC_SZ, 4): w(off, rnd.randrange(2000))
    if rnd.random() < 0.15:                           # exposure list rising up to its last two entries, which are equal
        sh = rnd.randrange(1, 9); w(CACHE + 608, 5); w(CACHE + 612, 100 << sh); w(CACHE + 620, 1 << sh)
        for i in range(15):
            w(PAR + 600 + 16 * i, 1000); w(PAR + 604 + 16 * i, min(i + 1, 14) << sh); w(PAR + 608 + 16 * i, 1 << sh)
    w(INFO, KVA + PAR); w(INFO + 4, KVA + STATE); w(INFO + 8, KVA + STATE); w(INFO + 12, ch([0, 1]))
    w(PAR + 1728, sh)
    for off in (1802, 1806):                          # statistics grid: at most 15 columns / rows (the step tables' size)
        mem[PAR + off:PAR + off + 2] = struct.pack("<H", rnd.randrange(16))
    if rnd.random() < 0.5: mem[PAR + 1810:PAR + 1812] = struct.pack("<H", rnd.randrange(400))
    w(PAR + 1732, ch([0, 0, 1, rnd.getrandbits(32)])); w(PAR + 1736, ch([0, 0, 0, 1, rnd.getrandbits(32)]))
    mem[PAR + 1224:PAR + 1226] = struct.pack("<H", ch([0, 1, 1, rnd.randrange(65536)]))
    for off in range(PAR + 1242, PAR + 1258): mem[off] = ch([0, 1, 1, 1, rnd.randrange(256)])
    nz = lambda off, mask: w(off, rd(off) | (1 << rnd.randrange(mask))) if not rd(off) << sh & M else None
    # divisors of the functions: frame-rate denominators (low half), list times, frame lines * frame rate
    for i in range(15):
        if rnd.random() < 0.7: w(PAR + 600 + 16 * i, rnd.randrange(1, 1 << rnd.randrange(1, 20)))   # microseconds below a second: a frame rate above 0
        nz(PAR + 600 + 16 * i, max(1, 32 - sh))
    for base in (PI, PI + 160):
        for off in (48, 52, 56):
            v = rd(base + off); lo = (v & 0xffff) or 1; hi = v >> 16
            if zero_fps and rnd.random() < 0.15: hi = 0          # numerator 0: the vendor's two warnings
            elif not zero_fps and not (hi << sh) & M: hi = 1 if sh < 31 else 2
            if not (lo << sh) & M: lo = 1
            w(base + off, hi << 16 | lo)
    v = rd(PAR + 1664); lo = (v & 0xffff) or 1; hi = (v >> 16) or 1
    if not (lo << sh) & M: lo = 1
    if not (hi << sh) & M: hi = 1
    w(PAR + 1664, hi << 16 | lo)
    return {"ch": chan, "fn": n % len(FNS), "mem": bytes(mem), "sh": sh}


MUT = ((0, SC + 48), (0, PAR + 1732), (0, PI + 52), (1, SC + 92), (1, PAR + 1224), (1, PAR + 476), (2, CACHE + 1260), (2, PAR + 600 + 16 * 14), (2, CACHE + 620), (3, STATE + 8688), (4, PAR + 1812), (4, STATE + 8548))


def mutated(c, k):
    """Case data for our side with one input of function MUT[k-1][0] changed."""
    fn, off = MUT[k - 1]; m = bytearray(c["mem"])
    if c["fn"] != fn: return None
    if c["ch"] and SC <= off < SC + SC_SZ: off += 108
    if c["ch"] and PI <= off: off += 160
    if off == PAR + 1732: m[off:off + 4] = struct.pack("<I", 0 if m[off:off + 4] == struct.pack("<I", 1) else 1)
    elif off == PAR + 1224: m[off:off + 2] = struct.pack("<H", 0 if m[off:off + 2] == b"\1\0" else 1)
    else: m[off + 1] ^= 0x5a
    return bytes(m)


def name(o):
    for nm, b in (("parinfo", PI), ("sensor_ctrl", SC), ("info", INFO), ("cache", CACHE), ("state", STATE), ("par", PAR)):
        if o >= b: return "%s+%d" % (nm, o - b)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400, help="cases per function"); ap.add_argument("--seed", type=int, default=41)
    ap.add_argument("--show", type=int, default=4); ap.add_argument("--mutate", type=int, default=0); ap.add_argument("--no-zero-fps", action="store_true"); ap.add_argument("--old", action="store_true")
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False, a.old); bad = [0] * len(FNS); kinds = {}; ran = 0; vstop = 0; guard = 0
    for n in range(a.n * len(FNS)):
        c = gen(rnd, n, not a.no_zero_fps); mem = None
        if a.mutate:
            mem = mutated(c, a.mutate)
            if mem is None: continue
        O.notes = 0; V.div0 = 0; rv = V.run(c)
        if V.div0: guard += 1; continue              # a divisor was 0 in the vendor run: not compared
        ro = O.run(c, mem); ran += 1
        if rv[0] is not None:
            vstop += 1
            if vstop <= 2: print("case %d %s: the vendor function stopped (%s), case dropped" % (n, FNS[c["fn"]][0], rv[0]))
            continue
        x, y = rv[1], ro[1]
        if a.mutate: off = MUT[a.mutate - 1][1] & ~3; lo, hi = (off, off + 4) if off < SC else (SC, KSZ); x = x[:lo] + x[hi:]; y = y[:lo] + y[hi:]
        if ro[0] is not None or x != y:
            bad[c["fn"]] += 1
            if a.mutate: continue
            offs = sorted({i & ~3 for i in range(KSZ) if x[i] != y[i]})
            if x[KSZ:] != y[KSZ:]:
                kinds["regs"] = kinds.get("regs", 0) + 1
                if sum(bad) <= a.show: print("case %d: register writes: vendor %s ours %s" % (n, x[KSZ:].decode()[:300], y[KSZ:].decode()[:300]))
            for o in offs: kinds[name(o)] = kinds.get(name(o), 0) + 1
            if sum(bad) <= a.show:
                o = offs[0] if offs else 0
                print("case %d %s ch %d shift %d: %s%d words differ, first %s: vendor %#x ours %#x" % (n, FNS[c["fn"]][0], c["ch"], c["sh"],
                      "ours stopped: %s; " % ro[0] if ro[0] is not None else "", len(offs), name(o), struct.unpack("<I", x[o:o + 4])[0], struct.unpack("<I", y[o:o + 4])[0]))
    if a.mutate:
        print("oracle_t41_ae_limits_539r: mutant %d (%s, %s): %d of %d cases differ (%s)" % (a.mutate, FNS[MUT[a.mutate - 1][0]][0], name(MUT[a.mutate - 1][1]), sum(bad), ran, "dies" if sum(bad) else "SURVIVES"))
        sys.exit(0 if sum(bad) else 1)
    miss = []; tot = 0
    for (va, sz), (vn, _, _) in zip(V.fn, FNS):
        tot += sz // 4; miss += ["%s+%x" % (vn[8:], x - va) for x in range(va, va + sz, 4) if x not in V.seen]
    print("oracle_t41_ae_limits_539r: %d cases per function, mismatches %s (%s); %d cases with a zero divisor dropped; vendor stopped in %d cases; vendor insns run %d/%d; never run: %s" % (a.n,
          "/".join(map(str, bad)), " ".join("%s:%d" % kv for kv in sorted(kinds.items())[:12]) or "-", guard, vstop, tot - len(miss), tot, " ".join(miss[:16]) or "-"))
    sys.exit(1 if sum(bad) or miss or vstop else 0)


if __name__ == "__main__":
    main()
