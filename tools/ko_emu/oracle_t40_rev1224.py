#!/usr/bin/env python3
"""oracle_t40_rev1224.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 400] [--seed 1224] [--only KEY[,KEY]] [--mutants K] [--list]

Proofs for the T40 fixes of the 2026-12-24 driver review (openimp #2115 ...), on the hand-oracle harness of
oracle_t40_ho1224.py with the mutant time limit of oracle_t40_fix1224.py (same comparison: stop reason, return value,
ordered callee log with rendered log lines, all objects; --mutants K single-instruction mutants of OUR function must die).
  settle   settle_time_cal (#2115: windows 300..399 -> 8, 400..499 -> 11, stock 0x87dc / 0x87ec)
  cfgload  Tzn_Msca_cfg_load (#2116: its post-scale crop block 0x6c6e8..0x6c7bc is the helper t40_msca_crop_words
           that the default MSCA programming now uses as well)
  explist  tisp_ae_api_get_exp_list (#2118: the ladder is the pointer at ctx + 348, stock 0x2ce8c)
  vin      vin_s_stream (#2123: stream mode at attr + 0x13c, video ops at ops + 4, stock 0x64e4)
  vinrel   subdev_sensor_ops_release_all_sensor (#2123: puts the adapter, unregisters the i2c client, stock 0x7368)
  corerel  ispcore_sensor_ops_release_all_sensor (#2123: first entry of the sensor-ops table, with the subdev, stock 0x75ae8)
  csislake tx_isp_csi_slake_subdev (#2123: stream off / core off with {0, channel}, state lock, stock 0x9370)
  csiioctl csi_sensor_ops_ioctl (#2123: 0 for an unknown command, stock 0x90c8)
  vicioctl vic_sensor_ops_ioctl (#2123: 0x200000e writes VIC register 0, 0x200000f starts both VICs, stock 0x6078)
Nothing of the vendor module is stored here.
"""
import os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t40_fix1224  # noqa: F401  (installs the mutant time limit into the harness)
import oracle_t40_ho1224 as H

# first every window edge of the stock table on both sides (the mutant check replays the first 150 cases, so an
# immediate + 1 of any bound meets its edge value), then random rates (also negative / huge as unsigned)
WIN = ((80, 30), (110, 40), (150, 150), (300, 100), (400, 100), (500, 100), (600, 100), (700, 100), (800, 200),
       (1000, 200), (1200, 200), (1400, 200), (1600, 200), (1800, 200), (2000, 200), (2200, 200))
EDGE = sorted({v for lo, sp in WIN for v in (lo - 1, lo, lo + sp - 1, lo + sp)} | {0, 0x7fffffff, 0x80000000, H.M})
_k = [0]
def g_settle(r):
    k = _k[0]; _k[0] += 1
    v = EDGE[k] if k < len(EDGE) else (r.randrange(0, 2600) if r.random() < 0.9 else r.randrange(1 << 32))
    return {"clk": v & H.M}

import struct
STATE = 0x744                           # mscaler_s0 / mscaler_s1: 1860 bytes, 3 channel records of 616 bytes
def g_cfgload(r):
    """a channel state as the set-fmt path leaves it, with sizes near and beyond the edges of every stock check"""
    st = bytearray(r.randbytes(STATE)); u16 = lambda o, v: struct.pack_into("<H", st, o, v & 0xffff)
    iw, ih = r.choice([(1920, 1080), (2560, 1440), (3840, 2160), (r.randrange(64, 4100), r.randrange(64, 2200))])
    u16(0, iw); u16(2, ih); struct.pack_into("<I", st, 4, r.choice([0, 0, r.randrange(1 << 16)]) & r.choice([0xffff, 0x3333, 0x1111]))
    for k in range(3):
        b = k * 616
        st[b + 8] = r.choice([0, 1, 1, 1, r.randrange(256)])
        # 3840 / 1280 / 640: the line-buffer limits of the 0x1602c word (ch0 / ch1 / ch2), both sides
        rw = r.choice([iw, iw // 2, 640, 641, 1280, 1281, 3840, 3841, r.randrange(8, 4000)]); rh = r.choice([ih, ih // 2, 360, 720, r.randrange(8, 2200)])
        u16(b + 10, rh); u16(b + 12, rw)
        fx = r.choice([0, 0, r.randrange(0, iw)]); fy = r.choice([0, 0, r.randrange(0, ih)])
        u16(b + 20, fx); u16(b + 22, fy)
        u16(b + 24, r.choice([iw - fx, r.randrange(0, iw + 64)])); u16(b + 26, r.choice([ih - fy, r.randrange(0, ih + 64)]))
        cx = r.choice([0, 0, r.randrange(0, rw + 8)]); cy = r.choice([0, 0, r.randrange(0, rh + 8)])
        u16(b + 28, cx); u16(b + 30, cy)
        u16(b + 32, r.choice([rw - cx, rw, r.randrange(0, rw + 64)])); u16(b + 34, r.choice([rh - cy, rh, r.randrange(0, rh + 64)]))
        if r.random() < 0.7: u16(b + 616, 0)                 # stride override off (next record +0)
    # the 0x1602c flag bytes (+14 / +15 per record) are 0 / 1 in practice; full random bytes would hide its bits 8..10
    for o in (14, 15, 630, 631, 1246, 1247):
        if r.random() < 0.85: st[o] = r.choice([0, 1])
    return {"st": bytes(st), "s0": r.randbytes(STATE), "s1": r.randbytes(STATE), "grp": r.choice([0, 0, 1, 1, 2, 3])}
def b_cfgload(s, c):
    s.e.write(s.e.symaddr["mscaler_s0"], c["s0"]); s.e.write(s.e.symaddr["mscaler_s1"], c["s1"])
    return (c["grp"], s.new(c["st"]))

# tisp_ae_api_get_exp_list: stock reads its AE context in .bss (main +14624, sec +14268) and the cache pointer from a
# .rodata table (+5604); ours from pstMainAeOri / pstSecAeOri and ae_cache.  Both get the same bytes; our own pointer
# checks (regtrace_is_kernel_ptr, beyond vendor) are answered "valid" for every mapped emulator address.
def secbase(e, name): return next(b for i, b in e.secbase.items() if e.secname[i] == name)
def g_explist(r):
    return {"bank": r.choice([0, 1, 0, 1, 2, 3, r.randrange(2, 1 << 32)]), "ctx": r.randbytes(356), "cache": r.randbytes(712 + 256), "ladder": r.randbytes(256),
            "ctrl": r.randbytes(16), "out": r.randbytes(4 + 320)}
def b_explist(s, c):
    e = s.e; bank = c["bank"]; ctx = bytearray(c["ctx"])
    ladder = s.new(c["ladder"]); ctrl = s.new(c["ctrl"]); cache = s.new(c["cache"])
    struct.pack_into("<I", ctx, 4, ctrl); struct.pack_into("<I", ctx, 348, ladder)
    if bank >= 2: pass
    elif s.ours:
        e.write(e.symaddr["pstSecAeOri_storage" if bank else "pstMainAeOri_storage"], bytes(ctx))
        e.write(e.symaddr["ae_cache"] + 4 * bank, struct.pack("<I", cache))
    else:
        e.write(secbase(e, ".bss") + (14268 if bank else 14624), bytes(ctx))
        ent = H.r32(e.read(secbase(e, ".rodata") + 5604 + 4 * bank, 4)); e.write(ent, c["cache"])
    out = s.new(c["out"]); return (bank, out, out + 4)

def m_explist(self, f, c):
    """bank >= 2: stock indexes past its two-entry cache table (no stock result to compare); ours has no AE cache
    there and returns -1 without writing (beyond vendor).  The stock side gets that expectation."""
    if c["bank"] < 2: return None
    e = self.e; e.heap_reset(); self.c = c; self.log = []; self.objs = []; self.late = {}
    f["build"](self, c)
    return (None, -1 & H.M, (), tuple(e.read(a, n) for a, n in self.objs))
_run2 = H.Side.run
def run2(self, f, c):
    if not self.ours and f.get("stock_model"):
        r = f["stock_model"](self, f, c)
        if r is not None: return r
    return _run2(self, f, c)
H.Side.run = run2

_init = H.Side.__init__
def side_init(self, path, traps, ours=False):
    _init(self, path, traps, ours)
    self.e.hle["fp0"] = lambda _: self.h_fp0(_)
    if ours and "regtrace_is_kernel_ptr" in self.e.symaddr:
        e = self.e; e.stubname[e.symaddr["regtrace_is_kernel_ptr"]] = "regtrace_is_kernel_ptr"
        e.hle["regtrace_is_kernel_ptr"] = lambda _: (1 if (H.BASE <= self.a(1)[0] < e.end or H.HEAP <= self.a(1)[0] < H.HEAP + 0x1000000)
                                                    and not self.a(1)[0] & 3 else 0, self.g(H.UC_MIPS_REG_V1))
H.Side.__init__ = side_init

# vin_s_stream: VIN device (sensor[3] +0x11c, state[3] +0x138, input_num +0x148), sensors (ops +0xfc, attr +0x304),
# ops {core, video}, core fsync +0xc, video s_stream +0; callbacks answer 0 / error codes from the case seed.
H.RV["fp0"] = [0, 0, 0, -515 & H.M, -22 & H.M, 5]
def h_fp0(self, _):
    """callback: logged with both arguments as the harness compares them, plus whether the second one is word aligned
    (the fsync value slot is a stack word: a misaligned slot pointer would be the same 'stack' value otherwise)"""
    rv = self.plan("fp0"); a0, a1 = self.a(2); self.log.append(("fp0", a0, a1, a1 & 3))
    return (rv, self.g(H.UC_MIPS_REG_V1))
H.Side.h_fp0 = h_fp0
def g_vin(r):
    n = r.choice([1, 2, 3]); vinum = r.randrange(3)
    sens = []
    for i in range(3):
        sens.append(None if r.random() < 0.15 else {"blob": r.randbytes(0x320), "mode": r.choice([0, 1, 2, 2, 3, r.randrange(1 << 32)]),
                    "core": r.random() < 0.85, "fsync": r.random() < 0.85, "video": r.random() < 0.85, "sst": r.random() < 0.85})
    if sens[vinum] and sens[vinum]["mode"] == 2:          # stock reads attr of every input before its NULL test (0x6670)
        for i in range(n):
            if sens[i] is None: sens[i] = dict(sens[vinum], blob=r.randbytes(0x320), mode=r.choice([0, 1, 2]))
    c = {"n": n, "vinum": vinum, "sens": sens, "en": r.choice([0, 1, 1, r.randrange(1 << 32)]),
         "state": [r.choice([2, 3, 4, 4, r.randrange(1 << 32)]) for _ in range(3)], "vin": r.randbytes(0x160)}
    if r.random() < 0.2 and n > 1:                        # all-inputs mode with an empty input: see m_vin
        c["vinum"] = n - 1; d = sens[n - 1] or dict(blob=r.randbytes(0x320), core=1, fsync=1, video=1, sst=1)
        sens[n - 1] = dict(d, mode=2); sens[r.randrange(n - 1)] = None; c["null2"] = 1
    return c
def m_vin(self, f, c):
    """all-inputs mode with an empty input: stock reads the attribute of the empty input (0x6670, oops); ours gives
    -19 for it (beyond vendor).  The stock side gets ours expected from the stock flow with that one change."""
    if not c.get("null2"): return None
    e = self.e; e.heap_reset(); self.c = c; self.log = []; self.objs = []; self.late = {}
    vin, init = f["build"](self, c); ptr = struct.unpack("<3I", e.read(vin + 0x11c, 12)); log = []
    def cb(a0, a1):
        k = sum(1 for x in log if x[0] == "fp0"); log.append(("fp0", a0, a1, a1 & 3))
        return random.Random("%d/%s/%d" % (c["seed"], "fp0", k)).choice(H.RV["fp0"])
    en, v = c["en"] & H.M, c["vinum"]; st = c["state"][v] & H.M; ret = 0; slot = H.STACK_TOP - 0x1000 - 0x20
    if not ((st == 4) if en else (st != 4)):
        for i in range(c["n"]):
            d = c["sens"][i]
            ret = -19 if d is None else (cb(ptr[i], init) if d["video"] and d["sst"] else -515)
        for i in range(c["n"]):
            d = c["sens"][i]
            if d is None: ret = -19
            elif d["mode"] & H.M: ret = cb(ptr[i], slot) if d["core"] and d["fsync"] else -515
        if not ret & H.M: e.write(vin + 0x138 + 4 * v, struct.pack("<I", 4 if en else 3))
    else: ret = 0
    return (None, ret & H.M, tuple(log), tuple(e.read(a, n) for a, n in self.objs))
def b_vin(s, c):
    vin = bytearray(c["vin"]); ptr = []
    for d in c["sens"]:
        if d is None: ptr.append(0); continue
        core = s.new(bytes(12) + struct.pack("<I", H.FP if d["fsync"] else 0)) if d["core"] else 0
        video = s.new(struct.pack("<I", H.FP if d["sst"] else 0)) if d["video"] else 0
        ops = s.new(struct.pack("<2I", core, video)); attr = s.new(bytes(0x13c) + struct.pack("<I", d["mode"] & H.M))
        b = bytearray(d["blob"]); struct.pack_into("<I", b, 0xfc, ops); struct.pack_into("<I", b, 0x304, attr); ptr.append(s.new(bytes(b)))
    struct.pack_into("<3I", vin, 0x11c, *ptr); struct.pack_into("<3I", vin, 0x138, *[x & H.M for x in c["state"]])
    struct.pack_into("<I", vin, 0x148, c["n"])
    return (s.new(bytes(vin)), s.new(struct.pack("<2I", c["en"] & H.M, c["vinum"])))

# --- release / slake / ioctl legs (#2123)
BADP = [None] * 12 + [0, 0xfffff001, H.M]
def g_vinrel(r):
    k = r.choice([0, 1, 1, 2, 3])
    return {"sd": r.randbytes(0x200), "st": r.choice([1, 2, 2, 3, 4, r.randrange(1 << 32)]), "null": r.random() < 0.05,
            "n": [(r.randbytes(0x80), r.choice([1, 1, 1, 1, 2, 2, 0, 3, r.randrange(1 << 32)]), r.choice([0, 1, 1, r.randrange(1, 1 << 30) * 4]), r.randbytes(0x40)) for _ in range(k)]}
def b_vinrel(s, c):
    sd = s.new(c["sd"]); s.e.write(sd + 312, H.u32(c["st"])); ent = []
    for blob, bus, ad, cl in c["n"]:
        client = s.new(cl); s.e.write(client + 24, H.u32(ad)); p = s.new(blob); s.e.write(p, H.u32(client)); s.e.write(p + 0x3c, H.u32(bus)); ent.append(p)
    H.lst(s, sd + 0x114, ent, 0x14); return (0 if c["null"] else sd,)
def g_corerel(r):
    return {"core": r.randbytes(0x100), "sl": [r.choice(["none", "none", "nosens", "nofn", "fn", "fn"]) for _ in range(16)], "blob": r.randbytes(0x110)}
def b_corerel(s, c):
    core = s.new(c["core"])
    for i, k in enumerate(c["sl"]):
        if k == "none": s.e.write(core + 60 + 4 * i, H.u32(0)); continue
        tab = 0 if k == "nosens" else s.new(H.u32(H.FP if k == "fn" else 0, 0x1234, 0x5678)); rem = s.new(c["blob"])
        s.e.write(rem + 252, H.u32(s.new(H.u32(0, 0, 0, tab)))); s.e.write(core + 60 + 4 * i, H.u32(rem))
    return (core,)
def g_csislake(r):
    return {"sd": r.randbytes(0x400), "st": [r.choice([1, 2, 2, 3, 3, 4, 4, r.randrange(1 << 32)]) for _ in range(2)], "after": [r.choice([None, 3, 2]) for _ in range(4)],
            "clk": [r.randrange(1, 1 << 32) for _ in range(5)], "nclk": r.choice([0, 1, 2, 3, 5]), "clks": r.choice([None] * 8 + [0, 0xfffff001]), "bad": r.choice(BADP), "badd": r.choice(BADP)}
def b_csislake(s, c):
    e = s.e; sd = s.new(c["sd"]); dev = s.new(c["sd"][::-1]); s.slake = dev
    e.write(sd + 268, H.u32(dev if c["badd"] is None else c["badd"])); e.write(dev + 564, H.u32(*c["st"]))
    e.write(sd + 244, H.u32(s.new(H.u32(*c["clk"])) if c["clks"] is None else c["clks"], c["nclk"]))
    if s.ours: e.write(e.symaddr["regtrace_csi_clks_enabled"], H.u32(0))
    return (sd if c["bad"] is None else c["bad"],)
def h_csi_off(name, base):
    """stream off / core off: logged with the request words and both states; may move the state on like the real one"""
    def h(self, _):
        self.plan(name); sd, req = self.a(2); en, ch = struct.unpack("<2I", self.e.read(req, 8)); self.log.append((name, sd, en, ch))
        new = self.c["after"][base + ch] if ch < 2 else None
        if new is not None: self.e.write(self.slake + 564 + 4 * ch, H.u32(new))
        return (0, self.g(H.UC_MIPS_REG_V1))
    return h
H.Side.h_csi_video_s_stream = h_csi_off("csi_video_s_stream", 0)
H.Side.h_csi_core_ops_init = h_csi_off("csi_core_ops_init", 2)
H.NARGS.update({"private_i2c_put_adapter": 1, "private_i2c_unregister_device": 1, "private_clk_disable_unprepare": 1, "tx_isp_vic_start": 2, "ispvic_frame_get_raw": 2,
                "private_spin_unlock_irqrestore": 2})
def h_plock(self, _):
    """the saved flags go through the pointer in a1 and must come back in the unlock"""
    v = self.plan("__private_spin_lock_irqsave"); lock, fl = self.a(2); self.log.append(("__private_spin_lock_irqsave", lock))
    self.e.write(fl, H.u32(v)); return (0, self.g(H.UC_MIPS_REG_V1))
setattr(H.Side, "h___private_spin_lock_irqsave", h_plock)
H.RV["__private_spin_lock_irqsave"] = [0, 1, 0x2000ff01, 0x14001401]
H.RV.update({"tx_isp_vic_start": [0, 0, H.M, 7], "ispvic_frame_get_raw": [0, H.M, 5]})
def g_csiioctl(r):
    return {"sd": r.randbytes(0x300), "arg": r.randbytes(32), "cmd": r.choice([0x200000c, 0x200000c, 0x2000017, 0x2000017, 0x200000d, 0x2000016, 0x2000018, 0, r.randrange(1 << 32)]), "bad": r.choice(BADP)}
def b_csiioctl(s, c): return (s.new(c["sd"]) if c["bad"] is None else c["bad"], c["cmd"], s.new(c["arg"]))
def g_vicioctl(r):
    return {"sd": r.randbytes(0x200), "vic": r.randbytes(0x400), "arg": r.randbytes(32), "ch": r.choice([0, 1, 2, 3]), "bad": r.choice(BADP), "badv": r.choice(BADP),
            "cmd": r.choice([0x200000c, 0x200000e, 0x200000f, 0x2000013, 0x2000017, 0x2000018, 0x2000019, r.randrange(0x200000a, 0x200001c), r.randrange(1 << 32)]), "regs": r.randbytes(64)}
def b_vicioctl(s, c):
    e = s.e; vic = s.new(c["vic"]); regs = s.new(bytes(0x40000)); sd = s.new(c["sd"]); arg = s.new(c["arg"])
    for i in range(4): e.write(regs + (i << 16), c["regs"])
    e.write(vic + 232, H.u32(regs)); e.write(sd + 268, H.u32(vic if c["badv"] is None else c["badv"])); e.write(arg + 4, H.u32(c["ch"]))
    return (sd if c["bad"] is None else c["bad"], c["cmd"], arg)

H.FNS.update({
    "settle": dict(names=("settle_time_cal",), gen=g_settle, build=lambda s, c: (c["clk"],)),
    "cfgload": dict(names=("Tzn_Msca_cfg_load",), gen=g_cfgload, build=b_cfgload, traps=("system_reg_write",),
                    globals=(("mscaler_s0", STATE), ("mscaler_s1", STATE)), div=2),
    "explist": dict(names=("tisp_ae_api_get_exp_list",), gen=g_explist, build=b_explist, stock_model=m_explist),
    # corerel equiv_words: addiu s0,s0,-4 undoes a delay slot in a register that the epilogue restores
    # vin equiv_words: li a0,9 is the id of our flight-recorder mark (regtrace_fr_mark, not part of any comparison)
    "vin": dict(names=("vin_s_stream",), gen=g_vin, build=b_vin, equiv_words=(0x24040009,), stock_model=m_vin),
    "vinrel": dict(names=("subdev_sensor_ops_release_all_sensor",), gen=g_vinrel, build=b_vinrel, traps=("private_i2c_put_adapter", "private_i2c_unregister_device")),
    "corerel": dict(names=("ispcore_sensor_ops_release_all_sensor",), gen=g_corerel, build=b_corerel,
                    equiv_words=(0x2610fffc,)),
    "csislake": dict(names=("tx_isp_csi_slake_subdev",), gen=g_csislake, build=b_csislake,
                     traps=("csi_video_s_stream", "csi_core_ops_init", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore", "private_clk_disable_unprepare")),
    "csiioctl": dict(names=("csi_sensor_ops_ioctl",), gen=g_csiioctl, build=b_csiioctl, traps=("csi_phy_start",)),
    "vicioctl": dict(names=("vic_sensor_ops_ioctl",), gen=g_vicioctl, build=b_vicioctl, traps=("tx_isp_vic_start", "tx_isp_vic_index_cal", "ispvic_frame_get_raw")),
})
MINE = "settle,cfgload,explist,vin,vinrel,corerel,csislake,csiioctl,vicioctl"

# our helpers that a compared function calls: their mutants must die in the same comparison
MUTATE_TOO = {"Tzn_Msca_cfg_load": ("t40_msca_crop_words",), "vin_s_stream": ("t40_vin_call_s_stream", "t40_vin_call_fsync")}
_mut = H.mutants
def mutants(O, fn, k, rnd, differs, equiv, tmo=None):
    killed, n, alive, hung, capped = _mut(O, fn, k, rnd, differs, equiv, tmo)
    for extra in MUTATE_TOO.get(fn, ()):
        a, b, c, d, e = _mut(O, extra, k, rnd, differs, {}, tmo); killed += a; n += b; alive += [extra + x for x in c]
        hung += [extra + x for x in d]; capped += [extra + x for x in e]
    return killed, n, alive, hung, capped
H.mutants = mutants

if __name__ == "__main__":
    if "--only" not in sys.argv and "--list" not in sys.argv: sys.argv += ["--only", MINE]
    sys.modules["__main__"].__doc__ = __doc__
    H.main()
