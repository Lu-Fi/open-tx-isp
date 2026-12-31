#!/usr/bin/env python3
"""oracle_t41_dnrefresh_1906.py STOCK_T41_KO OURS_O --bin SENSOR_T41_BIN[,..] [--only block,..] [--show K] [--mutants N]

openimp #1906: the day / night parameter reload of the T41 blocks, tisp_<block>_dn_params_refresh(channel).  The lift of
the DMSC one lost its second argument (the gain of the last refresh, stock 0x42534), so the reload ran at whatever was
left in the register.  Stock tx-isp-t41.ko a7149dfe vs our -fno-inline object, on the banks of a real sensor bin:
  tisp_<block>_init on bank A, tisp_<block>_refresh(0, gain) as the frame path calls it, bank B copied over the live
  parameter block, tisp_<block>_dn_params_refresh(0)
for every bank pair and gains from 1x to the top of the tables.  Registers a1..a3 hold junk at the reload call: stock
reads only a0.  Compared after the reload: the ISP register state, the set of registers written by the reload, the
block's heap and the IQ block.
Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, random, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle_t41_dev1906 import Side, call, sites, u32, PAR, PARSZ, ARG, BANK, BANKSZ

BLOCKS = {b: ("tisp_%s_init" % b, "tisp_%s_refresh" % b, "tisp_%s_dn_params_refresh" % b) for b in ("dmsc", "cdns", "ydns", "ysp", "sdns")}
JUNK = (0x5a5a5a5a, 0x81fff123, 0xffffffff)


def own_check(e, a):
    """call of t41_kernel_data_ptr: our own pointer check, no effect on a valid state (lui / addiu / jalr v0)"""
    h, l = struct.unpack("<2I", e.uc.mem_read(a - 8, 8)); t = e.symaddr.get("t41_kernel_data_ptr")
    return h >> 16 == 0x3c02 and l >> 16 == 0x2442 and ((h << 16) + ((l & 0xffff) ^ 0x8000) - 0x8000) & 0xffffffff == t


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours"); ap.add_argument("--bin", required=True); ap.add_argument("--only")
    ap.add_argument("--show", type=int, default=2); ap.add_argument("--mutants", type=int, default=0); o = ap.parse_args()
    V, O = Side(o.stock, 0), Side(o.ours, 1); banks = []
    for f in o.bin.split(","):
        d = open(f, "rb").read()
        for off in (64, 64 + u32(d, 52)):
            for wdr in (0, 1):
                V.reset(0, b"\0" * PARSZ); V.e.write(BANK, d[off:off + BANKSZ]); call(V, "tisp_params_copy", 0, BANK, wdr, stack=(0,)); banks.append(V.e.read(PAR, PARSZ))
    r = random.Random(1906); gains = [0x10000, 0x18000, 0x2c123, 0x54321, 0x80000, 0xa7fff, 0xf0000] + [r.randrange(0x10000, 0xf0000) for _ in range(5)]
    cases = [(a, b, g) for a in range(len(banks)) for b in range(len(banks)) if a != b and a // 4 == b // 4 for g in gains]; bad = 0

    def one(s, k, c):
        a, b, g = c; init, refresh, dn = BLOCKS[k]
        s.reset(a * 97 + g, banks[a], rnd_regs=True); s.e.write(ARG, struct.pack("<3I", 2304, 1296, 0) + bytes(0x94))
        call(s, init, 0, ARG); call(s, refresh, 0, g); s.wr = []; s.log = []; s.e.write(PAR, banks[b])
        call(s, dn, 0, *JUNK); regs = dict(s.regs); regs.pop(0x40, None)      # TOP bypass: ours lifts it block by block at the init
        return {"wr": sorted(set(x for x, _ in s.wr)), "regs": regs, "heap": [s.e.read(p, n) for p, n in s.allocs], "par": s.e.read(PAR, PARSZ), "log": list(s.log)}

    def diff(v, w):
        out = []
        for k in v:
            if v[k] == w[k]: continue
            if k == "regs": out += ["reg %#x stock %#x ours %#x" % (a, v[k].get(a, 0), w[k].get(a, 0)) for a in sorted(set(v[k]) | set(w[k])) if v[k].get(a) != w[k].get(a)][:3]
            elif k == "heap": out += ["heap %d +%#x stock %#x ours %#x" % ((i,) + next((j, x[j], y[j]) for j in range(len(x)) if x[j] != y[j])) for i, (x, y) in enumerate(zip(v[k], w[k])) if x != y][:3]
            else: out.append(k + (" stock %s ours %s" % (str(v[k])[:80], str(w[k])[:80]) if k in ("wr", "log") else ""))
        return out

    for k in (o.only.split(",") if o.only else BLOCKS):
        ref = [one(V, k, c) for c in cases]; fails = 0; moved = sum(bool(x["wr"]) for x in ref)
        for c, v in zip(cases, ref):
            d = diff(v, one(O, k, c))
            if d:
                fails += 1
                if fails <= o.show: print("   bank %d -> %d gain %#x: %s" % (c + ("; ".join(d[:4]),)))
        if not moved: fails += 1; print("   stock wrote no register")
        print("%s: %d cases %d mismatches" % (k, len(cases), fails)); bad += fails
        if o.mutants and not fails:
            fn = BLOCKS[k][2]; at = [a for a in sites(O.e, fn) if not own_check(O.e, a)][:o.mutants]; alive = []
            for a in at:
                w = bytes(O.e.uc.mem_read(a, 4)); O.e.uc.mem_write(a, bytes(4)); O.e.uc.ctl_remove_cache(a, a + 4)
                def dead():
                    try: return any(diff(ref[i], one(O, k, cases[i])) for i in range(0, len(cases), max(1, len(cases) // 12)))
                    except RuntimeError: return True
                if not dead(): alive.append("+%#x" % (a - O.e.symaddr[fn]))
                O.e.uc.mem_write(a, w); O.e.uc.ctl_remove_cache(a, a + 4)
            print("%s: mutants %d of %d killed, alive: %s" % (k, len(at) - len(alive), len(at), " ".join(alive) or "-")); bad += len(alive)
    return 1 if bad else 0


if __name__ == "__main__": sys.exit(main())
