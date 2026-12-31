#!/usr/bin/env python3
"""oracle_t41_awb_ev.py STOCK_T41_KO OURS_NOINL_O [--n 400] [--show K]

The exposure value and total gain that reach the T41 white balance per frame.
Stock tx-isp-t41.ko a7149dfe: tisp_ae_long_ev_alloc 0x27950 pushes event 6 with integration time x total gain in the AE
precision (AE params +0x6c0) and event 4 with the log2 gain; tisp_long_ev_update / tisp_long_tgain_update run here with
every other block bypassed, tisp_awb_ev_update 0x321c8 (srl a2,a2,0xa) and tisp_awb_tgain_update 0x3216c store both in
the AWB state (+0xea98, +0xea9c).
Ours: the frame worker t41_tmo_workfn on the same exposure; t41_native_awb_exposure is answered here and its two
arguments are compared with the stock state words.  The precision is taken from t41_ae_ev_shift, 10 in the shipped bins.
Only values that fit the 32-bit event word are compared (stock drops the upper word, ours saturates).
Exit 0 = all equal.  Nothing of the vendor module is stored here."""
import argparse, random, struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle_t41_dev1906 import Side, call, u32, KS0, OBJ

M = 0xffffffff
INFO, PARM, STATE = OBJ, OBJ + 0x1000, OBJ + 0x3000
STUB = ("t41_ccm_update", "t41_bcsh_update", "t41_clm_frame", "t41_gamma_update", "t41_native_lsc_frame", "t41_native_adr_frame",
        "t41_lce_frame", "t41_tmo_frame", "tisp_ysp_refresh", "tisp_cdns_refresh", "tisp_mdns_refresh", "tisp_dpc_l_gain_update",
        "t41_hold_tmo_bypass", "t41_clm_vendor_load")


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=400)
    ap.add_argument("--show", type=int, default=3); o = ap.parse_args()
    V, O = Side(o.stock, 0), Side(o.ours, 1); got = []; r = random.Random(1906); bad = same = 0
    O.trap("t41_native_awb_exposure", lambda gain, ev, *_: got.append((gain, ev)) or 0)
    for n in STUB: O.trap(n, lambda *_: 0)
    shift = u32(O.e.read(O.e.addr("t41_ae_ev_shift"), 4)); assert shift == 10, shift
    for i in range(o.n):
        it = r.choice((1, 4, 5, 6, 49, 50, 51, r.randrange(1, 100), r.randrange(1, 3000), r.randrange(1, 3000)))
        gain = r.choice((0, 0, r.randrange(0, 1 << 16), r.randrange(0, 5 << 16), r.randrange(0, 9 << 16)))
        O.reset(i, b""); got.clear()
        lin = call(O, "tisp_math_exp2", gain, 16, shift); ev = it * lin
        if ev > M: continue
        O.e.write(O.e.addr("t41_tmo_state"), struct.pack("<6I", 1, 1, 0, i, it, gain)); call(O, "t41_tmo_workfn", 0)
        V.reset(i, b""); V.e.write(V.e.addr("top_bypass_global"), b"\xff" * 8); V.e.write(V.bss(16004), struct.pack("<I", INFO))
        V.e.write(INFO, struct.pack("<2I", PARM, STATE)); V.e.write(PARM + 0xfc, struct.pack("<9I", *[3000 * 2 ** k for k in range(9)]))
        V.e.write(PARM + 0xd32, struct.pack("<9H", *range(9)))
        call(V, "tisp_long_ev_update", 0, 0, ev, 0)
        w = u32(V.e.read(STATE + 0xea98, 4))
        V.trap("tisp_awb_set_regional_threshold", lambda *_: 0); V.trap("tisp_awb_set_lum_th_freq", lambda *_: 0)
        call(V, "tisp_awb_tgain_update", 0, 0, gain); g = u32(V.e.read(STATE + 0xea9c, 4))
        if got == [(g, w)]: same += 1; continue
        bad += 1
        if bad <= o.show: print("   integration %d gain %#x: stock ev %d gain %#x, ours %s" % (it, gain, w, g, [(e, hex(x)) for x, e in got]))
    print("oracle_t41_awb_ev: %d cases, %d mismatches" % (same + bad, bad))
    return 1 if bad or same + bad < o.n // 2 else 0


if __name__ == "__main__": sys.exit(main())
