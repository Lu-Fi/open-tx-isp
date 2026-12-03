#!/usr/bin/env python3
"""oracle_t23_awb_ctdet.py VENDOR_T23_KO ZONE_CLI [BIN ...] [--n 300] [--seed 1]

openimp #1136: the per-zone CT prior of the vendor T23 Tiziano_Awb_Ct_Detect (tx-isp-t23.ko md5 7695c89c, nm 0x14188;
func_zone_ct_weight nm 0x140b0, ISPAWBInterpolation1/2 nm 0x13f60 / 0x14010) against
driver/common/tx_isp_awb_prior.h tx_isp_awb_prior_t23_zone (ZONE_CLI = tests/awb_ext_host built, "zone-cli" mode).
Every scene runs the vendor Ct_Detect twice on the same 225 zones: CT prior off (_awb_ct_wgt_inter = {0, floor}) and
on ({1, floor}); light sources 0, distance refinement and cluster off, so rgbg_wght (.bss) holds the mesh weight resp.
the prior-weighted mesh weight.  Ours gets the clamped zone ratios (read back from the vendor zone buffer) and the
prior-off weight and must return the prior-on weight for every zone.  Tables: the knot / colour-temperature / weight
meshes of the given T23 bins (day + night bank) and random monotonic ones; zones: random, on knots, on the last knot
(row / column / corner branches), below / above the range (clamped).  Exit 0 = all equal.
Nothing of the vendor module is stored here: point it at your own copy.
"""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, _q, _arg64b, _ret64

ap = argparse.ArgumentParser()
ap.add_argument("ko"); ap.add_argument("cli"); ap.add_argument("bins", nargs="*")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1); ap.add_argument("--only", type=int, default=-1, help="debug: emulate scene K only")
a = ap.parse_args()

e = KoEmu(a.ko, hle={"div64_u64": lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)}, max_insns=20_000_000)
rnd = random.Random(a.seed)
# bin banks: file offset of the AWB block = 0x18 header + (vendor tparams offset - 0x13100)
BANK = 0x15844
tabs = []
for f in a.bins:
    d = open(f, "rb").read()
    if len(d) < 0x18 + 2 * BANK:
        continue
    for b in (0, BANK):
        o = 0x18 + b
        w = lambda off, n: list(struct.unpack_from("<%dI" % n, d, o + off - 0x13100))
        tabs.append((w(0x14268, 15), w(0x142a4, 15), w(0x146b0, 225), w(0x1432c, 225), w(0x14a34, 225)))


def rand_pos():
    p = [rnd.randint(40, 120)]
    for _ in range(14):
        p.append(p[-1] + rnd.randint(1, 40))
    return p


def ints(n): return struct.pack("<%dI" % len(n), *[x & 0xffffffff for x in n])


buf = {k: e.alloc(sz) for k, sz in (("zone", 450 * 4), ("pix", 225 * 4), ("ls", 64), ("th", 16), ("wgt", 8),
                                    ("rp", 64), ("bp", 64), ("ctm", 900), ("wm", 900), ("zw", 900), ("dis", 16),
                                    ("ct", 16), ("lut", 4 * 520), ("q", 4), ("cl", 64), ("rgbg", 16), ("flag", 16))}
RGBG = e.addr("rgbg_wght")
lines, vend, cover = [], [], [0, 0, 0, 0]
for k in range(a.n):
    q = 10
    if tabs and rnd.random() < 0.7:
        rp, bp, ctm, wm, zw = tabs[rnd.randrange(len(tabs))]
    else:
        rp, bp = rand_pos(), rand_pos()
        ctm = [rnd.randint(80, 450) for _ in range(225)]
        wm = [rnd.randint(0, 16) for _ in range(225)]
        zw = [rnd.randint(0, 8) for _ in range(225)]
    if rnd.random() < 0.1:
        ctm = list(ctm); ctm[rnd.randrange(225)] = 0          # untrapped vendor divide by 0: infinite CT, floor weight
    th = sorted(rnd.randint(1500, 12000) for _ in range(4))
    th = [th[1], th[0], th[2], th[3]] if rnd.random() < 0.8 else [rnd.randint(1500, 12000) for _ in range(4)]
    if th[3] == th[2] or th[0] == th[1]:
        th[3] += 1; th[0] += 1                               # the vendor divides by both spans (no trap: undefined)
    fl = rnd.choice([0, 8, 10, 20, 0x80, 0xff, rnd.randint(0, 0x100)])
    zones = []
    for i in range(225):
        c = rnd.random()
        if c < 0.08:
            rg, bg = rp[14] << q, rnd.randint(bp[0] << q, bp[14] << q)
        elif c < 0.16:
            rg, bg = rnd.randint(rp[0] << q, rp[14] << q), bp[14] << q
        elif c < 0.19:
            rg, bg = rp[14] << q, bp[14] << q
        elif c < 0.27:
            rg, bg = rp[rnd.randrange(15)] << q, bp[rnd.randrange(15)] << q
        elif c < 0.32:
            rg, bg = rnd.randint(0, rp[0] << q), rnd.randint(bp[14] << q, (bp[14] + 60) << q)
        else:
            rg, bg = rnd.randint(rp[0] << q, rp[14] << q), rnd.randint(bp[0] << q, bp[14] << q)
        zones.append((rg, bg))
    pix = [rnd.randint(1, 5000) for _ in range(225)]
    if a.only >= 0 and k != a.only:
        continue
    if a.only >= 0:
        print('scene', k, 'th', th, 'floor', fl, 'rp', rp, 'bp', bp, 'ctm0', ctm[:3], 'wm0', wm[:3])
    out = []
    for en in (0, 1):
        e.write(buf["zone"], ints([z[0] for z in zones] + [z[1] for z in zones]))
        e.write(buf["pix"], ints(pix)); e.write(buf["th"], ints(th)); e.write(buf["wgt"], ints([en, fl]))
        e.write(buf["rp"], ints(rp)); e.write(buf["bp"], ints(bp)); e.write(buf["ctm"], ints(ctm))
        e.write(buf["wm"], ints(wm)); e.write(buf["zw"], ints(zw)); e.write(buf["dis"], ints([0, 0, 0]))
        e.write(buf["q"], ints([q])); e.write(buf["cl"], ints([0] * 6))
        e.write(RGBG, bytes(900))
        r = e.call("Tiziano_Awb_Ct_Detect", buf["zone"], buf["pix"], buf["ls"], 0, stack_args=(
            buf["th"], buf["wgt"], buf["wm"], 15, 15, buf["rp"], buf["bp"], buf["ctm"], buf["zw"], buf["dis"],
            buf["ct"], buf["lut"], buf["q"], buf["cl"], buf["rgbg"], buf["flag"]))
        if r.stop or e.unmapped:
            sys.exit("Tiziano_Awb_Ct_Detect stopped: %s %s" % (r.stop, e.unmapped))
        out.append(list(struct.unpack("<225I", e.read(RGBG, 900))))
        if en == 0:
            cz = struct.unpack("<450I", e.read(buf["zone"], 1800))
    w0, w1 = out
    cover[0] += sum(1 for x, y in zip(w0, w1) if x != y); cover[1] += sum(1 for x in w0 if x)
    cover[2] += sum(1 for i in range(225) if cz[i] == rp[14] << q and cz[225 + i] == bp[14] << q)
    cover[3] += sum(1 for i in range(225) if cz[i] == rp[14] << q) + sum(1 for i in range(225) if cz[225 + i] == bp[14] << q)
    vend.append(w1)
    lines.append(" ".join(str(x) for x in [q, fl] + th + rp + bp + ctm + [225] +
                          [v for i in range(225) for v in (cz[i], cz[225 + i], w0[i])]))
res = subprocess.run([a.cli, "zone-cli"], input="\n".join(lines) + "\n", capture_output=True, text=True)
got = res.stdout.split("\n")
bad = 0
for k, v in enumerate(vend):
    ours = [int(x) for x in got[k].split()] if k < len(got) and got[k] else None
    if ours != v:
        bad += 1
        if bad <= 5:
            d = [i for i in range(225) if not ours or ours[i] != v[i]][:4]
            print("MISMATCH scene %d zones %s: vendor %s ours %s" % (k, d, [v[i] for i in d], [ours[i] for i in d] if ours else None))
print("oracle_t23_awb_ctdet: %d scenes x 225 zones, %d mismatching scenes (bin banks %d, zones changed by the prior %d"
      " of %d weighted, corner %d, last-knot %d)" % (len(vend), bad, len(tabs), cover[0], cover[1], cover[2], cover[3]))
sys.exit(1 if bad or cover[0] < 1000 else 0)
