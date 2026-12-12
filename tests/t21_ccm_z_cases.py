#!/usr/bin/env python3
"""t21_ccm_z_cases.py [N] [SEED]: deterministic states for the T21 jz_isp_ccm oracle (openimp #539, worker Z).
Used by tools/ko_emu/oracle_t21_jz_isp_ccm.py (vendor vs ours in Unicorn) and tests/t21_ccm_z_check.sh (host guard
against the frozen vendor results).  Printed format (one jz_isp_ccm case per line, entry 'fn' only):
ccm[6] ev_list[9] sat_list[9] _ev _ct matrix[9] regs[9] nconv (off val)*nconv conv_ct(-1 = none)."""
import random, sys
def mkcase(rnd, n):
    flag = rnd.choice([0, 0, 0, 1, 2])
    hi = rnd.choice([2000, 200, 70000])
    evl = sorted(rnd.randrange(0, hi) for _ in range(9))
    if n % 5 == 0: evl[rnd.randrange(1, 9)] = evl[rnd.randrange(0, 8)]; evl.sort()          # equal knots
    if n % 11 == 0: evl = [evl[0]] * 9
    satl = [rnd.randrange(0, 400) if n % 7 else rnd.getrandbits(32) for _ in range(9)]
    ev = rnd.choice([rnd.randrange(0, hi + 300), rnd.choice(evl), rnd.choice(evl) + 1, rnd.choice(evl) - 1, 0, hi + 5])
    ev = max(ev, 0); ev_raw = (ev << 10) | rnd.randrange(1024)
    if n % 13 == 0: ev_raw = rnd.getrandbits(32)
    thr = rnd.choice([0, 1, 3, 40, 300, 0xffffffff])
    last_ev = rnd.randrange(0, hi + 300)
    if n % 4 == 0: last_ev = (ev_raw >> 10) + rnd.choice([-1, 1]) * thr                    # EV delta == threshold
    ct = rnd.randrange(0, 12000); last_ct = rnd.randrange(0, 12000)
    if n % 3 == 0: last_ct = ct + rnd.choice([-101, -100, -99, 99, 100, 101])                 # CT delta at the 100 gate
    ccm = [flag, last_ev, thr, last_ct, rnd.getrandbits(32), rnd.getrandbits(32)]
    conv = None
    if n % 4 == 1:
        conv = {"ccm": [(0, rnd.choice([0, 1, 5]))] * rnd.randrange(2) + [(16, rnd.choice([0, 50, 100, 5000]))] * rnd.randrange(2)
                + [(12, rnd.randrange(0, 12000))] * rnd.randrange(2)}
        if rnd.randrange(2): conv["ct"] = rnd.randrange(0, 12000)
    return dict(ccm=[x & 0xffffffff for x in ccm], evl=evl, satl=[x & 0xffffffff for x in satl], ev=ev_raw & 0xffffffff, ct=ct,
                conv=conv, matrix=[rnd.getrandbits(32) for _ in range(9)], regs=[rnd.getrandbits(32) for _ in range(9)],
                entry=rnd.choice(["fn", "fn", "evu", "ctu"]), arg=rnd.choice([ev_raw, rnd.getrandbits(32), ct, last_ct + 100, last_ct + 101]) & 0xffffffff)
def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 4000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        if c["entry"] != "fn": continue
        cv = c["conv"] or {"ccm": []}
        print(" ".join(map(str, c["ccm"] + c["evl"] + c["satl"] + [c["ev"], c["ct"]] + c["matrix"] + c["regs"]
                       + [len(cv["ccm"])] + [x for p in cv["ccm"] for x in p] + [cv.get("ct", -1)])))
