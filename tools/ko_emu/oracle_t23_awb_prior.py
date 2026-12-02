#!/usr/bin/env python3
"""oracle_t23_awb_prior.py VENDOR_T23_KO PRIOR_CLI [--n 3000] [--seed 1]

AWB study 2026-12-02 (#1133, item B): the vendor T23 JZ_Isp_Awb (tx-isp-t23.ko, the table step before its
Tiziano_awb_fpga call) blends the CT thresholds and the CT-prior pair over the EV; driver/common/tx_isp_awb_prior.h
tx_isp_awb_prior_t23() transcribes that step.  This runs the vendor function in Unicorn (Tiziano_awb_fpga,
tisp_event_push, private_complete, system_reg_write_awb stubbed) on random tables, _awb_mode spans, EVs and previous
_awb_ct_th_inter / _awb_ct_wgt_inter contents, and compares _awb_ct_th_inter[4] / _awb_ct_wgt_inter[2] with the C leaf
(PRIOR_CLI = tests/awb_ext_host built, "prior-cli" mode).  Exit 0 = all equal.
Nothing of the vendor module is stored here: point it at your own copy.
"""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser()
ap.add_argument("ko"); ap.add_argument("cli")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

STUB = ("Tiziano_awb_fpga", "tisp_event_push", "private_complete", "system_reg_write_awb")
e = KoEmu(a.ko, hle={n: (lambda e: 0) for n in STUB}, max_insns=2_000_000)
for n in STUB:
    if n in e.symaddr:
        e.stubname[e.symaddr[n]] = n
evs = [v for k, v in e.symaddr.items() if k.startswith("_ev@")] or [e.addr("_ev")]


def w32(sym, vals): e.write(e.addr(sym), struct.pack("<%dI" % len(vals), *vals))
def r32(sym, n): return list(struct.unpack("<%dI" % n, e.read(e.addr(sym), 4 * n)))


rnd = random.Random(a.seed); lines = []; vend = []
for k in range(a.n):
    m0 = rnd.randint(1, 200); m1 = m0 + rnd.randint(3, 300); st = (m1 - m0) // 3
    u = rnd.choice([rnd.randint(0, m0 - 1), m0 + rnd.randint(0, max(0, st - 1)), rnd.randint(m0 + st, m1 - 1),
                    m1 + rnd.randint(0, max(0, st - 1)), m1 + st + rnd.randint(0, 40), rnd.randint(0, m1 + st + 10)])
    ev = u << 10 | rnd.randint(0, 1023)
    hi = [rnd.randint(0, 20000) for _ in range(4)]; lo = [rnd.randint(0, 20000) for _ in range(4)]
    inn = [rnd.randint(0, 20000) for _ in range(4)]
    ot = [rnd.choice([0, 1, 1, 1, 2]) | rnd.choice([0, 0, 0x10000]), rnd.randint(0, 0x100)]
    pin = [rnd.choice([0, 1]) | rnd.choice([0, 0, 0x20000]), rnd.randint(0, 0x100)]
    wgt = [rnd.randint(0, 0x200), rnd.randint(0, 0x200)]; th = [rnd.randint(0, 20000) for _ in range(4)]
    for adr in evs:
        e.write(adr, struct.pack("<I", ev))
    w32("_awb_mode", [m0, m1, rnd.randint(0, 400)])
    w32("_awb_ct_th_ot_luxhigh", hi); w32("_awb_ct_th_ot_luxlow", lo); w32("_awb_ct_th_in", inn)
    w32("_awb_ct_para_ot", ot); w32("_awb_ct_para_in", pin)
    w32("_awb_ct_wgt_inter", wgt); w32("_awb_ct_th_inter", th)
    r = e.call("JZ_Isp_Awb")
    if r.stop or e.unmapped:
        sys.exit("JZ_Isp_Awb stopped: %s %s" % (r.stop, e.unmapped))
    vend.append(r32("_awb_ct_th_inter", 4) + r32("_awb_ct_wgt_inter", 2))
    lines.append(" ".join(str(x) for x in [ev, m0, m1] + hi + lo + inn + ot + pin + wgt + th))
out = subprocess.run([a.cli, "prior-cli"], input="\n".join(lines) + "\n", capture_output=True, text=True).stdout.split("\n")
bad = 0
for k, v in enumerate(vend):
    ours = [int(x) for x in out[k].split()] if k < len(out) and out[k] else None
    if ours != v:
        bad += 1
        if bad <= 8:
            print("MISMATCH case %d: in %s\n  vendor %s\n  ours   %s" % (k, lines[k], v, ours))
print("oracle_t23_awb_prior: %d cases, %d mismatches (vendor _ev slots %d)" % (len(vend), bad, len(evs)))
sys.exit(1 if bad else 0)
