#!/usr/bin/env python3
"""model_t41_bounded_2161.py OUR_T41_NOINL_O [--n 200] [--seed 2161]

Our T41 object in Unicorn (openimp #2161): tisp_s_wdr_en with an ISP that never reports idle (0x204 bit 0 stays 0)
comes back after at most 100001 polls and still does the 0x24 pulse (stock 0x6c8ac polls for ever); with idle on
poll k it polls k times.  t41_raw_check_paddr refuses every data type above 1 (8 / 16 bit): the frame size
(dtype + 1) * w * h wraps at 32 bit, so a huge type passed the buffer check with a small size.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x20000


class Side:
    def __init__(self, path):
        z = lambda e: 0
        hle = {n: z for n in ("printk", "isp_printf", "tisp_params_copy", "printk_ratelimited", "___ratelimit", "__printk_ratelimit")}
        hle.update({"system_reg_read": self.rd, "system_reg_write": self.wr})
        self.e = e = KoEmu(path, hle=hle, max_insns=8_000_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.idle = 0; self.polls = 0; self.w = []
    def rd(self, e):
        if e.get_reg(UC_MIPS_REG_A0) == 0x204: self.polls += 1; return 1 if self.idle and self.polls >= self.idle else 0
        return 0
    def wr(self, e): self.w.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))); return 0


def wdr(S, idle):
    S.idle = idle; S.polls = 0; S.w = []
    r = S.e.call("tisp_s_wdr_en", 0, 0, 0)
    pulse = [v for a, v in S.w if a == 0x24][:2]
    # only the wait and the pulse are of interest: the rest of the switch may stop at a helper that is not modelled
    return S.polls == (idle if 0 < idle <= 100000 else 100001) and pulse == [4, 0]


def raw(S, rnd):
    e = S.e; ty = rnd.choice([0, 1, 0, 1, 2, 7, 0x0fffffff, 0x3fffffff, 0xffffffff, rnd.getrandbits(32)])
    w, h = rnd.choice([(1920, 1080), (2560, 1440), (640, 360)])
    if rnd.random() < 0.3:   # (ty + 1) * w * h wraps to the lowest bit of w * h: a tiny, valid looking size
        low = w * h & -(w * h); ty = (pow(w * h // low, -1, (1 << 32) // low) - 1) & M
    e.write(KVA, struct.pack("<8I", 1, ty, 0, 0x02000000, 0x02400000, 0, 0, 0))
    size = 0x400000 + rnd.choice([w * h, w * h - 1, 2 * w * h, 2 * w * h - 1])   # reserved memory: ends at / before the second buffer's end
    e.write(e.symaddr["tx_isp_rmem_window"], struct.pack("<iII", 1, 0x02000000, size))
    e.write(e.symaddr["tisp_par_info_storage"], struct.pack("<II", w, h)); r = e.call("t41_raw_check_paddr", KVA)
    ok = ty <= 1 and 0x400000 + (ty + 1) * w * h <= size
    return r.stop is None and r.v0 & M == (0 if ok else -22 & M)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=200); ap.add_argument("--seed", type=int, default=2161)
    a = ap.parse_args(); rnd = random.Random(a.seed); bad = 0; S = Side(a.ours); par = S.e.symaddr["tparamsP_storage"]
    S.e.write(par, struct.pack("<I", KVA + 0x1000))
    for k in (0, 1, 2, 500): bad += not wdr(S, k)
    bw = bad
    for _ in range(a.n): bad += not raw(S, rnd)
    print("model_t41_bounded_2161: 4 + %d cases, %d mismatches (wdr %d)" % (a.n, bad, bw)); sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
