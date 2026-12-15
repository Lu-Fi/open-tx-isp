#!/usr/bin/env python3
"""prof_t33_ae.py AECOST_EMU.o IQ.bin [--frames 30] [--prof] [--max N]

T33 per-frame AE, ours only (openimp #1322): tests/t33_aecost/aecost_emu.c (t33_ae_frame + t33_ae_calc on the AE
section of a cv2005 PRJ008 IQ bin, built with the kernel's -Os -ffreestanding) runs a closed AE loop in Unicorn: 225
zones on a brightness gradient with noise, the histogram of the same scene, the exposure fed back from the
allocation.  Prints the instructions per frame, the memcpy / memset calls and a hash of the result trace (integration
time, gains, mean, target and a checksum of the histogram / luma / compensation snapshots per frame): the hash proves that a change of the code did not change the results, --max
fails when the instructions per frame exceed N.  --prof: instructions by function (build with -fno-inline for a
split).  The vendor's AE frame is not run here (its state lives in module statics no harness maps yet).
"""
import argparse, collections, hashlib, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from emu_prof import Prof, funcs
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A2
ap = argparse.ArgumentParser(); ap.add_argument("obj"); ap.add_argument("bin")
ap.add_argument("--frames", type=int, default=30); ap.add_argument("--prof", action="store_true")
ap.add_argument("--max", type=int, default=0)
a = ap.parse_args(); obj, binp, frames = a.obj, a.bin, a.frames
ref = [None]; LC = collections.Counter()
e = KoEmu(obj, hle={"emu_alloc": lambda e_: ref[0].alloc(e_.get_reg(UC_MIPS_REG_A0))}, max_insns=50_000_000); ref[0] = e
for nm in ("memcpy", "memset"):
    def mk(f, nm):
        def h(e_):
            n = e_.get_reg(UC_MIPS_REG_A2); LC[nm] += 1; LC[nm + " bytes"] += n; LC["small"] += n <= 8
            return f(e_)
        return h
    e.hle[nm] = mk(e.hle[nm], nm)
b = open(binp, "rb").read(); off = 0xa0
en, ln = struct.unpack_from("<HH", b, 0x14); off += ln if en == 1 else 0
en, ln = struct.unpack_from("<HH", b, 0x18)
sec = e.alloc(ln + 64, b[off:off + ln])
r = e.call("emu_init", sec); assert not r.stop and r.v0 == 0, (r.stop, r.v0)
zb = e.alloc(4 * 0x1000, bytes(4 * 0x1000)); hb = e.alloc(4 * 0x800, bytes(4 * 0x800))
rnd = random.Random(5); ev = 1320.0; tot = 0; LC.clear(); trace = []
p = Prof(e, funcs(obj, e)) if a.prof else None
grad = [0.4 + 1.2 * ((i % 15) / 14.0) * (0.5 + (i // 15) / 28.0) for i in range(225)]
for k in range(frames):
    z = bytearray(0x1000); h = bytearray(0x800); hist = [0] * 256
    struct.pack_into("<H", z, 0, k & 0xffff); struct.pack_into("<H", z, 8 + 225 * 16, k & 0xffff)
    for i in range(225):
        l = min(4000.0, ev * 0.1 * grad[i] * (1 + rnd.uniform(-0.03, 0.03)))
        s = int(l) * 64 * 36 // 3
        struct.pack_into("<3I2H", z, 8 + 16 * i, s, s + 1, s + 2, 3 if l < 40 else 0, 9 if l > 3900 else 0)
        hist[min(255, int(l / 16))] += 9216
    struct.pack_into("<H", h, 0, k & 0xffff); struct.pack_into("<H", h, 8 + 1024, k & 0xffff)
    struct.pack_into("<256I", h, 8, *hist)
    e.write(zb + (k & 3) * 0x1000, z); e.write(hb + (k & 3) * 0x800, h)
    r = e.call("emu_frame", zb, hb, k); assert not r.stop, r.stop
    tot += r.insns
    o = struct.unpack("<8I", e.read(e.symaddr["emu_out"], 32))
    if o[5]: ev = o[5] * o[6] / 1024.0
    sn = struct.unpack("<3I", e.read(e.symaddr["emu_snap"], 12))
    snap = hashlib.sha256(e.read(sn[0], 1052) + e.read(sn[1], 1052) + e.read(sn[2], 1028)).hexdigest()[:12]
    trace.append("%d %d %d %d %d %d %#x %s" % (k, o[0], o[1], o[2], o[3], o[4], r.v0, snap))
per = tot // frames
print("t33 ae: %d frames, last %s" % (frames, trace[-1]))
print("t33 ae: insns/frame %d; library calls/frame: memcpy %.1f (%d bytes), memset %.1f (%d bytes), of <= 8 bytes %.1f"
      % (per, LC["memcpy"] / frames, LC["memcpy bytes"] // frames, LC["memset"] / frames, LC["memset bytes"] // frames, LC["small"] / frames))
print("t33 ae: trace %s" % hashlib.sha256("\n".join(trace).encode()).hexdigest()[:16])
if p:
    print("\n".join(p.table(frames, 24)))
if a.max and per > a.max:
    print("t33 ae: FAIL %d instructions per frame, limit %d" % (per, a.max)); sys.exit(1)
