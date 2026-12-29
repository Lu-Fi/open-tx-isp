#!/usr/bin/env python3
"""oracle_t40_unlocked_ioctl_539.py REF OURS_NOINL_O [--n 300] [--seed 1] [--cmds a,b] [--skip a,b] [--self] [--tally]

openimp #539: tx_isp_unlocked_ioctl of the stock tx-isp-t40.ko b311092b (0x12398, 2988 instructions) against ours
(a -fno-inline build of driver/t40/tx_isp_t40_recovered.c) in Unicorn.  --self: REF is another build of OUR
object (old against new: no behaviour change), the four OpenIMP algo commands are added; dual sensor modes 3 / 4 are left
out unless SELF_DUAL34=1 (the lift before the rewrite differs there, openimp #1730).
Objects (same heap addresses on both sides): file (+0x88 device), device (+0x30.. 16 subdevs, +0x118 link
states), subdevs (+0x80 notify, +0xe8 register page, +0xfc ops, +0x10c core block), core block (+0x170 + 0x60 * n
sensor attribute blocks), link pads, user buffer.  Every callee and every function pointer is trapped on both sides
and logged with its arguments and the bytes it is handed; copies from / to user work or fail by the case.
Three command classes: FRONT (answered by regtrace_tx_isp_ioctl before our function runs, not in our function) and
ALGO (ours on purpose) only run on the stock side, for the coverage count; all others are compared.
Exit 0: no mismatch, no stop, and every stock instruction was executed by a compared command or by a FRONT / ALGO /
--skip command.
Compared: return value, call log, user buffer, every object, page 0, isp_dual_buf.
Stack pointers and module addresses are mapped to names before the compare.
"""
import argparse, bisect, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP, STACK_SZ, BASE
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP)

ap = argparse.ArgumentParser()
ap.add_argument("ref"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--cmds", default=""); ap.add_argument("--skip", default="", help="commands with an open issue: stock side only"); ap.add_argument("--self", action="store_true"); ap.add_argument("--tally", action="store_true")
a = ap.parse_args()
FN, SIZE = "tx_isp_unlocked_ioctl", 0x2eb0
CMDS = [0x80045401, 0xc0045402, 0x80085403, 0xc0085404, 0x80645405, 0x80645406, 0x80085407, 0x80085408, 0x80085409,
        0x8008540a, 0xc008540b, 0xc008540c, 0xc040540d, 0x8040540e, 0x800c540f, 0x800c5410, 0x800c5411, 0x800c5412,
        0x80045413, 0x80045414, 0xc0045415, 0xc00c5416, 0x800c5417, 0x80085418, 0xc0045419, 0xc004541b, 0xc004541c,
        0xc004541d, 0xc004541e, 0xc0045420, 0xc0045423, 0xc0045424, 0xc0045425, 0xc0045426, 0xc0045428, 0xc004542a,
        0xc004542b, 0xc004542c, 0xc004542d, 0xc004542e, 0xc004542f, 0xc0045430, 0xc0045431, 0xc0045432]
OTHER = [0, 0x80045400, 0xc004541a, 0xc004541f, 0xc0045421, 0xc0045427, 0xc0045429, 0xc0045433, 0x800c5413, 0xc0085405,
         0x80645407, 0xc00c5417, 0xc040540e, 0xffffffff, 0x80085419, 0x8008540b]
OWN = [0x800456dd, 0x800456de, 0xc00456e3, 0xc00456e4]
# answered by regtrace_tx_isp_ioctl before our function is called: not part of our function, only run on the stock side
FRONT = [0xc0045402, 0x80085403, 0xc0085404, 0x80645405, 0x80645406, 0xc040540d, 0x8040540e, 0x800c540f, 0x800c5410,
         0x800c5411, 0x800c5412, 0xc004542a, 0xc004542c, 0xc004542d]
# ours on purpose (t40_ioctl_link_setup; t40_algo_mutex, t40_algo_result, t40_get_awb_algo_handle): old against new with --self only
ALGO = [0x80085409, 0xc004541c, 0xc004541e, 0xc0045423, 0xc0045424, 0xc0045425, 0xc0045426, 0xc0045428]
if a.cmds: CMDS = [int(x, 16) for x in a.cmds.split(",")]; OTHER = []; OWN = []
SKIP = [int(x, 16) for x in a.skip.split(",")] if a.skip else []
NSUB, NPAD, NATTR = 16, 8, 8
# name -> (number of arguments, {argument index: bytes logged}, {argument index: bytes written by the callee})
SPEC = {"tisp_ae_algo_deinit": (1, {}, {}), "tisp_awb_algo_init": (3, {}, {}), "private_wait_for_completion_interruptible": (1, {}, {}),
        "tisp_g_awb_global_statis_attr": (2, {}, {1: 16}), "tx_isp_sensor_release_sensor": (2, {}, {}),
        "tisp_g_awb_statis_attr": (2, {}, {}), "tisp_g_awb_attr": (2, {}, {1: 12}), "tisp_ae_algo_init": (3, {}, {}),
        "tisp_awb_algo_deinit": (1, {}, {}), "tisp_awb_algo_handle": (2, {1: 0x18}, {}), "tisp_ae_algo_handle": (2, {1: 0x38}, {}),
        "tisp_set_frame_drop": (3, {2: 12}, {}), "tisp_get_frame_drop": (3, {}, {2: 12}), "system_reg_write": (2, {}, {}),
        "get_isp_memopt": (0, {}, {}), "private_kfree": (1, {}, {}), "tx_isp_video_link_stream": (2, {}, {}),
        "tx_isp_video_s_stream": (2, {}, {}), "tx_isp_sensor_register_sensor": (2, {}, {}), "subdev_video_destroy_link": (1, {}, {}),
        "kmem_cache_alloc": (0, {}, {}), "__init_waitqueue_head": (1, {}, {}), "sprintf": (2, {}, {}),
        "strlcpy": (3, {}, {}),     # ours for the stock sprintf(dst, stored bin path) (openimp #2610)
        "tx_isp_driver_version": (1, {}, {}), "tx_isp_get_ae_algo_handle": (2, {}, {}), "tx_isp_get_ae_algo_handle_sec": (2, {}, {}),
        "tx_isp_set_ae_algo_open": (2, {}, {}), "tx_isp_video_link_destroy": (2, {}, {}),
        "mutex_lock": (1, {}, {}), "mutex_unlock": (1, {}, {}), "private_mutex_lock": (1, {}, {}), "private_mutex_unlock": (1, {}, {}),
        "t40_algo_comp_arm_locked": (2, {}, {}), "t40_algo_release_locked": (2, {}, {}), "t40_algo_result": (2, {}, {}),
        "t40_get_awb_algo_handle": (2, {}, {}), "__kmalloc": (0, {}, {}), "kmalloc_caches": (0, {}, {}),
        "regtrace_fr_mark": (0, {}, {}), "__might_sleep": (0, {}, {}), "might_fault": (0, {}, {}), "printk": (0, {}, {}),
        "vprintk": (0, {}, {})}
QUIET = ("printk", "vprintk", "regtrace_fr_mark", "__might_sleep", "might_fault")
CBSIZE = {0x2000002: 0x50, 0x2000003: 8, 0x2000004: 8, 0x2000011: 0x40, 0x2000012: 0x40, 0x2000013: 8, 0x200000c: 8,
          0x1000003: 8, 0x2000017: 0x18, 0x2000018: 8, 0x2000019: 0x18}
CBOUT = (0x2000002, 0x2000003, 0x2000004, 0x2000012)
P = lambda *v: struct.pack("<%dI" % len(v), *v)
canon = lambda n: n.split(".isra")[0].split("_isra_")[0]


def setup(path, stock):
    e = KoEmu(path, hle={}, max_insns=600000)
    e.stock = stock; e.log = []; e.case = None
    for page in (0, 0xfffff000):
        try: e.uc.mem_map(page, 0x1000)
        except Exception: pass
    A = lambda i: e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    SP = lambda k: struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + k, 4))[0]
    W = lambda p: struct.unpack("<I", e.read(p, 4))[0]
    data = sorted((v, k) for k, v in e.symaddr.items() if "@" not in k and BASE <= v < e.end)
    keys = [d[0] for d in data]

    def cstr(p):
        try: return e.read(p, 120).split(b"\0")[0].decode("latin1")
        except Exception: return "?%#x" % p

    def norm(v):
        if STACK_TOP - STACK_SZ <= v < STACK_TOP: return "stack"
        if BASE <= v < e.end:
            i = bisect.bisect_right(keys, v) - 1
            sec = e.where(v).split("+")[0]
            if ".rodata" in sec or ".str" in sec: return "str:" + cstr(v)
            return "%s+%#x" % (canon(data[i][1]), v - data[i][0]) if i >= 0 else "mod"
        return v
    e.norm = norm; e.cstr = cstr

    def rnd_bytes(n): return bytes(e.rng.getrandbits(8) for _ in range(n))

    def ret(): return e.rng.choice(e.case["rets"])

    def generic(name):
        nargs, dump, out = SPEC[name]
        def f(e):
            args = [A(i) for i in range(nargs)]
            if name == "strlcpy":       # the bounded copy, logged like the stock sprintf of the same text; the path field has 64 bytes
                s = cstr(args[1]).encode("latin1"); e.write(args[0], s[:args[2] - 1] + b"\0")
                e.log.append(("sprintf", norm(args[0]), norm(args[1])) if args[2] == 64 else ("strlcpy", args[2]))
                e.log.append(("sprintf-fmt", s + b"\0")); return len(s)
            rec = [name] + [norm(x) for x in args]
            for i, n in dump.items(): rec.append(e.read(args[i], n))
            if name not in QUIET: e.log.append(tuple(rec))
            for i, n in out.items(): e.write(args[i], rnd_bytes(n))
            if name in ("kmem_cache_alloc", "__kmalloc"): return e.kbuf if e.case["kmalloc"] else 0
            if name == "get_isp_memopt": return e.case["memopt"]
            if name in QUIET: return 0
            if name == "sprintf":
                s = cstr(A(1)).encode("latin1") + b"\0"; e.write(A(0), s); e.log.append(("sprintf-fmt", s)); return len(s) - 1
            return ret()
        return f

    def printf(e):
        fmt = cstr(A(1)); n = fmt.count("%")
        raw = [A(2), A(3)] + [SP(16 + 4 * k) for k in range(6)]
        e.log.append(("printf", A(0), fmt) + tuple(norm(x) for x in raw[:n])); return 0

    def cfu(e):
        dst, src, n = A(0), A(1), A(2)
        ok = e.rng.random() >= e.case["cfail"] and e.ncopy != e.case["failat"]; e.ncopy += 1
        e.log.append(("copy_from_user", norm(dst), src, n, ok))
        if ok: e.write(dst, e.read(src, n)); return 0
        return n

    def ctu(e):
        dst, src, n = A(0), A(1), A(2)
        ok = e.rng.random() >= e.case["cfail"] and e.ncopy != e.case["failat"]; e.ncopy += 1
        e.log.append(("copy_to_user", dst, n, e.read(src, n), ok))
        if ok: e.write(dst, e.read(src, n)); return 0
        return n

    def copy_user(e):      # asm call of the inline copy: bytes left in a2, v0 / v1 kept
        dst, src, n = A(0), A(1), A(2)
        ok = e.rng.random() >= e.case["cfail"] and e.ncopy != e.case["failat"]; e.ncopy += 1
        if STACK_TOP - STACK_SZ <= dst < STACK_TOP: e.log.append(("copy_from_user", "stack", src, n, ok))
        else: e.log.append(("copy_to_user", dst, n, e.read(src, n), ok))
        if ok: e.write(dst, e.read(src, n))
        e.set_reg(UC_MIPS_REG_A2, 0 if ok else n)
        return (e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1))

    def find_pad(e):
        cfg = A(1); raw = e.read(cfg, 8)
        e.log.append(("find_subdev_link_pad", A(0), cstr(W(cfg)) if W(cfg) else 0, raw[4:8]))
        k = e.rng.choice(e.case["padpick"])
        return e.pad[k] if k >= 0 else 0

    hooks = {"isp_printf": printf, "private_copy_from_user": cfu, "private_copy_to_user": ctu, "__copy_user": copy_user,
             "find_subdev_link_pad": find_pad}
    at = {}
    e.cb = []
    for i in range(3 * NSUB):
        p = e.alloc(16, P(0x03e00008, 0)); e.cb.append(p)
        def f(e, i=i):
            cmd = A(1); n = CBSIZE.get(cmd, 0)
            e.log.append(("cb", i, A(0), cmd, norm(A(2)), e.read(A(2), n) if n else b""))
            if cmd in CBOUT and e.rng.random() < 0.7: e.write(A(2), rnd_bytes(n))
            return ret()
        at[p] = f
    seen = set()
    for name, ad in list(e.symaddr.items()):
        c = canon(name)
        if "@" in name or name == FN: continue
        if c in SPEC and name not in e.stubs: at[ad] = generic(c); seen.add(c)
        elif name in hooks: at[ad] = hooks[name]; seen.add(name)
    for name in list(e.stubs):
        c = canon(name)
        if name in hooks: e.hle[name] = hooks[name]
        elif c in SPEC: e.hle[name] = generic(c)
        elif name in ("memcpy", "memset", "memmove"): pass
        elif not e.stock or True: e.unknown = getattr(e, "unknown", set()) | {name}

    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e)
        if isinstance(v, tuple): e.set_reg(UC_MIPS_REG_V0, v[0]); e.set_reg(UC_MIPS_REG_V1, v[1])
        else: e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    e.file = e.alloc(256); e.dev = e.alloc(512); e.user = e.alloc(0x1000); e.core = e.alloc(2048)
    e.sub = [e.alloc(512) for _ in range(NSUB)]; e.ops = [e.alloc(64) for _ in range(NSUB)]
    e.attr = [e.alloc(512) for _ in range(NATTR)]; e.pad = [e.alloc(64) for _ in range(NPAD)]
    e.regs = e.alloc(0x40100); e.kbuf = e.alloc(0x1000); e.info = [e.alloc(0x1000) for _ in range(2)]
    e.ti = e.alloc(0x40, b"\0" * 24 + P(0x80000000) + b"\0" * 36); e.gp = e.ti
    return e


st, ou = setup(a.ref, not a.self), setup(a.ours, False)
assert st.core == ou.core and st.cb == ou.cb and st.ti == ou.ti, "heap layouts differ"
covered = set()
b = st.addr(FN)
front_cov = set(); mode = ["live"]; near = {}; curcmd = [0]
def _cov(uc, ad, s, ud):
    (covered if mode[0] == "live" else front_cov).add(ad)
    near.setdefault(ad, set()).add(curcmd[0])
if not a.self: st.uc.hook_add(UC_HOOK_CODE, _cov, begin=b, end=b + SIZE - 1)
rnd = random.Random(a.seed)
R32 = lambda: rnd.getrandbits(32)
RB = lambda n: bytes(rnd.getrandbits(8) for _ in range(n))


def gen(k, cmd):
    c = {"cmd": cmd, "seed": R32(), "file": RB(256), "dev": bytearray(RB(512)), "user": bytearray(RB(0x1000)), "core": bytearray(RB(2048)),
         "attr": [bytearray(RB(512)) for _ in range(NATTR)], "pad": [bytearray(RB(64)) for _ in range(NPAD)], "kb": RB(0x1000)}
    c["cfail"] = rnd.choice([0, 0, 0, 0, 0, 0.15, 0.5])
    c["failat"] = {1: 0, 2: 1}.get(k % 8, -1)          # every 8th case: the first / the second user copy fails
    c["rets"] = rnd.choice([[0], [0], [0], [0, 0, 0xfffffdfd], [0, 0xfffffdfd, 0xffffffea, R32() | 1], [0xfffffdfd]])
    c["kmalloc"] = rnd.random() > 0.1; c["memopt"] = rnd.choice([0, 0, 1, 2, 0x11, 0x12, 0x21, 0x22, R32()])
    c["dual"] = rnd.choice([0x10002, 0x10002, 0x20003, 0x30001, 0x10000, 2, 0]) if cmd == 0xc00c5416 else rnd.choice([0x10002, 0x20003, 0x30001])
    c["subs"] = [(rnd.random() < 0.8, rnd.random() < 0.85, rnd.random() < 0.85, rnd.random() < 0.85, rnd.random() < 0.85) for _ in range(NSUB)]
    c["sd0"] = rnd.random() > (0.04 if cmd in (0xc0045415, 0x80085418, 0xc004542f) else 0)
    c["padpick"] = rnd.choice([[0, 1, 2, 3, 4, 5, 6, 7], [0, 1, 2, 3, 4, 5, 6, 7, -1], [0, 1], [-1]])
    v = rnd.choice([0, 0, 0, 1, 1, 1, 2, 3, 6, 7, R32() & 0xff])
    u = c["user"]
    if cmd == 0xc0045431:
        b0 = rnd.choice([0, 1, 2, 5, 6, 6, 7, R32() & 7])
        u[0:12] = bytes([b0, rnd.choice([0, 1]), rnd.choice([0, 1, 3, 4, 9]), rnd.choice([0, 1, 2]),
                         R32() & 7, rnd.choice([0, 1]), rnd.choice([0, 3, 4]), rnd.choice([0, 1, 2]),
                         R32() & 7, rnd.choice([0, 1]), rnd.choice([0, 3, 4]), rnd.choice([0, 1, 2])])
    elif cmd in (0xc0045432,):
        u[0:8] = P((v if a.self else rnd.choice([0, 1, 2])) | (R32() & 0xffffff00), rnd.choice([0, 1, 2, R32()]))
    elif cmd in (0xc004541c, 0xc0045424, 0xc004541e, 0xc0045426, 0xc0045425, 0xc004541d):
        u[0:12] = P(rnd.choice([0x336ac, 0x336ac, R32()]), rnd.choice([0, 1]), rnd.choice([1, 1, 0, 2]))
    elif cmd in (0x80085409, 0x8008540a):
        u[0:8] = P(R32(), rnd.choice([0, 1, 2, 2, 3, R32()]))
    elif cmd == 0x80085418:
        u[0:8] = P(R32(), rnd.choice([0, 1, 2, 3]))
    elif cmd in (0x800c5412, 0x80045413, 0x80045414, 0xc004542e):
        u[0:4] = P(rnd.choice([0, 0, 1, 1, 2, 3]))
    else:
        u[0:4] = P(v if rnd.random() < 0.9 else R32())
    u[8:12] = P(rnd.choice([0, R32() & 0xffff, R32() & 0xffffff, 0x7fffffff, 0xffffffff, R32()])) if cmd not in (0xc0045431, 0xc004541c, 0xc0045424) else u[8:12]
    co = c["core"]
    for n in range(2):
        o = 0x60 * n
        struct.pack_into("<II", co, 0x13c + o, rnd.choice([640, 1920, 2560, R32() & 0x1fff]), rnd.choice([360, 1080, 1440, R32() & 0x1fff]))
        struct.pack_into("<I", co, 0x144 + o, rnd.choice([21000, 21001, 21003, 21004, 20999, R32()]))
        struct.pack_into("<II", co, 0x178 + o, rnd.choice([640, 1920, 2560, R32() & 0x1fff]), rnd.choice([360, 1080, 1440, R32() & 0x1fff]))
    struct.pack_into("<I", co, 0x2ec, rnd.choice([0, 1, 2, 3, 3, 4, 4, 5, R32()]))
    if a.self and os.environ.get("SELF_DUAL34", "0") != "1" and co[0x2ec] in (3, 4) and co[0x2ed:0x2f0] == b"\0\0\0":
        co[0x2ec] = 2          # the lift before the rewrite used 12 bit for every sensor in dual modes 3 / 4 (openimp #1730)
    for n in range(2): co[0x554 + 68 * n + rnd.randrange(64)] = 0      # the bin path slots hold C strings
    for n in range(4):                    # WDR state words 0x2dc..0x2e8 (0x2ec is the dual sensor mode)
        co[0x61c + n] = rnd.choice([0, 1, 1, 2, 2, 3])
        struct.pack_into("<I", co, 0x2dc + 4 * n, rnd.choice([0, 1, 1, R32()]))
    for at in c["attr"]:
        struct.pack_into("<I", at, 0x94, rnd.choice([0, 0, 1, 2]))
        struct.pack_into("<I", at, 0x11c, R32() & 0xffffff)
    for i in range(3): struct.pack_into("<I", c["dev"], 0x118 + 4 * i, rnd.choice([0, 0, 0, 1]))
    c["padlink"] = [rnd.randrange(NPAD) for _ in range(NPAD)]
    for pd in c["pad"]:
        pd[6] = rnd.choice([1, 2, 3, 3, 0xff]); pd[7] = rnd.choice([0, 2, 2, 3, 3, 3, 4])
    return c


def run(e, c):
    e.case = c; e.log = []; e.rng = random.Random(c["seed"]); e.ncopy = 0
    e.uc.mem_write(0, b"\0" * 0x1000); e.uc.mem_write(0xfffff000, b"\0" * 0x1000)
    e.uc.mem_write(STACK_TOP - 0x2000, b"\0" * 0x1000)
    f = bytearray(c["file"]); struct.pack_into("<I", f, 0x88, e.dev); e.write(e.file, bytes(f))
    d = bytearray(c["dev"])
    for i, (present, hasops, hassens, hasfn, hasnot) in enumerate(c["subs"]):
        present = present if i else c["sd0"]
        struct.pack_into("<I", d, 0x30 + 4 * i, e.sub[i] if present else 0)
        s = bytearray(512)
        struct.pack_into("<I", s, 0x80, e.cb[NSUB + i] if hasnot else 0); struct.pack_into("<I", s, 0xe8, e.regs)
        struct.pack_into("<I", s, 0xfc, e.ops[i]); struct.pack_into("<I", s, 0x10c, e.core)
        e.write(e.sub[i], bytes(s))
        o = bytearray(64)
        struct.pack_into("<I", o, 0, (e.ops[i] + 16) if hasops else 0); struct.pack_into("<I", o, 12, (e.ops[i] + 16) if hassens else 0)
        struct.pack_into("<I", o, 16 + 8, e.cb[i] if hasfn else 0); struct.pack_into("<I", o, 16 + 0x20, e.cb[2 * NSUB + i] if hasfn else 0)
        e.write(e.ops[i], bytes(o))
    e.write(e.dev, bytes(d)); e.write(e.user, bytes(c["user"]))
    co = bytearray(c["core"])
    for n in range(NATTR): struct.pack_into("<I", co, 0x170 + 0x60 * n, e.attr[n]); e.write(e.attr[n], bytes(c["attr"][n]))
    e.write(e.core, bytes(co))
    for i in range(NPAD):
        pd = bytearray(c["pad"][i]); struct.pack_into("<I", pd, 0xc, e.pad[c["padlink"][i]]); e.write(e.pad[i], bytes(pd))
    e.write(e.regs + 0x40060, P(0x12345678)); e.write(e.kbuf, c["kb"])
    e.write(e.addr("isp_dual_buf"), P(c["dual"]))
    for g in ("awb_info_mine", "ae_info_mine"):          # no state from the case before
        if g in e.symaddr: e.write(e.addr(g), b"\0" * 8)
    r = e.call(FN, e.file, c["cmd"], e.user)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, list(e.log)[-6:])
    return [r.v0, list(e.log), e.read(e.user, 0x1000), e.read(e.file, 256), e.read(e.dev, 512), e.read(e.core, 2048),
            [e.read(x, 512) for x in e.sub], [e.read(x, 512) for x in e.attr], [e.read(x, 64) for x in e.pad],
            e.read(e.regs + 0x40060, 4), bytes(e.uc.mem_read(0, 0x1000)), e.read(e.addr("isp_dual_buf"), 4)]


if getattr(st, "unknown", None) or getattr(ou, "unknown", None):
    pass
bad = {}; stops = {}; ncase = 0
allc = CMDS + OTHER + (OWN if a.self else [])
for k in range(a.n):
    for cmd in allc:
        if cmd in OTHER and k >= 3: continue
        if a.self and cmd in FRONT: continue
        c = gen(k, cmd); curcmd[0] = cmd
        if not a.self and cmd in FRONT + ALGO + SKIP:
            if k < 40: mode[0] = "front"; run(st, c); mode[0] = "live"
            continue
        ncase += 1
        rs = run(st, c)
        if cmd == 0xc00c5416 and rs[0] != "STOP" and k % 3:      # second try with the size the stock code asked for
            hint = [x for x in rs[1] if x[0] == "printf" and "Buf size Error" in x[2]]
            if hint: c["user"][8:12] = P(hint[0][-2]); rs = run(st, c)
        if rs[0] == "STOP":
            stops[cmd] = stops.get(cmd, 0) + 1
            if stops[cmd] <= 1 and not a.tally: print("ref stopped cmd %#x: %s" % (cmd, str(rs)[:500]))
            continue
        ro = run(ou, c)
        if rs != ro:
            bad[cmd] = bad.get(cmd, 0) + 1
            if bad[cmd] <= int(os.environ.get("SHOW", 1)) and not a.tally:
                if ro[0] == "STOP": print("MISMATCH cmd %#x case %d: ours stopped %s" % (cmd, k, str(ro)[:600])); continue
                d = [i for i in range(len(rs)) if rs[i] != ro[i]]
                print("MISMATCH cmd %#x case %d (dual mode %#x, dual buf %#x): fields %s" % (cmd, k, struct.unpack_from("<I", c["core"], 0x2ec)[0], c["dual"], d))
                for i in d[:2]:
                    if i == 1:
                        j = next((j for j in range(min(len(rs[1]), len(ro[1]))) if rs[1][j] != ro[1][j]), min(len(rs[1]), len(ro[1])))
                        print("  log entry %d of %d/%d\n   ref  %s\n   ours %s" % (j, len(rs[1]), len(ro[1]), str(rs[1][max(0, j - 1):j + 2])[:700], str(ro[1][max(0, j - 1):j + 2])[:700]))
                    else: print("  field %d ref %s\n          ours %s" % (i, str(rs[i])[:300], str(ro[i])[:300]))
if a.tally or bad or stops:
    for cmd in allc:
        if bad.get(cmd) or stops.get(cmd): print("  cmd %#x: %d mismatches, %d ref stops" % (cmd, bad.get(cmd, 0), stops.get(cmd, 0)))
# +0x2d00 / +0x2d04 (li v0,0; b +0x2cd4 after an unconditional branch) cannot be reached in the stock function
want = set(range(b, b + SIZE, 4)) - {b + 0x2d00, b + 0x2d04}; miss = sorted(want - covered - front_cov) if not a.self else []
runs = []
for m in miss:
    if runs and m == runs[-1][1] + 4: runs[-1][1] = m
    else: runs.append([m, m])
# a never-run range counts against the compared commands unless a FRONT / ALGO / --skip command runs next to it
livemiss = []
for x, y in runs:
    who = set()
    for ad in (x - 8, x - 4, y + 4, y + 8): who |= near.get(ad, set())
    if not who & set(FRONT + ALGO + SKIP): livemiss.append((x, y))
    if os.environ.get("NEAR"):
        print("  never run +%#x..%#x (%d insns): neighbours run by %s" % (x - b, y - b, (y - x) // 4 + 1, " ".join("%#x" % w for w in sorted(who))))
print("oracle_t40_unlocked_ioctl_539%s: %d cases, mismatches %d in %d commands, ref stops %d%s" % (
    " (self)" if a.self else "", ncase, sum(bad.values()), len(bad), sum(stops.values()),
    "" if a.self else ", stock coverage %d/%d insns (+%d only front-end / algo commands)%s" % (len(covered & want), len(want), len((front_cov - covered) & want), " never run %d" % len(miss) + ("" if not livemiss else ", next to compared commands only: " + ",".join("+%#x..%#x" % (x - b, y - b) for x, y in livemiss[:40])))))
sys.exit(1 if bad or stops or (not a.self and livemiss) else 0)
