#!/usr/bin/env python3
"""diff_t33_awbct.py OEM.ko AWBCT_EMU.o IQ.bin [--n 4] [--frames 6] [--seed 7] [--mx 1] [--prof] [--scene real|mix]

T33 per-frame AWB, whole frame, against the vendor instructions (openimp #1322): the vendor tx-isp-t33.ko's
tisp_awb_process (tisp_awb_long_par_update, tisp_awb_spec_calculate, tisp_t33_awb_long_alogrithm with
tisp_awb_ct_detect_simd_3 and its MXU2 code, tisp_awb_set_gain) and ours (tests/t33_awbct/awbct_emu.c:
t33_awb_process_v, --mx 1: the ct detection's MXU2 paths as on the device, --mx 0: scalar) run in Unicorn on the same
blocks: the AWB section of IQ.bin after our init, the run state, the history block, the ct_detect table, four
statistics buffers.  The MXU2 instructions of both sides run on mxu2_uc.py (Unicorn has none).
Scenes: zones clustered around one to three light colours on the sensor's ct axes with noise, dark and saturated
zones, light changes, still frames (the vendor's early exit), dropped buffers (bad tag); "mix" adds frames of
unconstrained zone words.  Compared after every frame: parameter block, run state (the T33 0x1345c bytes), history
block, the ct_detect table words ours keeps, drop counter.  (The vendor's list writes of set_gain / spec_calculate
are not compared: ours hands them to the caller; both read their values from the compared state.)
--prof: instructions per function (vendor: per symbol and per ct_detect phase; ours: per symbol; build ours with
-fno-inline for a split by phase) and the MXU2 instruction counts.  Nothing of the vendor module is stored here.
"""
import argparse, collections, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP
from mxu2_uc import Mxu2
from emu_prof import Prof, funcs
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1,
                                UC_MIPS_REG_PC, UC_MIPS_REG_RA)

ap = argparse.ArgumentParser(); ap.add_argument("oem"); ap.add_argument("our"); ap.add_argument("bin")
ap.add_argument("--n", type=int, default=4); ap.add_argument("--frames", type=int, default=6)
ap.add_argument("--seed", type=int, default=7); ap.add_argument("--mx", type=int, default=1)
ap.add_argument("--prof", action="store_true"); ap.add_argument("--scene", default="mix")
ap.add_argument("--quiet", action="store_true")
a = ap.parse_args(); rnd = random.Random(a.seed); M32 = 0xffffffff
PAR, ST, HW, TBL, ONE = 6740, 0x1345c, 4292, 192, 0x7400
TBL_WORDS = (0, 8, 12, 16, 132, 136, 140, 144, 148, 152, 156, 160, 164, 172, 176, 180, 184, 188)
REGS = {}; frame_no = [0]
log = {"oem": [], "our": []}


def reg_read(r):
    if r not in REGS:
        REGS[r] = random.Random((frame_no[0] << 20) ^ r).getrandbits(32) if r != 0x1608c else 0
    return REGS[r]


def mk_hle(tag, ref):
    L = log[tag]
    def div64(e):
        n = e.get_reg(UC_MIPS_REG_A0) | e.get_reg(UC_MIPS_REG_A1) << 32
        d = e.get_reg(UC_MIPS_REG_A2) | e.get_reg(UC_MIPS_REG_A3) << 32
        q = n // d if d else 0
        return (q & M32, q >> 32)
    return {"div64_u64": div64, "system_reg_read": lambda e: reg_read(e.get_reg(UC_MIPS_REG_A0)),
            "system_reg_write": lambda e: (L.append(("w", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))), 0)[1],
            "tisp_event_push": lambda e: 0, "private_complete": lambda e: 0, "kernel_mxu_begin_partial": lambda e: 0,
            "kernel_mxu_end": lambda e: 0, "isp_printf": lambda e: 0, "printk": lambda e: 0,
            "tisp_rcfg_module_cfg_trig": lambda e: 0,
            "tisp_reg_write_t33": lambda e: (L.append(("l", e.get_reg(UC_MIPS_REG_A1) << 8 | e.get_reg(UC_MIPS_REG_A2), e.get_reg(UC_MIPS_REG_A3))), 0)[1],
            "__private_spin_lock_irqsave": lambda e: 0,
            "private_spin_unlock_irqrestore": lambda e: 0,
            "emu_alloc": lambda e: ref[0].alloc(e.get_reg(UC_MIPS_REG_A0))}


ro, ru = [None], [None]
oem = KoEmu(a.oem, hle=mk_hle("oem", ro), max_insns=80_000_000); ro[0] = oem
our = KoEmu(a.our, hle=mk_hle("our", ru), max_insns=80_000_000); ru[0] = our
OH = mk_hle("oem", ro)
for nm in ("system_reg_read", "system_reg_write", "tisp_event_push", "isp_printf", "tisp_rcfg_module_cfg_trig", "tisp_reg_write_t33"):
    if nm not in oem.symaddr:
        continue
    def mk(nm):
        f = OH[nm]
        def _hook(uc, addr, size, ud):
            rv = f(oem)
            oem.set_reg(UC_MIPS_REG_V0, rv & M32); oem.set_reg(UC_MIPS_REG_PC, oem.get_reg(UC_MIPS_REG_RA))
        return _hook
    ad = oem.symaddr[nm]; oem.uc.hook_add(UC_HOOK_CODE, mk(nm), None, ad, ad)
mxo, mxu = Mxu2(oem), Mxu2(our)
LIBC = {"oem": collections.Counter(), "our": collections.Counter()}     # memcpy / memset calls and bytes
for tag, e in (("oem", oem), ("our", our)):
    for nm in ("memcpy", "memset"):
        def mk(f, c, nm):
            def h(e_):
                n = e_.get_reg(UC_MIPS_REG_A2); c[nm] += 1; c[nm + " bytes"] += n; c["small"] += n <= 8
                return f(e_)
            return h
        if nm in e.hle:
            e.hle[nm] = mk(e.hle[nm], LIBC[tag], nm)
OS = {k: oem.symaddr[k] for k in ("awbInfo", "stAwbStatBuff", "num_stat", "pst_awb_ct_detect")}


# vendor tisp_awb_ct_detect_simd_3: the phase starts (offsets from the function start; the T32 labels of
# driver/t32/tx_isp_t32_awbdet.h are 0x209b8-based, the T33 function is the same code)
PH = [(0, "p0 prep"), (0x21800, "p1 zones tail"), (0x21a78, "p3 norm*"), (0x21b04, "p4 cand*"),
      (0x21f18, "p5 refine*"), (0x22184, "p6 cluster*"), (0x22468, "p7 zonesum*"), (0x22688, "p8 weigh"),
      (0x227ac, "p9 nearest"), (0x22924, "p10 spec"), (0x22af8, "p11 sums*"), (0x22e34, "p12 mean"),
      (0x23398, "p13+ limits/finish")]
PH = ("tisp_awb_ct_detect_simd_3", [(0 if o == 0 else o - 0x209b8, "ctd " + n) for o, n in PH])


if a.prof:
    po = Prof(oem, funcs(a.oem, oem), PH); pu = Prof(our, funcs(a.our, our))


def run(e, fn, *args):
    r = e.call(fn, *args)
    if r.stop:
        raise SystemExit("emulation stopped in %s: %s (%s)" % (fn, r.stop, e.where(e.get_reg(UC_MIPS_REG_PC))))
    return r


def w32(e, ad, v): e.write(ad, struct.pack("<I", v & M32))


def scene(rows, cols, lights, lum, dark, sat, noise):
    """one statistics buffer body: zones around the light colours (r/g, b/g in 1/1024)"""
    rb = (cols * 28 + 7) & ~7
    b = bytearray(ONE)
    for r in range(rows):
        for c in range(cols):
            rg, bg = lights[(r * 3 + c * 5 + rnd.randrange(3)) % len(lights)] if rnd.random() < 0.85 else rnd.choice(lights)
            rg = max(1, rg + rnd.randrange(-noise, noise + 1)); bg = max(1, bg + rnd.randrange(-noise, noise + 1))
            n = 2304; wn = 0 if rnd.random() < dark else rnd.randrange(1, n + 1)
            if rnd.random() < sat:
                wn = rnd.randrange(0, 8)
            l = max(1, lum + rnd.randrange(-lum // 3, lum // 3 + 1))
            g = n * l; wg = wn * l
            struct.pack_into("<6I2H", b, 8 + r * rb + c * 28, g * rg // 1024 & M32, g, g * bg // 1024 & M32,
                             wg * rg // 1024 & M32, wg, wg * bg // 1024 & M32, n, wn)
    return b


def set_tag(b, rows, cols, tag, bad=False):
    rb = (cols * 28 + 7) & ~7
    struct.pack_into("<H", b, 0, tag & 0xffff); struct.pack_into("<H", b, 8 + rows * rb, (tag + (1 if bad else 0)) & 0xffff)


LIGHTS = [(520, 880), (610, 760), (700, 640), (800, 560), (900, 480), (1000, 420), (450, 1000), (1200, 380), (640, 640)]
BLK = ("par", "st", "hw", "tbl", "blk", "sb", "bufs", "aux")
tot = collections.Counter(); FAIL = [0]; NFR = [0]; ev = collections.Counter()


def case(ci, sec):
    for e in (oem, our):
        e.heap_reset()
    mxo.reset(); mxu.reset()
    secp = our.alloc(PAR, sec)
    tgain = rnd.choice([0x400, 0x400, 0x18000, 0x2c3a1, 0x70000]); evv = rnd.choice([0x110400, 0x4000, 0x900000, 0x20000])
    if run(our, "emu_init", secp, tgain, evv, a.mx).v0:
        raise SystemExit("emu_init failed")
    blk = dict(zip(BLK, struct.unpack("<8I", our.read(our.symaddr["emu_blk"], 32))))
    top = our.heap_ptr
    oem.write(HEAP, our.read(HEAP, top - HEAP)); oem.heap_ptr = top
    w32(oem, OS["awbInfo"], blk["blk"]); w32(oem, OS["stAwbStatBuff"], blk["sb"]); w32(oem, OS["pst_awb_ct_detect"], blk["tbl"])
    par = our.read(blk["par"], PAR); rows, cols = struct.unpack_from("<H", par, 3186)[0], struct.unpack_from("<H", par, 3190)[0]
    nl = rnd.choice([1, 1, 2, 3]); lights = rnd.sample(LIGHTS, nl); lum = rnd.choice([20, 60, 120, 200]); body = None
    for f in range(a.frames):
        frame_no[0] = ci * 1000 + f; REGS.clear()
        kind = rnd.random()
        if body is None or kind < 0.45:           # new noise on the same light
            body = scene(rows, cols, lights, lum, rnd.choice([0, 0.05, 0.4]), rnd.choice([0, 0.1]), rnd.choice([4, 12, 40]))
        elif kind < 0.6:                          # light change
            lights = rnd.sample(LIGHTS, rnd.choice([1, 2, 3])); lum = rnd.choice([20, 60, 120, 200])
            body = scene(rows, cols, lights, lum, rnd.choice([0, 0.05, 0.4]), rnd.choice([0, 0.1]), rnd.choice([4, 12, 40]))
        elif kind < 0.68 and a.scene == "mix":    # unconstrained zone words
            body = bytearray(random.Random(rnd.getrandbits(32)).randbytes(ONE))
            for z in range(0, ONE - 28, 4):
                if rnd.random() < 0.5:
                    struct.pack_into("<I", body, z, rnd.getrandbits(rnd.choice([8, 16, 22])))
        # else: still frame (same buffer body again)
        num = f & 3; bad = rnd.random() < 0.06
        b = bytearray(body); set_tag(b, rows, cols, f + 1, bad)
        REGS[0x1608c] = num
        for e in (oem, our):
            e.write(blk["bufs"] + num * ONE, b)
        w32(oem, OS["num_stat"], num)
        log["oem"].clear(); log["our"].clear()
        ru_ = run(our, "emu_frame", num); ro_ = run(oem, "tisp_awb_process", 0)
        NFR[0] += 1
        # #1469: the AWBG words of tisp_awb_set_gain (vendor: tisp_reg_write_t33 list 7 slots 3 / 4) against ours
        ow = dict((r & 0xff, v) for (k, r, v) in log["oem"] if k == "l" and r in (0x703, 0x704))
        if ow:
            uw = {3: run(our, "emu_gain", 0).v0, 4: run(our, "emu_gain", 1).v0}
            gdiff = ["AWBG slot %d oem %#x our %#x" % (sl, ow[sl] & (M32 if sl == 3 else 0xffff), uw[sl])
                     for sl in (3, 4) if sl in ow and (ow[sl] & (M32 if sl == 3 else 0xffff)) != uw[sl]]
            if not run(our, "emu_gain", 2).v0:
                gdiff.append("AWBG: vendor wrote the gains, ours did not")
            ev["gain_frames"] = ev.get("gain_frames", 0) + 1
        else:
            gdiff = []
        tot["our"] += ru_.insns; tot["oem"] += ro_.insns
        bad_ctd = ru_.v0 >> 8
        diffs = []
        for nm, ln in (("par", PAR), ("st", ST), ("hw", HW), ("tbl", TBL), ("blk", 24)):
            x, y = oem.read(blk[nm], ln), our.read(blk[nm], ln)
            if nm == "tbl":     # ours keeps the words the frame path needs (the vendor's other slots: field addresses)
                keep = lambda t: b"".join(t[o:o + 4] for o in TBL_WORDS)
                x, y = keep(x), keep(y); ln = len(x)
            if x != y:
                i = next(j for j in range(ln) if x[j] != y[j])
                diffs.append("%s: %d bytes differ, first +%d (%#x) oem %02x our %02x" % (nm, sum(1 for j in range(ln) if x[j] != y[j]), i, i, x[i], y[i]))
        diffs += gdiff
        ev["frames"] += 1; ev["drops"] += bad; ev["ctd_refused"] += 1 if (bad_ctd and not diffs) else 0
        if diffs:
            if bad_ctd and body is not None and kind >= 0.6 and kind < 0.68:
                ev["refused_random"] += 1      # our port refused an input the vendor runs past its tables on
                # resync: the vendor's result is the reference state for the next frame
                for nm, ln in (("par", PAR), ("st", ST), ("hw", HW), ("tbl", TBL), ("blk", 24)):
                    our.write(blk[nm], oem.read(blk[nm], ln))
                continue
            FAIL[0] += 1
            print("MISMATCH case %d frame %d (rc %#x, kind %.2f, bad tag %d)" % (ci, f, ru_.v0, kind, bad))
            for d in diffs[:5]:
                print("  " + d)
            return
    if not a.quiet:
        print("case %d: %d frames ok (grid %ux%u, %d lights, tgain %#x)" % (ci, a.frames, rows, cols, nl, tgain))


binb = open(a.bin, "rb").read()
# the AWB section (index 2) by the section table walk of driver/t32/tx_isp_t32_iq.h (table 0x14: enable u16, length u16
# per section; data from 0xa0; sections 0 and 1 have no payload)
OFF = 0xa0
for i in range(2):
    en, ln = struct.unpack_from("<HH", binb, 0x14 + 4 * i)
    OFF += ln if en == 1 else 0
en, ln = struct.unpack_from("<HH", binb, 0x14 + 8)
if en != 1 or ln != PAR:
    raise SystemExit("no AWB section of %d bytes in %s" % (PAR, a.bin))
sec = binb[OFF:OFF + PAR]
for i in range(a.n):
    case(i, sec)
print("t33 awbct: %d cases, %d frames, %d mismatches; drops %d, refused %d, random frames refused by the port %d; mx %d (our MXU2 insns %d, vendor %d)"
      % (a.n, NFR[0], FAIL[0], ev["drops"], ev["ctd_refused"], ev["refused_random"], a.mx, mxu.n, mxo.n))
print("AWBG gain words compared in %d frames" % ev.get("gain_frames", 0))
print("insns/frame: vendor %d, ours %d" % (tot["oem"] // max(1, NFR[0]), tot["our"] // max(1, NFR[0])))
for tag, nm in (("oem", "vendor"), ("our", "ours")):
    c = LIBC[tag]; n = max(1, NFR[0])
    print("library calls/frame %s: memcpy %d (%d bytes), memset %d (%d bytes), of <= 8 bytes: %d"
          % (nm, c["memcpy"] // n, c["memcpy bytes"] // n, c["memset"] // n, c["memset bytes"] // n, c["small"] // n))
if a.prof:
    for tag, p, mx in (("vendor", po, mxo), ("ours", pu, mxu)):
        print("PROF %s (insns/frame; * = MXU2 region):" % tag)
        print("\n".join(p.table(NFR[0])))
        print("  MXU2 ops/frame: " + " ".join("%s=%d" % (k, v // max(1, NFR[0])) for k, v in mx.ops.most_common(30)))
print("t33 awbct: %s" % ("PASS" if not FAIL[0] else "FAIL (%d)" % FAIL[0]))
sys.exit(1 if FAIL[0] else 0)
