#!/usr/bin/env python3
"""oracle_t41_wdr_process.py STOCK_T41_KO OUR_RECOVERED_O [--n 600] [--seed 1]

openimp #1165: stock tisp_wdr_process (tx-isp-t41.ko md5 4bf4e6fb, nm 0x3bc28) against ours (tisp_wdr_process of a
mipsel build of driver/t41/tx_isp_t41_recovered.c, the .o: the module link drops the local symbols) in Unicorn.
Globals are resolved by symbol name on both sides (stock .bss: deghost_en_flag_tmp 0x3ed0, deghost_en 0x3ed1,
stat_en 0x3ed2, wdr_frm_num 0x3ed3, tgain_wdr_s 0x3ed8 (u64; ours: high word in t41_tgain_wdr_s_hi), ev_wdr_s,
ev_wdr_l, wdr_ev_changed, wdr_count, wdr_info).  The callees Tiziano_wdr_deghost_fpga, Tiziano_wdr_fusion_fpga,
tisp_wdr_params_hard_refresh, tisp_wdr_softout_reg_refresh and system_reg_write are hooked at their entry: the
calls (name + a0/a1) are logged and compared; the fusion hook writes a per-case random deghost_en byte (stock
re-reads it after the call).  Compared after every call: parameter block, exposure block, output block, the byte
globals, wdr_count and the call log.  Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

CALLEES = ("Tiziano_wdr_deghost_fpga", "Tiziano_wdr_fusion_fpga", "tisp_wdr_params_hard_refresh",
           "tisp_wdr_softout_reg_refresh", "system_reg_write")
BYTES = ("deghost_en_flag_tmp", "deghost_en", "stat_en", "wdr_frm_num", "wdr_ev_changed")
PAR, EV, OUT = 0x800, 128, 0x500
sides = []
for k, path in enumerate((a.stock, a.ours)):
    e = KoEmu(path, max_insns=2_000_000)
    need = CALLEES + BYTES + ("tgain_wdr_s", "ev_wdr_s", "ev_wdr_l", "wdr_count", "wdr_info", "tisp_wdr_process")
    need += () if k == 0 else ("t41_tgain_wdr_s_hi",)
    for n in need:
        if n not in e.symaddr:
            sys.exit("%s: no symbol %s" % (path, n))
    e.log = []; e.dg_after = 1
    def hook(uc, addr, size, ud, e=e):
        name = e.fn_at.get(addr)
        if name is None: return
        e.log.append((name, e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1) if name == "system_reg_write" else 0))
        if name == "Tiziano_wdr_fusion_fpga":
            e.write(e.addr("deghost_en"), bytes([e.dg_after]))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    e.fn_at = {e.addr(n): n for n in CALLEES}
    for ad in e.fn_at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    infos, blocks = [], []
    for ch in range(2):
        info, par, ev, out = e.alloc(64), e.alloc(PAR), e.alloc(EV), e.alloc(OUT)
        e.write(info + 12, struct.pack("<III", par, ev, out))
        e.write(e.addr("wdr_info") + 4 * ch, struct.pack("<I", info))
        blocks.append((par, ev, out))
    sides.append((e, blocks))

rnd = random.Random(a.seed)
bad = 0; cov = {"dg_path": 0, "ev_changed": 0, "flag_tmp": 0, "mode1": 0, "mode0": 0, "count_wrap": 0}
for k in range(a.n):
    ch = rnd.getrandbits(1)
    par = bytearray(rnd.getrandbits(8) for _ in range(PAR))
    par[1827] = rnd.choice([1, 1, 1, 0, 3]); par[1828] = rnd.getrandbits(8)
    for off, ch_ in ((490, [0, 1, 1, 2, 0xffff]), (502, [0, 1, 2]), (504, [0, 1, 2]), (510, [0, 5, 100, 0xffff])):
        struct.pack_into("<H", par, off, rnd.choice(ch_) if rnd.random() < 0.85 else rnd.getrandbits(16))
    ev = bytes(rnd.getrandbits(8) for _ in range(EV)); out = bytes(rnd.getrandbits(8) for _ in range(OUT))
    g = {"deghost_en_flag_tmp": rnd.choice([0, 1, 2]), "deghost_en": rnd.getrandbits(8), "stat_en": rnd.getrandbits(8),
         "wdr_frm_num": rnd.choice([0, 1, 0xff, 7]), "wdr_ev_changed": rnd.choice([1, 0, 2])}
    tlo = rnd.choice([0, 1, 50, 200, rnd.getrandbits(32)]); thi = rnd.choice([0, 0, 0, 1, rnd.getrandbits(32)])
    evs, evl = rnd.getrandbits(32), rnd.getrandbits(32)
    cnt = rnd.choice([28, 29, 0, 5, rnd.getrandbits(32)])
    dg_after = rnd.choice([1, 1, 0, 2])
    res = []
    for si, (e, blocks) in enumerate(sides):
        pb, eb, ob = blocks[ch]
        e.write(pb, par); e.write(eb, ev); e.write(ob, out)
        for n, v in g.items(): e.write(e.addr(n), bytes([v]))
        e.write(e.addr("ev_wdr_s"), struct.pack("<I", evs)); e.write(e.addr("ev_wdr_l"), struct.pack("<I", evl))
        e.write(e.addr("wdr_count"), struct.pack("<I", cnt))
        if si == 0: e.write(e.addr("tgain_wdr_s"), struct.pack("<II", tlo, thi))
        else: e.write(e.addr("tgain_wdr_s"), struct.pack("<I", tlo)); e.write(e.addr("t41_tgain_wdr_s_hi"), struct.pack("<I", thi))
        e.log = []; e.dg_after = dg_after
        r = e.call("tisp_wdr_process", ch)
        if r.stop or e.unmapped:
            sys.exit("tisp_wdr_process stopped (%s): %s %s" % (("stock", "ours")[si], r.stop, e.unmapped))
        res.append([e.read(pb, PAR), e.read(eb, EV), e.read(ob, OUT)] + [e.read(e.addr(n), 1) for n in BYTES]
                   + [e.read(e.addr("wdr_count"), 4), list(e.log), r.v0])
    cov["dg_path"] += dg_after == 1; cov["ev_changed"] += g["wdr_ev_changed"] == 1; cov["flag_tmp"] += g["deghost_en_flag_tmp"] == 1
    cov["mode1"] += dg_after == 1 and par[1827] == 1 and par[490] == 1 and par[491] == 0
    cov["mode0"] += dg_after == 1 and par[1827] == 1 and par[490] == 0 and par[491] == 0
    cov["count_wrap"] += cnt == 29
    if res[0] != res[1]:
        bad += 1
        if bad <= 5:
            names = ["par", "ev", "out"] + list(BYTES) + ["wdr_count", "calls", "ret"]
            print("MISMATCH case %d: %s" % (k, [names[i] for i in range(len(names)) if res[0][i] != res[1][i]]))
# the two writers of ev_wdr_s / ev_wdr_l (stock 0x3703c / 0x37000): u64 [2], (a3:a2) >> 10, wdr_ev_changed = 1
evbad = 0
for k in range(a.n):
    fn = rnd.choice(("tisp_wdr_short_ev_update", "tisp_wdr_long_ev_update")); ch = rnd.getrandbits(1)
    lo, hi = rnd.getrandbits(32), rnd.choice([0, rnd.getrandbits(32)]); old = bytes(rnd.getrandbits(8) for _ in range(32))
    res = []
    for e, _ in sides:
        e.write(e.addr("ev_wdr_s"), old[:16]); e.write(e.addr("ev_wdr_l"), old[16:]); e.write(e.addr("wdr_ev_changed"), b"\0")
        r = e.call(fn, ch, 0, lo, hi)
        if r.stop or e.unmapped: sys.exit("%s stopped: %s %s" % (fn, r.stop, e.unmapped))
        res.append((e.read(e.addr("ev_wdr_s"), 16), e.read(e.addr("ev_wdr_l"), 16), e.read(e.addr("wdr_ev_changed"), 1), r.v0))
    evbad += res[0] != res[1]
print("oracle_t41_wdr_ev_update: %d cases, %d mismatches" % (a.n, evbad)); bad += evbad
print("oracle_t41_wdr_process: %d cases, %d mismatches (%s)" % (a.n, bad, ", ".join("%s %d" % kv for kv in cov.items())))
sys.exit(1 if bad else 0)
