#!/usr/bin/env python3
"""oracle_t41_antiflick.py STOCK_T41_KO HOST_BIN [--n 300] [--seed 1259]

openimp #1259: anti-flicker with the vendor AE.  Stock tisp_ae_api_set_antiflick (tx-isp-t41.ko md5 10534b89,
nm 0x2b798) and tisp_ae_api_get_antiflick (0x2b728) in Unicorn against t41_vae_antiflick_apply / _read of
driver/t41/tx_isp_t41_recovered.c (HOST_BIN from tests/t41_antiflick/antiflick_host.c) on the same random AE bank
(ae_info[0][0], 2320 bytes) and AE cache (ae_cache[0], 1672 bytes), modes 0/1/2 x 50/60 Hz.  The callee
tisp_ae_clac_deflicker_cfg (generated bit-exact in tx_isp_t41_vae_gen.inc) is hooked at its entry on both sides:
call count and channel are compared.  Compared: every bank and cache byte after the set, the get result.
Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("stock"); ap.add_argument("host")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1259)
a = ap.parse_args(); rnd = random.Random(a.seed)
e = KoEmu(a.stock)
for n in ("tisp_ae_api_set_antiflick", "tisp_ae_api_get_antiflick", "tisp_ae_clac_deflicker_cfg", "ae_info", "ae_cache", "tparamsP"):
    if n not in e.symaddr: sys.exit("no symbol %s" % n)
PAR = e.alloc(2320 + 104); BANK = PAR + 104; CACHE = e.alloc(1672); INFO = e.alloc(16); ATTR = e.alloc(8); OUT = e.alloc(8)
df = []
def on_df(uc, addr, size, ud):
    df.append(e.get_reg(UC_MIPS_REG_A0)); uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
ad = e.addr("tisp_ae_clac_deflicker_cfg"); e.uc.hook_add(UC_HOOK_CODE, on_df, begin=ad, end=ad)
bad = 0
for i in range(a.n):
    bank = bytearray(rnd.getrandbits(8) for _ in range(2320)); cache = bytearray(rnd.getrandbits(8) for _ in range(1672))
    if i % 4 == 0: struct.pack_into("<H", bank, 1952, 0)
    mode = i % 3; freq = (50, 60)[(i // 3) % 2] if mode else rnd.choice((0, 50, 60))
    e.write(BANK, bytes(bank)); e.write(CACHE, bytes(cache)); e.write(INFO, struct.pack("<4I", BANK, 0, 0, 0))
    e.write(e.addr("ae_info"), struct.pack("<I", INFO)); e.write(e.addr("ae_cache"), struct.pack("<I", CACHE))
    e.write(e.addr("tparamsP"), struct.pack("<I", PAR))
    e.write(ATTR, struct.pack("<IBBBB", mode, freq, 0, 0, 0)); df.clear()
    r = e.call("tisp_ae_api_set_antiflick", 0, ATTR)
    vb, vc, vdf = e.read(BANK, 2320), e.read(CACHE, 1672), list(df)
    e.write(OUT, b"\xa5" * 8); r2 = e.call("tisp_ae_api_get_antiflick", 0, OUT)
    gm, gf = struct.unpack("<IB", e.read(OUT, 5))
    if r.stop or r2.stop: print("case %d: emulation stop %s %s" % (i, r.stop, r2.stop)); bad += 1; continue
    o = subprocess.run([a.host], input=bytes(bank) + bytes(cache) + struct.pack("<2I", mode, freq), capture_output=True).stdout
    if len(o) != 2320 + 1672 + 16: print("case %d: host harness failed" % i); bad += 1; continue
    hb, hc = o[:2320], o[2320:3992]; ncall, a0, hm, hf = struct.unpack("<4I", o[3992:])
    diff = [k for k in range(2320) if hb[k] != vb[k]][:6]; cdiff = [k for k in range(1672) if hc[k] != vc[k]][:6]
    if diff or cdiff or (ncall, a0) != (len(vdf), vdf[0] if vdf else 0) or (hm, hf) != (gm, gf):
        bad += 1
        if bad <= 8: print("case %d mode %d freq %d: bank %s cache %s deflicker ours %d/%d stock %s get ours %d/%d stock %d/%d" % (
            i, mode, freq, diff, cdiff, ncall, a0, vdf, hm, hf, gm, gf))
print("oracle_t41_antiflick: %d cases, %d differ" % (a.n, bad))
sys.exit(1 if bad else 0)
