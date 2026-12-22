#!/usr/bin/env python3
"""oracle_t40_core_misc_539.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 600] [--seed 1] [--only ioctl,streamoff,slake,raw]

openimp #539: four stock functions of tx-isp-t40.ko b311092b against ours (a -fno-inline build of
driver/t40/tx_isp_t40_recovered.c, tests/t40_recovered_o.sh --noinline) in Unicorn.  Every callee and every
function pointer the code calls is trapped on both sides and logged with its arguments; the objects live at the
same heap addresses in both emulators, so pointers compare as numbers.  Pages 0 and 0xfffff000 are mapped (zero)
so the stock NULL pointer paths run instead of stopping (page 0 is part of the compare).

ioctl     ispcore_core_ops_ioctl (0x7c530): subdev with ops table (+252), core block (+268, tuning at +992), the 16
          linked subdevs (+60..+120); commands 0x1000000..0x1000005 and others; callbacks return 0, -515 or junk.
          Ours hands command 0x1000004 to regtrace_t40_tuning_event_call_arg (logged like the stock tuning call).
streamoff ispcore_frame_channel_streamoff (0x76200): pad (+0 subdev, +7 state, +32 channel), channel block, core
          block with the bypass flag / callback slot of the channel, frame source block.
slake     tx_isp_vin_slake_subdev (0x74b8): counter +324, the three input states +312.., sensor list +276; the
          stream / init callees change the state word the way the case says.
raw       ispvic_frame_get_raw (0x5e98): request (address, width, height, bits, index), VIC block, register page,
          the dma sync hook of mips_dma_map_ops (+36), completion result.
Compared: low return word, call log, every object.  Coverage: every stock instruction of the chosen functions.
Exit 0 = all equal + full cover.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_SP)

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--only", default="ioctl,streamoff,slake,raw")
a = ap.parse_args()
FN = {"ioctl": ("ispcore_core_ops_ioctl", 0x7c530), "streamoff": ("ispcore_frame_channel_streamoff", 0x76200),
      "slake": ("tx_isp_vin_slake_subdev", 0x74b8), "raw": ("ispvic_frame_get_raw", 0x5e98)}
ONLY = a.only.split(",")
ERR = 0xfffff001
NCB = 24


def cstr(e, p):
    try: return e.read(p, 96).split(b"\0")[0].decode("latin1")
    except Exception: return "?%#x" % p


def setup(path, ours):
    e = KoEmu(path, hle={}, max_insns=400000)
    e.ours = ours; e.log = []; e.case = None
    for page in (0, 0xfffff000):
        try: e.uc.mem_map(page, 0x1000)
        except Exception: pass
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    SP = lambda k: struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + k, 4))[0]
    W = lambda p: struct.unpack("<I", e.read(p, 4))[0]
    at = {}
    # callbacks reached through function pointers: one "jr ra" slot each
    e.cb = []
    for i in range(NCB):
        p = e.alloc(16, struct.pack("<II", 0x03e00008, 0)); e.cb.append(p)
        def f(e, i=i):
            e.log.append(("cb", i, A(0), A(1), A(2), A(3)))
            act = e.case.get("cbact", {}).get(i)
            if act: e.write(act[0], struct.pack("<I", act[1]))
            return e.case["cbret"][i]
        at[p] = f
    def named(name, nargs=2, ret="wret", act=None, deref=False):
        def f(e):
            rec = [name] + [A(i) for i in range(nargs)]
            if deref: rec += [W(A(1)), W(A(1) + 4)]
            e.log.append(tuple(rec))
            if act: act(e, rec)
            return e.case[ret] if isinstance(ret, str) else ret
        return f
    def printf(e):
        fmt = cstr(e, A(1)); n = fmt.count("%")
        args = [A(2) if A(2) < 0x10000 else cstr(e, A(2)), A(3), SP(16) if SP(16) < 0x10000 or e.case.get("rawargs") else cstr(e, SP(16)), SP(20)]
        e.log.append(("printf", A(0), fmt) + tuple(args[:n]))
        return 0
    def lock(e):
        e.log.append(("lock", A(0))); e.write(A(1), struct.pack("<I", e.case["irq"])); return 0
    def slake_act(which):
        def g(e, rec):
            idx = W(rec[2] + 4) if which != "rel" else 0
            new = e.case["slake_act"].get((which, idx))
            if new is not None: e.write(rec[1] + 312 + 4 * (idx % 3), struct.pack("<I", new))
        return g
    hooks = {"isp_printf": printf, "__private_spin_lock_irqsave": lock,
             "private_spin_unlock_irqrestore": named("unlock"), "ispcore_s_wdr_en": named("wdr_en", ret="wdr"),
             "tisp_channel_main_stop": named("main_stop", 1), "tisp_channel_sec_stop": named("sec_stop", 1),
             "vin_s_stream": named("vin_s_stream", deref=True, act=slake_act("stream")),
             "tx_isp_vin_init": named("vin_init", deref=True, act=slake_act("init")),
             "subdev_sensor_ops_set_input": named("set_input", deref=True, act=slake_act("input")),
             "subdev_sensor_ops_release_all_sensor": named("release_all", 1, act=slake_act("rel")),
             "private_mutex_lock": named("mutex_lock", 1), "private_mutex_unlock": named("mutex_unlock", 1),
             "private_wait_for_completion_timeout": named("wait", ret="wait")}
    if ours:
        hooks["regtrace_t40_tuning_event_call_arg"] = lambda e: (e.log.append(("cb", 20, A(0), A(1), A(2), 0)), e.case["cbret"][20])[1]
        hooks["regtrace_fr_mark"] = lambda e: 0
    for name, fn in hooks.items():
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        elif name in e.stubs: e.hle[name] = fn
        elif name in ("regtrace_fr_mark",): pass
        else: sys.exit("%s: no symbol %s" % (path, name))
    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    # objects (same order = same addresses in both emulators)
    e.sd = e.alloc(512); e.core = e.alloc(2048); e.ops = e.alloc(32); e.tab = [e.alloc(16) for _ in range(2)]
    e.tun = e.alloc(256); e.arg = e.alloc(64)
    e.sub = [e.alloc(512) for _ in range(16)]; e.subops = [e.alloc(32) for _ in range(16)]; e.subtab = [e.alloc(16) for _ in range(16)]
    e.pad = e.alloc(64); e.chan = e.alloc(256); e.frm = e.alloc(256)
    e.vic = e.alloc(1024); e.req = e.alloc(64); e.regs = e.alloc(0x30400); e.dma = e.alloc(64)
    if "mips_dma_map_ops" in e.stubs: e.dmaslot = e.stubs["mips_dma_map_ops"]
    elif "mips_dma_map_ops" in e.symaddr: e.dmaslot = e.symaddr["mips_dma_map_ops"]
    else: e.dmaslot = None
    return e


st, ou = setup(a.stock, False), setup(a.ours, True)
assert st.sd == ou.sd and st.cb == ou.cb, "heap layouts differ"
covered = set(); size = {}
for k in ONLY:
    b = st.addr(FN[k][0])
    nxt = min(v for v in st.symaddr.values() if v > b)
    sz = int(os.environ.get("SZ_" + k, 0)) or {"ioctl": 0x254, "streamoff": 0x1e4, "slake": 0x170, "raw": 0x1e0}[k]
    size[k] = sz
    st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, s, ud: covered.add(ad), begin=b, end=b + sz - 1)
rnd = random.Random(a.seed)
R32 = lambda: rnd.getrandbits(32)
RB = lambda n: bytes(rnd.getrandbits(8) for _ in range(n))
RET = lambda: rnd.choice([0, 0, 0xfffffdfd, 0xfffffdfd, R32() | 1, 0xffffffea])
P = lambda *v: struct.pack("<%dI" % len(v), *v)


def base_case():
    return {"cbret": [RET() for _ in range(NCB)], "wret": R32(), "wdr": RET(), "irq": R32(), "wait": rnd.choice([0, 1, R32()]),
            "slake_act": {}}


# ---- ispcore_core_ops_ioctl
def gen_ioctl(k):
    c = base_case()
    c["cmd"] = rnd.choice([0x1000000, 0x1000001, 0x1000000, 0x1000001, 0x1000002, 0x1000003, 0x1000004, 0x1000005, 0xffffff, 0x2000000, R32()])
    c["null"] = k % 9 == 0
    if c["null"]:
        c["cmd"] = rnd.choice([0x1000000, 0x1000001, 0x1000002, 0x1000003, 0x1000004, 0x1000005, R32()])
    c["sd"] = RB(512); c["core"] = RB(2048)
    c["coreptr"] = rnd.choice([1, 1, 1, 0])           # tuning pointer present
    c["own"] = [rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1])]   # ops[0], ops[12], tab0[4], tab1[4]
    c["subs"] = [(rnd.choice([0, 0, 1, 1, 1]), rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1]), rnd.choice([0, 1, 1])) for _ in range(16)]
    if k % 5 == 0: c["cbret"] = [rnd.choice([0, 0xfffffdfd]) for _ in range(NCB)]
    return c


def run_ioctl(e, c):
    e.case = c; e.log = []
    e.uc.mem_write(0, b"\0" * 0x1000)
    sd = bytearray(c["sd"])
    struct.pack_into("<I", sd, 252, e.ops); struct.pack_into("<I", sd, 268, e.core)
    e.write(e.ops, P(e.tab[0] if c["own"][0] else 0, 0, 0, e.tab[1] if c["own"][1] else 0))
    e.write(e.tab[0], P(0, e.cb[0] if c["own"][2] else 0)); e.write(e.tab[1], P(0, e.cb[1] if c["own"][3] else 0))
    core = bytearray(c["core"]); struct.pack_into("<I", core, 992, e.tun if c["coreptr"] else 0)
    e.write(e.core, bytes(core)); e.write(e.tun, b"\0" * 256); e.write(e.tun + 128, P(e.cb[20]))
    for i, (present, o0, o3, t0, t1) in enumerate(c["subs"]):
        struct.pack_into("<I", sd, 60 + 4 * i, e.sub[i] if present else 0)
        e.write(e.sub[i], b"\0" * 512); e.write(e.sub[i] + 252, P(e.subops[i]))
        e.write(e.subops[i], P(e.subtab[i] if o0 else 0, 0, 0, (e.subtab[i] + 8) if o3 else 0))
        e.write(e.subtab[i], P(0, e.cb[2 + (i % 16)] if t0 else 0, 0, e.cb[2 + (i % 16)] if t1 else 0))
    e.write(e.sd, bytes(sd))
    r = e.call(FN["ioctl"][0], 0 if c["null"] else e.sd, c["cmd"], e.arg)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log))
    return [r.v0, list(e.log), e.read(e.sd, 512), e.read(e.core, 2048), bytes(e.uc.mem_read(0, 0x1000))]


# ---- ispcore_frame_channel_streamoff
def gen_streamoff(k):
    c = base_case()
    c["pad"] = RB(64); c["chan"] = RB(256); c["corem"] = RB(2048); c["frm"] = RB(256)
    c["sdk"] = rnd.choice(["ok"] * 8 + ["null", "err", "nocore", "errcore"])
    c["chk"] = "ok" if c["sdk"] == "ok" or (c["sdk"] in ("null", "err", "nocore") and k % 2) else "null"
    c["ch"] = rnd.randrange(0, 8); c["idx"] = rnd.randrange(0, 4)
    c["bypass"] = rnd.choice([0, 0, 1, R32() & 255]); c["hasfn"] = rnd.choice([0, 1, 1])
    c["pstate"] = rnd.choice([4, 4, 4, 3, R32() & 255]); c["cstate"] = rnd.choice([4, 4, 4, 3, R32()])
    return c


def run_streamoff(e, c):
    e.case = c; e.log = []
    e.uc.mem_write(0, b"\0" * 0x1000); e.uc.mem_write(0xfffff000, b"\0" * 0x1000)
    sdp = {"ok": e.sd, "null": 0, "err": ERR, "nocore": e.sd, "errcore": e.sd}[c["sdk"]]
    corep = {"ok": e.core, "null": 0, "err": 0, "nocore": 0, "errcore": ERR}[c["sdk"]]
    chp = {"ok": e.chan, "null": 0, "err": 0xfffff004}[c["chk"]]
    pad = bytearray(c["pad"]); struct.pack_into("<I", pad, 0, sdp); pad[7] = c["pstate"]; struct.pack_into("<I", pad, 32, chp)
    e.write(e.pad, bytes(pad)); e.write(e.sd, b"\0" * 512); e.write(e.sd + 268, P(corep))
    ch = bytearray(c["chan"]); struct.pack_into("<III", ch, 112, c["ch"], R32() if False else 0x1234 + c["ch"], c["idx"]); struct.pack_into("<I", ch, 124, c["cstate"])
    e.write(e.chan, bytes(ch))
    core = bytearray(c["corem"])
    for i in range(8): struct.pack_into("<I", core, 1332 + 4 * i, 0)
    core[1332 + 4 * c["ch"]] = c["bypass"] & 255
    struct.pack_into("<II", core, 1008 + 48 * c["ch"], e.cb[0] if c["hasfn"] else 0, 0xabc000 + c["ch"]) if 1008 + 48 * c["ch"] + 8 <= 1332 else None
    for i in range(4): struct.pack_into("<I", core, 368 + 96 * i, e.frm)
    e.write(e.core, bytes(core)); e.write(e.frm, c["frm"])
    r = e.call(FN["streamoff"][0], e.pad)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log))
    return [r.v0, list(e.log), e.read(e.pad, 64), e.read(e.chan, 256), e.read(e.core, 2048), e.read(e.frm, 256), e.read(e.sd, 512), bytes(e.uc.mem_read(0, 0x1000))]


# ---- tx_isp_vin_slake_subdev
def gen_slake(k):
    c = base_case()
    c["sd"] = RB(512); c["count"] = rnd.choice([0, 1, 1, 1, 2, R32()])
    c["state"] = [rnd.choice([1, 2, 3, 4, 4, 3, 2, R32()]) for _ in range(3)]
    c["flag"] = [rnd.choice([0, 1, R32()]) for _ in range(3)]
    c["selflist"] = rnd.choice([0, 1])
    for w in ("stream", "init", "input"):
        for i in range(3):
            if rnd.random() < 0.5: c["slake_act"][(w, i)] = rnd.choice([1, 2, 3, 4])
    if rnd.random() < 0.3: c["slake_act"][("rel", 0)] = rnd.choice([1, 2, 3])
    return c


def run_slake(e, c):
    e.case = c; e.log = []
    sd = bytearray(c["sd"])
    struct.pack_into("<III", sd, 312, *c["state"]); struct.pack_into("<III", sd, 284, *c["flag"])
    struct.pack_into("<I", sd, 324, c["count"]); struct.pack_into("<I", sd, 276, e.sd + 276 if c["selflist"] else e.frm)
    e.write(e.sd, bytes(sd))
    r = e.call(FN["slake"][0], e.sd)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log))
    return [r.v0, list(e.log), e.read(e.sd, 512)]


# ---- ispvic_frame_get_raw
def gen_raw(k):
    c = base_case(); c["rawargs"] = True
    c["vic"] = RB(1024); c["req"] = RB(64); c["idx"] = rnd.randrange(0, 3)
    c["w"] = rnd.choice([640, 1920, R32() & 0xfff]); c["h"] = rnd.choice([360, 1080, R32() & 0xfff])
    c["match"] = rnd.choice([3, 3, 3, 3, 1, 2, 0]); c["bits"] = rnd.choice([8, 8, 16, 16, 10, R32() & 255])
    c["buf"] = rnd.choice([0, 0x2100000, 0x2100000, R32() & 0x0ffffff0 | 0x100])
    c["sync"] = rnd.choice([0, 1, 1]); c["g"] = (R32(), R32())
    return c


def run_raw(e, c):
    e.case = c; e.log = []
    if e.dmaslot is None: sys.exit("no mips_dma_map_ops")
    vic = bytearray(c["vic"]); struct.pack_into("<I", vic, 232, e.regs)
    for i in range(3): struct.pack_into("<II", vic, 276 + 96 * i, R32() & 0xfff, R32() & 0xfff) if False else None
    struct.pack_into("<II", vic, 276 + 96 * c["idx"], c["w"] ^ (0 if c["match"] & 1 else 8), c["h"] ^ (0 if c["match"] & 2 else 4))
    req = bytearray(c["req"]); struct.pack_into("<I", req, 0, c["buf"]); struct.pack_into("<II", req, 12, c["w"], c["h"])
    req[20] = c["bits"] & 255; struct.pack_into("<H", req, 22, c["idx"])
    e.write(e.vic, bytes(vic)); e.write(e.req, bytes(req)); e.write(e.regs, b"\0" * 0x30400)
    e.write(e.dma, b"\0" * 64); e.write(e.dma + 36, P(e.cb[0] if c["sync"] else 0)); e.write(e.dmaslot, P(e.dma))
    e.write(e.addr("vic_mdma_ch0_sub_get_num"), P(c["g"][0])); e.write(e.addr("vic_mdma_bypass_onoff"), P(c["g"][1]))
    r = e.call(FN["raw"][0], e.vic, e.req)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log))
    return [r.v0, list(e.log), e.read(e.vic, 1024), e.read(e.req, 64), e.read(e.regs, 0x30400),
            e.read(e.addr("vic_mdma_ch0_sub_get_num"), 4), e.read(e.addr("vic_mdma_bypass_onoff"), 4)]


GEN = {"ioctl": (gen_ioctl, run_ioctl), "streamoff": (gen_streamoff, run_streamoff), "slake": (gen_slake, run_slake), "raw": (gen_raw, run_raw)}
bad = {k: 0 for k in ONLY}
for k in range(a.n):
    for tag in ONLY:
        c = GEN[tag][0](k)
        rs = GEN[tag][1](st, c)
        if rs[0] == "STOP": sys.exit("stock %s stopped: %s (case %s)" % (tag, str(rs)[:400], {x: c[x] for x in c if not isinstance(c[x], bytes)}))
        ro = GEN[tag][1](ou, c)
        if rs != ro:
            bad[tag] += 1
            if bad[tag] <= int(os.environ.get("SHOW", 3)):
                d = [i for i in range(min(len(rs), len(ro))) if rs[i] != ro[i]]
                print("MISMATCH %s case %d %s: fields %s\n  stock %s\n  ours  %s" % (tag, k, {x: c[x] for x in ("cmd", "null", "own", "sdk", "chk", "ch", "bypass", "pstate", "cstate", "bits", "sync", "buf", "match") if x in c}, d,
                      [str(rs[i])[:700] for i in d[:2]], [str(ro[i])[:700] for i in d[:2]]))
want = set(); miss = []
for tag in ONLY:
    b = st.addr(FN[tag][0]); want |= set(range(b, b + size[tag], 4))
    miss += ["%s+%#x" % (tag, m - b) for m in sorted(set(range(b, b + size[tag], 4)) - covered)]
print("oracle_t40_core_misc_539: %d cases, mismatches %s, stock coverage %d/%d insns%s" % (
    a.n, " ".join("%s %d" % (t, bad[t]) for t in ONLY), len(covered & want), len(want), "" if not miss else " missing " + ",".join(miss[:24])))
sys.exit(1 if any(bad.values()) or miss else 0)
