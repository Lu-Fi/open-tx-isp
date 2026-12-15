#!/usr/bin/env python3
"""prof_t33_defog.py VENDOR_KO OURS_O [--bin DIR_OR_BIN ...] [--n N] [--ratio R] (openimp #1322)

The defog soft path per frame: vendor Tiziano_defog_soft (tx-isp-t33.ko or tx-isp-t32.ko, Unicorn) against our
t32_defog_soft (driver/t32/tx_isp_t32_defogs.h, OURS_O from tests/t33_defogcost/build_emu.sh, kernel flags).  Same
parameter block, two frames per case (caches carry over); compared: the whole 3948 byte block after both frames
(except the two vendor pointer words).  Cases: N random blocks for each of the 8 mode combinations (mask, smooth,
luma mode), blocks with the defog section parameters of each --bin (day / night ..., as is and with the 5 x 5
smoothing on), and edge kernels (one corner tap or one edge column heavy, all 255, centre only) that exercise the
per-cell window clamp of the 5 x 5 filter at every grid edge.  Every kernel keeps a centre weight: a cell whose
window has no weight in the grid divides by zero, where Unicorn's divu returns the dividend and the hardware result
is not known (t32_defog_div returns ~0; the bin kernels have a centre weight).  Prints instructions per frame per
group; exit 1 on any difference, or when ours costs more than R x the vendor on a bin group with the smoothing on
(the vendor tisp_defog_img_filter25 clamps its window once per cell)."""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("ko"); ap.add_argument("ours")
ap.add_argument("--bin", action="append", default=[]); ap.add_argument("--n", type=int, default=3)
ap.add_argument("--ratio", type=float, default=0); ap.add_argument("--seed", type=int, default=1322)
ap.add_argument("--sechelper", help="host binary that prints the T33 defog section of a bin as hex")
a = ap.parse_args(); rnd = random.Random(a.seed)
PN = 3948
ev = KoEmu(a.ko, hle={"printk": lambda e: 0, "isp_printf": lambda e: 0}, max_insns=50_000_000)
eo = KoEmu(a.ours, hle={}, max_insns=50_000_000)

def block(mask, smooth, lm, sec=None, kern=None):
	b = bytearray(rnd.getrandbits(8) for _ in range(PN))
	for k in range(540): struct.pack_into("<I", b, 4 * k, rnd.randrange(0, 65536))
	for q in range(4): struct.pack_into("<i", b, 2160 + 4 * q, rnd.randrange(8000, 14000))
	b[2415] = 0; b[2416] = lm; b[2420] = mask; b[2424] = smooth
	b[2455] = rnd.randrange(1, 10); b[2456] = rnd.randrange(1, 18); b[2457] = 10
	b[2421] = rnd.randrange(1, 8); b[2422] = 20; b[2423] = 200
	if sec is not None:		# t33_dpf_update_reg_para2's mapping (tisp_defog_update_reg_para2)
		b[2415] = sec[194]; b[2416:2419] = sec[196:199]; b[2420:2425] = sec[199:204]
		b[2381:2390] = sec[221:230]; b[2390:2415] = sec[230:255]; b[2364:2381] = sec[204:221]
	if kern is not None: b[2390:2415] = kern
	for i in range(3178, PN): b[i] = 0			# cache flags / caches empty
	return b

def run(b, ta, tb):
	res = []
	for e, ours in ((ev, False), (eo, True)):
		p = e.alloc(PN + 16); a1 = e.alloc(16, ta); a2 = e.alloc(16, tb)
		e.write(p, bytes(b)); e.write(p + (PN if ours else 2176), struct.pack("<II", a1, a2))
		n = 0
		for f in range(2):
			r = e.call("emu_soft" if ours else "Tiziano_defog_soft", p, 0, 0, 0); n += r.insns
			if r.stop: print("stop", "ours" if ours else "vendor", r.stop); sys.exit(1)
		out = bytearray(e.read(p, PN))
		if not ours: out[2176:2184] = b[2176:2184]
		res.append((n // 2, bytes(out)))
	return res

groups = []				# (name, block factory, count, gated)
for m in range(8):
	groups.append(("random mask %d smooth %d lumamode %d" % (m & 1, m >> 1 & 1, m >> 2 & 1),
		       lambda m=m: block(m & 1, m >> 1 & 1, m >> 2 & 1), a.n, False))
for bn in a.bin:
	h = subprocess.run([a.sechelper, bn], capture_output=True, text=True, check=True).stdout.split()
	sec = bytes.fromhex(h[0])
	groups.append(("bin %s (nostr %d lumamode %d mask %d smooth %d)" % (os.path.basename(bn), sec[194], sec[196], sec[199], sec[203]),
		       lambda sec=sec: block(0, 0, 0, sec), a.n, sec[203] == 1))
	groups.append(("bin %s smooth on" % os.path.basename(bn), lambda sec=sec: (lambda b: (b.__setitem__(2424, 1), b)[1])(block(0, 0, 0, sec)), a.n, True))
for name, kern in (("corner tap + centre", bytes([200] + [0] * 11 + [1] + [0] * 12)), ("other corner tap + centre", bytes([0] * 12 + [3] + [0] * 11 + [250])),
		   ("right column + centre", bytes(([0] * 4 + [255]) * 2 + [0, 0, 9, 0, 255] + ([0] * 4 + [255]) * 2)), ("all 255", bytes([255] * 25)),
		   ("centre only", bytes([0] * 12 + [1] + [0] * 12))):
	for sm in (0, 1):
		groups.append(("edge kernel %s, mask 1 smooth 1 lumamode %d" % (name, sm), lambda kern=kern, sm=sm: block(1, 1, sm, None, kern), a.n, False))

bad = 0; worst = 0; tv = to = 0
for name, mk, cnt, gated in groups:
	v = o = d = 0
	for _ in range(cnt):
		b = mk(); ta = bytes(rnd.getrandbits(8) for _ in range(8)); tb = bytes(rnd.getrandbits(8) for _ in range(8))
		(nv, outv), (no, outo) = run(b, ta, tb)
		v += nv; o += no; d += outv != outo
	print("%-62s insns/frame vendor %7d ours %7d (%.3f) differing %d/%d" % (name, v // cnt, o // cnt, o / v, d, cnt))
	bad += d; tv += v; to += o
	if gated: worst = max(worst, o / v)
print("prof_t33_defog: %d cases differ, all groups ours/vendor %.3f, worst bin group %.3f" % (bad, to / tv, worst))
if bad or (a.ratio and worst > a.ratio):
	sys.exit(1)
