#!/usr/bin/env python3
"""oracle_t41_raw_row_1385.py STOCK_T41_KO HOST_BIN [--n 3000] [--seed 1385]

openimp #1385: the T41 RAW row control (tuning control 0x80000a9).  Stock tisp_s_raw_row_control
(tx-isp-t41.ko 1.2.5 md5 4bf4e6fb 0x6e57c) -> tisp_raw_set_row_control (0x6b848) in Unicorn against ours
(HOST_BIN from tests/t41_raw_row/raw_row_host.c, the two functions cut from driver/t41/tx_isp_t41_recovered.c)
on the same state: rpars[1..3], tisp_par_info[0], [1], [30], the 36-byte request.  Trapped on both sides and
logged in order: system_reg_write (reg, value), private_msleep, the completion waits (offset in rpars),
tisp_ddr_to_isp_raw / tisp_isp_to_ddr_raw (the 11 words they get), isp_printf.  Compared: the call log, the
return value and rpars[1..3] after the call.  Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("host")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1385)
a = ap.parse_args(); rnd = random.Random(a.seed)
e = KoEmu(a.stock)
for n in ("tisp_s_raw_row_control", "system_reg_write", "private_msleep", "private_wait_for_completion_interruptible",
          "tisp_ddr_to_isp_raw", "tisp_isp_to_ddr_raw", "isp_printf", "rpars", "tisp_par_info"):
    if n not in e.symaddr: sys.exit("no symbol %s" % n)
RP = e.alloc(48); REQ = e.alloc(64)
log = []
def trap(fn):
    def h(uc, addr, size, ud):
        r = fn(e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))
        uc.reg_write(UC_MIPS_REG_V0, r or 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
    return h
def words(p): return " ".join("%#x" % w if w else "0" for w in struct.unpack("<11I", e.read(p, 44)))
hooks = {
    "system_reg_write": lambda a0, a1: log.append("W %#x %#x" % (a0, a1)),
    "private_msleep": lambda a0, a1: log.append("S %d" % a0),
    "private_wait_for_completion_interruptible": lambda a0, a1: log.append("C %d" % (a0 - RP)),
    "tisp_ddr_to_isp_raw": lambda a0, a1: log.append("D " + words(a1)),
    "tisp_isp_to_ddr_raw": lambda a0, a1: log.append("I " + words(a1)),
    "isp_printf": lambda a0, a1: log.append("P"),
}
for n, f in hooks.items():
    ad = e.addr(n); e.uc.hook_add(UC_HOOK_CODE, trap(f), begin=ad, end=ad)

def norm(lines):  # tokens as integers: C printf "%#x" prints 0 as "0", python as "0x0"
    return [tuple(int(t, 0) if t[0].isdigit() else t for t in l.split()) for l in lines]
def pick(lst): return rnd.choice(lst)
cases = []
for i in range(a.n):
    rp = [pick((0, 1, 2, rnd.getrandbits(32))) for _ in range(3)]
    par = [pick((1920, 2560, rnd.getrandbits(16))), pick((1080, 1440, rnd.getrandbits(16))), pick((0, 1, rnd.getrandbits(32)))]
    req = [rnd.getrandbits(32) for _ in range(9)]
    req[0] = pick((0, 1, 1, 2, req[0]))
    req[2] = pick((0, 1, 2, req[2])); req[6] = pick((0, 1, 2, req[6]))
    req[4] = pick((0, 0, req[4])); req[8] = pick((0, 0, req[8]))
    if i % 5 == 0: req[2] = rp[1] if rnd.random() < .5 else req[2]
    if i % 7 == 0: req[0] = rp[0]
    ch = rnd.getrandbits(1)
    cases.append((ch, rp, par, req))

inp = "".join("%d %s %s %s\n" % (ch, " ".join(map(str, rp)), " ".join(map(str, par)), " ".join(map(str, req)))
              for ch, rp, par, req in cases)
out = subprocess.run([a.host], input=inp.encode(), capture_output=True, check=True).stdout.decode().split("\n")
host = []; cur = []
for line in out:
    if not line: continue
    cur.append(line)
    if line.startswith("R "): host.append(cur); cur = []
if len(host) != len(cases): sys.exit("host harness gave %d results for %d cases" % (len(host), len(cases)))
bad = 0
for k, (ch, rp, par, req) in enumerate(cases):
    e.write(e.addr("rpars"), struct.pack("<I", RP)); e.write(RP, struct.pack("<4I", 0, *rp) + b"\0" * 32)
    pi = e.addr("tisp_par_info"); e.write(pi, struct.pack("<2I", par[0], par[1])); e.write(pi + 120, struct.pack("<I", par[2]))
    e.write(REQ, struct.pack("<9I", *req)); log.clear()
    r = e.call("tisp_s_raw_row_control", ch, REQ)
    if r.stop: sys.exit("case %d: vendor run stopped: %s" % (k, r.stop))
    rp_after = struct.unpack("<3I", e.read(RP + 4, 12))
    vend = log + ["R %#x %d %d %d" % ((r.v0 & 0xffffffff,) + rp_after)]
    vend, hl = norm(vend), norm(host[k])
    if vend != hl:
        bad += 1
        if bad <= 5: print("case %d mismatch (ch %d rp %s par %s req %s)\n vendor %s\n ours   %s" % (k, ch, rp, par, req, vend, hl))
print("oracle_t41_raw_row_1385: %d cases, %d mismatches" % (len(cases), bad))
sys.exit(1 if bad else 0)
