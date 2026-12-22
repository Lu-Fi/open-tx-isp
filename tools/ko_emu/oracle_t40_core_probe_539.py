#!/usr/bin/env python3
"""oracle_t40_core_probe_539.py STOCK_T40_KO OUR_RECOVERED_NOINL_O [--n 600] [--seed 1]

openimp #539: stock tx_isp_core_probe (tx-isp-t40.ko b311092b, 0x7ae18) against ours (a -fno-inline build of
driver/t40/tx_isp_t40_recovered.c, tests/t40_recovered_o.sh --noinline) in Unicorn.  Every callee is trapped on
both sides and logged with its arguments; the objects live at the same heap addresses in both emulators.
Cases: both allocations fail or work, tx_isp_subdev_init fails or fills the core block (0..12 outpads, pad byte 5
set or not, any state word at +296), the tuning init fails or works.
Three known differences are mapped to names before the compare: the ops table (ours passes it through
regtrace_core_ops_arg, trapped: returns the table), the pad event handler (stock ispcore_pad_event_handle, ours
regtrace_ispcore_pad_event_handle) and the address of isp_info_proc_fops.  The lock class key argument of the
mutex init is not compared (ours passes NULL).
Compared: return value, call log, platform device, core block, channel slots, pad array, ispcore_sd.
Coverage: every stock instruction of the function.  Exit 0 = all equal + full cover.  Nothing of the vendor
module is stored here.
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
a = ap.parse_args()
FN, SIZE = "tx_isp_core_probe", 0x46c
MAXPAD = 12
P = lambda *v: struct.pack("<%dI" % len(v), *v)


def cstr(e, p):
    try: return e.read(p, 96).split(b"\0")[0].decode("latin1")
    except Exception: return "?%#x" % p


def setup(path, ours):
    e = KoEmu(path, hle={}, max_insns=400000)
    e.ours = ours; e.log = []; e.case = None
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    SP = lambda k: struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + k, 4))[0]
    e.names = {e.addr("core_subdev_ops"): "OPS", e.addr("isp_info_proc_fops"): "FOPS",
               e.addr("regtrace_ispcore_pad_event_handle" if ours else "ispcore_pad_event_handle"): "PADH"}
    e.tok = lambda v: e.names.get(v, v)
    at = {}

    def printf(e):
        fmt = cstr(e, A(1)); n = fmt.count("%")
        args = [cstr(e, A(2)), A(3), cstr(e, SP(16)), SP(20), SP(24), SP(28)]
        e.log.append(("printf", A(0), fmt) + tuple(args[:n])); return 0

    def kmalloc(e):
        k = e.case["kmalloc"][e.nk] if e.nk < 2 else 0
        buf = (e.core, e.slots)[e.nk] if e.nk < 2 else 0
        e.log.append(("kmalloc", A(0), A(1))); e.nk += 1
        return buf if k else 0

    def subdev_init(e):
        e.log.append(("subdev_init", A(0), A(1), e.tok(A(2))))
        e.write(e.core, e.case["corefill"])
        return e.case["init_ret"]

    def named(name, nargs=1, ret=0):
        def f(e):
            e.log.append((name,) + tuple(A(i) for i in range(nargs)))
            return e.case[ret] if isinstance(ret, str) else ret
        return f

    def mutex_init(e):
        e.log.append(("mutex_init", A(0), cstr(e, A(1)))); return 0

    hooks = {"isp_printf": printf, "private_kmalloc": kmalloc, "tx_isp_subdev_init": subdev_init,
             "private_spin_lock_init": named("spin_init"), "private_raw_mutex_init": mutex_init,
             "isp_core_tuning_init": named("tuning_init", ret="tun"), "ispcore_slake_module": named("slake", ret="junk"),
             "private_kfree": named("kfree"), "tx_isp_subdev_deinit": named("subdev_deinit", ret="junk"),
             "private_platform_set_drvdata": named("set_drvdata", 2, ret="junk"),
             "sensor_early_init": named("sensor_early_init", ret="junk")}
    if ours:
        hooks["regtrace_core_ops_arg"] = lambda e: (e.log.append(("ops_arg", cstr(e, A(0)), e.tok(A(1)))), A(1))[1]
    for name, fn in hooks.items():
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        elif name in e.stubs: e.hle[name] = fn
        else: sys.exit("%s: no symbol %s (ours must be the -fno-inline object)" % (path, name))

    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    e.pdev = e.alloc(256); e.pdata = e.alloc(64); e.core = e.alloc(1568); e.slots = e.alloc(216 * MAXPAD)
    e.pads = e.alloc(36 * MAXPAD); e.tun = e.alloc(256)
    return e


st, ou = setup(a.stock, False), setup(a.ours, True)
assert st.core == ou.core and st.pads == ou.pads, "heap layouts differ"
covered = set()
b = st.addr(FN)
st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, s, ud: covered.add(ad), begin=b, end=b + SIZE - 1)
rnd = random.Random(a.seed)
R32 = lambda: rnd.getrandbits(32)
RB = lambda n: bytes(rnd.getrandbits(8) for _ in range(n))


def gen(k):
    c = {"pdev": RB(256), "pdata": RB(64), "coreold": RB(1568), "slotsold": RB(216 * MAXPAD), "pads": bytearray(RB(36 * MAXPAD)),
         "tunmem": RB(256), "junk": R32()}
    c["kmalloc"] = [rnd.random() > 0.08, rnd.random() > 0.1]
    c["init_ret"] = rnd.choice([0] * 9 + [0xffffffea, R32() | 1])
    c["tun"] = rnd.choice([1, 1, 1, 0])
    c["npad"] = rnd.choice([0, 1, 2, 3, 4, 5, 6, 6, 6, 8, MAXPAD])
    c["state"] = rnd.choice([0, 1, 2, 3, 4, 0x80000000, 0xffffffff, R32()])
    for i in range(MAXPAD): c["pads"][36 * i + 5] = rnd.choice([0, 1, 1, R32() & 255])
    c["pads"] = bytes(c["pads"])
    return c


def run(e, c):
    e.case = dict(c); e.log = []; e.nk = 0
    e.case["tun"] = e.tun if c["tun"] else 0
    pdev = bytearray(c["pdev"]); struct.pack_into("<I", pdev, 92, e.pdata)
    fill = bytearray(RB_FILL)
    struct.pack_into("<H", fill, 256, c["npad"]); struct.pack_into("<I", fill, 260, e.pads); struct.pack_into("<I", fill, 296, c["state"])
    e.case["corefill"] = bytes(fill)
    e.write(e.pdev, bytes(pdev)); e.write(e.pdata, c["pdata"]); e.write(e.core, c["coreold"]); e.write(e.slots, c["slotsold"])
    e.write(e.pads, c["pads"]); e.write(e.tun, c["tunmem"]); e.write(e.addr("ispcore_sd"), P(0x5a5a5a5a))
    r = e.call(FN, e.pdev)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log))
    core = bytearray(e.read(e.core, 1568)); fops = e.tok(struct.unpack_from("<I", core, 56)[0])
    if fops == "FOPS": struct.pack_into("<I", core, 56, 0xf0f0f0f0)
    pads = bytearray(e.read(e.pads, 36 * MAXPAD)); hand = []
    for i in range(MAXPAD):
        h = e.tok(struct.unpack_from("<I", pads, 36 * i + 28)[0])
        if h == "PADH": struct.pack_into("<I", pads, 36 * i + 28, 0xf1f1f1f1)
        hand.append(h == "PADH")
    return [r.v0, [x for x in e.log if x[0] != "ops_arg"], bytes(core), fops == "FOPS", bytes(pads), hand,
            e.read(e.slots, 216 * MAXPAD), e.read(e.pdev, 256), e.read(e.addr("ispcore_sd"), 4)]


bad = 0
for k in range(a.n):
    c = gen(k); RB_FILL = RB(1568)
    rs = run(st, c)
    if rs[0] == "STOP": sys.exit("stock stopped: %s" % str(rs)[:400])
    ro = run(ou, c)
    if not any(x[0] == "ops_arg" and x[2] == "OPS" for x in ou.log) and any(x[0] == "subdev_init" for x in ou.log):
        ro = ["no regtrace_core_ops_arg(core_subdev_ops)"] + list(ro)
    if rs != ro:
        bad += 1
        if bad <= int(os.environ.get("SHOW", 3)):
            d = [i for i in range(min(len(rs), len(ro))) if rs[i] != ro[i]]
            print("MISMATCH case %d %s: fields %s\n  stock %s\n  ours  %s" % (k, {x: c[x] for x in ("kmalloc", "init_ret", "tun", "npad", "state")}, d,
                  [str(rs[i])[:900] for i in d[:2]], [str(ro[i])[:900] for i in d[:2]]))
want = set(range(b, b + SIZE, 4)); miss = ["+%#x" % (m - b) for m in sorted(want - covered)]
print("oracle_t40_core_probe_539: %d cases, mismatches %d, stock coverage %d/%d insns%s" % (
    a.n, bad, len(covered & want), len(want), "" if not miss else " missing " + ",".join(miss[:24])))
sys.exit(1 if bad or miss else 0)
