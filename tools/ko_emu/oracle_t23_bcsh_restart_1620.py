#!/usr/bin/env python3
"""oracle_t23_bcsh_restart_1620.py VENDOR_T23_KO OUR_T23_CORE_O [BIN...] [--n 300] [--seed 1620] [--random 4]

openimp #1620: T23 BCSH across a re-init (streamer restart), vendor vs ours in Unicorn.  Both run
tiziano_bcsh_init / tisp_bcsh_ev_update(ev, 0) / tisp_bcsh_ct_update(ct, 0).  Each case loads a random tuning bank
into the tparams array (+0x28258, the BCSH block read by tiziano_bcsh_params_refresh) and runs an init plus 12 random steps:
EV update (the same EV, small moves around the 40 gate, jumps), CT update (around the 32 gate, jumps), re-init.
Equal must be, after every step: the EV / CT state (vendor BCSH_ev / BCSH_ct, ours regtrace_t23_bcsh_ev / _ct),
the gate block (vendor BCSH_real +0 / +4 / +12, ours BCSH_real / t23_bcsh_prev_ev / t23_bcsh_prev_ct), every
BCSH value table both modules name alike (pointer slots excluded), the system_reg_write log and a clean stop.  The OEM init only loads
BCSH_ev / BCSH_ct (0x271fc / 0x27220); the pre-#1620 init reset them to 1436 << 10 / 3187.
#1621: the register log is compared from the first init on (lut_parameter clip sources, the EV fade of 0x8050 and the
Tccm_RGBYUV products and hue rotation); random banks get a clip0 control block in half of the cases, every case a
random user hue; --strict-lut is accepted for old command lines and is always on.
OUR_T23_CORE_O = tx_isp_t23_core.o of the tree (tests/t23_core_o.sh).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from elftools.elf.elffile import ELFFile
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("bins", nargs="*")
ap.add_argument("--random", type=int, default=4, help="every Nth case a random bank (0 = never)")
ap.add_argument("--strict-lut", action="store_true", help="kept for old command lines: always strict since #1621")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1620)
a = ap.parse_args()
BANK_OFF, BANK_LEN = 0x28258, 0x418
LOG = []
# trapped callees keep v1 (GCC holds the system_reg_write address in v1 across the calls)
HLE = {n: (lambda e: (0, e.get_reg(UC_MIPS_REG_V1))) for n in ("isp_printf", "printk")}
HLE["system_reg_write"] = lambda e: (LOG.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))), 0,
                                     e.get_reg(UC_MIPS_REG_V1))[1:]
def _q(e): return e.get_reg(UC_MIPS_REG_A0) | e.get_reg(UC_MIPS_REG_A1) << 32
def _ret64(e, v): return (v & 0xffffffff, (v >> 32) & 0xffffffff)
def div64_u64(e):
    d = e.get_reg(UC_MIPS_REG_A2) | e.get_reg(UC_MIPS_REG_A3) << 32
    return _ret64(e, _q(e) // d if d else 0)
def div64_32(e):                                # kernel __div64_32(u64 *n, u32 base): *n /= base, returns the remainder
    p, b = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1); n = struct.unpack("<Q", e.read(p, 8))[0]
    if not b: return 0
    e.write(p, struct.pack("<Q", n // b)); return n % b
HLE.update(div64_u64=div64_u64, __div64_32=div64_32)
V = KoEmu(a.vendor, hle=HLE)
# the math leaves live in another unit of ours (tx_isp_t23_math.c): run the vendor's copies for both sides,
# so only the BCSH glue is compared
MATH = ("fix_point_mult2_32", "fix_point_div_32", "tisp_log2_fixed_to_fixed", "tisp_math_exp2", "tisp_simple_intp")
def via_vendor(name):
    def f(e):
        args = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        r = V.call(name, *args)
        if r.stop: sys.exit("oracle_t23_bcsh_restart_1620: vendor %s stopped: %s" % (name, r.stop))
        return (r.v0, r.v1)
    return f
O = KoEmu(a.ours, hle=dict(HLE, **{n: via_vendor(n) for n in MATH}))
for e in (V, O):                                # register writes are logged, not done
    if "system_reg_write" in e.symaddr: e.stubname[e.symaddr["system_reg_write"]] = "system_reg_write"

def objsyms(path):
    out = {}
    with open(path, "rb") as f:
        for s in ELFFile(f).get_section_by_name(".symtab").iter_symbols():
            if s["st_info"]["type"] == "STT_OBJECT" and s["st_size"]:
                out.setdefault(s.name, s["st_size"])
    return out
vs, os_ = objsyms(a.vendor), objsyms(a.ours)
PTRS = {"tparams"}                              # the input bank (written per case)
TABLES = sorted(n for n in vs if n in os_ and ("bcsh" in n.lower()) and not n.endswith("_now")
                and n not in PTRS and n not in ("BCSH_ev", "BCSH_ct", "BCSH_real", "bcsh_ctrl") and vs[n] == os_[n])
def prev_sym(base):                             # ours: t23_bcsh_prev_*; the pre-#1620 tree had function statics
    for k in O.symaddr:
        if k == "t23_bcsh_prev_" + base or k.startswith("previous_%s." % base): return O.symaddr[k]
    sys.exit("oracle_t23_bcsh_restart_1620: no prev %s symbol in %s" % (base, a.ours))
PEV, PCT = prev_sym("ev"), prev_sym("ct")
u32 = lambda e, ad: struct.unpack("<I", e.read(ad, 4))[0]
def state(e):
    if e is V:
        r = V.symaddr["BCSH_real"]
        g = (u32(V, V.symaddr["BCSH_ev"]), u32(V, V.symaddr["BCSH_ct"]), u32(V, r), u32(V, r + 4), u32(V, r + 12))
    else:
        g = (u32(O, O.symaddr["regtrace_t23_bcsh_ev"]), u32(O, O.symaddr["regtrace_t23_bcsh_ct"]),
             u32(O, O.symaddr["BCSH_real"]), u32(O, PEV), u32(O, PCT))
    return g, b"".join(e.read(e.symaddr[n], vs[n]) for n in TABLES)
def where(e):                                  # last code address before a stop (diagnostics)
    inv = sorted((ad, n) for n, ad in e.symaddr.items() if "@" not in n)
    pc = e.last_pc; best = max((x for x in inv if x[0] <= pc), default=(0, "?"))
    return "%s+%#x" % (best[1], pc - best[0])
from unicorn import UC_HOOK_CODE
def track(e):
    def h(uc, ad, sz, ud):
        if ad < 0x70000000: e.last_pc = ad
    e.last_pc = 0; e.uc.hook_add(UC_HOOK_CODE, h)
for e in (V, O): track(e)
def step(e, op, v):
    if op == "init": return e.call("tiziano_bcsh_init").stop
    if op == "ev": return e.call("tisp_bcsh_ev_update", v, 0).stop
    return e.call("tisp_bcsh_ct_update", v, 0).stop      # OEM ABI: CT in a0

# the same user B/C/S/H + MJPEG range in both (ours sets them on the first open, the OEM has them in .data;
# s_bcsh_mjpeg_y_range_high: OEM 0xff, ours 0, read only in MJPEG mode 1, which sets it)
for n in ("bcsh_brightness", "bcsh_contrast", "bcsh_saturation", "bcsh_hue", "bcsh_hue_user", "bcsh_hue_in",
          "s_bcsh_mjpeg_mode", "s_bcsh_mjpeg_y_range_low", "s_bcsh_mjpeg_y_range_high"):
    if n in V.symaddr and n in O.symaddr: O.write(O.symaddr[n], V.read(V.symaddr[n], 1))
if "regtrace_t23_bcsh_user_kept" in O.symaddr: O.write(O.symaddr["regtrace_t23_bcsh_user_kept"], b"\1")
def writable(e):                               # every SHF_WRITE section: each case starts from the module load state
    return [(b, e.elf.get_section(i)["sh_size"]) for i, b in e.secbase.items() if e.elf.get_section(i)["sh_flags"] & 1]
snap = {e: [(ad, e.read(ad, n)) for ad, n in writable(e)] for e in (V, O)}
banks = []                                      # IQ bin = 0x18 header + day bank + night bank (0x15844 each)
for b in a.bins:
    d = open(b, "rb").read()
    for off in (0x15170, 0x15170 + 0x15844):
        if off + BANK_LEN <= len(d): banks.append(d[off:off + BANK_LEN])
rnd = random.Random(a.seed); bad = 0; ops = {}; kept = 0
for k in range(a.n):
    rr = random.Random(rnd.getrandbits(32))
    rand = not banks or (a.random and k % a.random == 0)
    bank = bytes(rr.getrandbits(8) for _ in range(BANK_LEN)) if rand else banks[k % len(banks)]
    if rand and rr.getrandbits(1):              # #1621: a clip0 control block (fade low / EV index / fade high / index)
        ctl = bytearray(bank[0x244:0x254])
        for j, v in ((0, rr.choice((0, 1, 1))), (4, rr.randrange(0, 12)), (8, rr.choice((0, 1, 1))), (12, rr.randrange(0, 12))):
            ctl[j] = v
        bank = bank[:0x244] + bytes(ctl) + bank[0x254:]
    hue = rr.choice((0x3c, 0x3c, rr.randrange(0, 0x3c), rr.randrange(0x3d, 0x79), rr.randrange(0, 256)))
    for e in (V, O):
        for ad, d in snap[e]: e.write(ad, d)    # module load state (OEM BCSH_ev / BCSH_ct .data 400 << 10 / 6000)
        e.write(e.symaddr["tparams"] + BANK_OFF, bank)  # tparams is the tuning array itself in both modules
        e.write(e.symaddr["bcsh_hue"], bytes([hue]))  # #1621: Tccm_RGBYUV hue rotation (OEM .data byte, ours low byte)
    seq = [("init", 0)]; ev = 400; ct = 6000
    for _ in range(12):
        op = rr.choice(("ev", "ev", "ev", "ct", "ct", "init"))
        if op == "ev":
            ev = rr.choice((ev, max(0, ev + rr.randrange(-45, 46)), rr.randrange(0, 20000), rr.randrange(0, 0x3fffff)))
            seq.append(("ev", ev << 10))
        elif op == "ct":
            ct = rr.choice((ct, max(0, ct + rr.randrange(-36, 37)), rr.randrange(1500, 15001)))
            seq.append(("ct", ct))
        else:
            seq.append(("init", 0))
    for i, (op, v) in enumerate(seq):
        LOG[:] = []; sv = step(V, op, v); lv = list(LOG)
        LOG[:] = []; so = step(O, op, v); lo = list(LOG); ops[op] = ops.get(op, 0) + 1
        (gv, tv), (go, to) = state(V), state(O)
        if op == "init" and i and gv[0] != 400 << 10: kept += 1
        if not (sv is None and so is None and gv == go and tv == to and lv == lo):
            bad += 1
            if bad <= 6:
                d = next((j for j in range(len(tv)) if tv[j] != to[j]), None)
                w = next((j for j in range(min(len(lv), len(lo))) if lv[j] != lo[j]), None)
                print("case %d step %d %s(%d): stop %r/%r state vendor %s ours %s table diff %s writes %d/%d first diff %s" % (
                    k, i, op, v, sv, so, gv, go, None if d is None else hex(d), len(lv), len(lo), w))
                if d is not None:
                    o = 0
                    for n in TABLES:
                        if tv[o:o + vs[n]] != to[o:o + vs[n]]:
                            print("  table %s vendor %s ours %s" % (n, tv[o:o + vs[n]].hex()[:96], to[o:o + vs[n]].hex()[:96]))
                        o += vs[n]
                if w is not None: print("  write %d vendor %s ours %s" % (w, [hex(x) for x in lv[w]], [hex(x) for x in lo[w]]))
                if sv or so: print("  last pc vendor %s ours %s" % (where(V), where(O)))
            break
print("oracle_t23_bcsh_restart_1620: %d mismatches in %d cases (steps %s, %d re-inits on a kept EV != 400, %d tables %d bytes, %d bin banks)" % (
    bad, a.n, ops, kept, len(TABLES), sum(vs[n] for n in TABLES), len(banks)))
sys.exit(1 if bad else 0)
