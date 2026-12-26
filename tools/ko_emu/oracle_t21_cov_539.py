#!/usr/bin/env python3
"""oracle_t21_cov_539.py VENDOR_T21_KO OUR_O OUR_NOINL_O [--set probes|params] [--mutate] [--jobs 4]   (openimp #539)

tx_isp_core_probe, tx_isp_fs_probe, tx_isp_vic_probe against stock (probe_trace), on top of tests/t21probe_*.spec: heap blocks and
stack hold garbage before the call, every allocation / init exit is taken, the notes are compared as rendered text, the
mutex names as strings, the callee-saved registers and $sp must survive, nothing is written behind a block.
Behaviour that no vendor compare can show, on our object in Unicorn:
  tx_isp_fs_probe with a failing private_misc_register on channel k (beyond vendor, docs/BEYOND_VENDOR.md): -ENOENT as in
    stock, but channels k-1..0 are taken down once each and both heap blocks and the subdev are released.  Stock
    (0x7bc8..0x7bd8) never takes channel 0 down, frees only the device, and for k = 0 counts down from -1.
    Without memory for the channel array: -ENOMEM, device released; stock (0x7aa4..0x7ac4) hands NULL to memset (oops).
  t21_tuning_ctl_s: the sensor fps word (0x080000e0) with a zero denominator is answered with -EINVAL, every other fps
    word is handed on untouched (beyond vendor, #1979).
  tx_isp_fs_platform_device_platform_release: an empty function (`jr ra; nop`); stock has no release callback.
--mutate: single-instruction mutants (immediate + 1, load / store offset + 4, beq <-> bne) of the functions of FUNCS, each
must fail the oracle of its function: the stock compares (t33_binoracle.py with a spec), the refused ids
(oracle_t21_param_refuse.py) or the checks above.  Every survivor is red, except the instructions of EQUIV: their mutant cannot be observed (reason per entry).
"""
import argparse, concurrent.futures, os, re, struct, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
from elftools.elf.elffile import ELFFile
from ko_emu import BASE, KoEmu
from mut_t21_helpers import sites
from unicorn import UC_HOOK_CODE, mips_const as mc
from unicorn.mips_const import UC_MIPS_REG_V0

# (function, instruction word) -> why its mutant changes nothing; another compiler output has other words = red again
EQUIV = {("tx_isp_core_probe", 0xa220006d): "sb zero,109(s1): has_scaler = 0 in the block that memset has cleared; the byte next to it is 0 as well",
         ("tx_isp_fs_probe", 0xae800224): "sw zero,548(s4): lock word = 0 in the cleared channel; the word next to it is 0 as well",
         ("tx_isp_fs_probe", 0x26c20001): "addiu v0,s6,1: channels to take down; one more visits the channel whose registration failed, its state is still 0 = skipped",
         ("tisp_defog_param_array_get", 0x2c430016): "sltiu v1,v0,22: v0 = id - 0x155 and only 0x154..0x16a get here (all run): 22 never occurs",
         ("t21_tuning_ctl_s", 0x244500e1): "addiu a1,v0,225: pivot of the switch; only id 0x080000e1 takes the other half, no arm there either (all ids of the window run)"}
ARMS = (0x009a091a, 0x0098091f, 0x08000023, 0x0800002c, 0x08000034, 0x08000062, 0x08000082, 0x08000083, 0x08000085, 0x080000a6, 0x080000e3, 0x08000167)
M = 0xffffffff; FPS = 0x080000e0; REL = "tx_isp_fs_platform_device_platform_release"
# function -> (object, specs, also the refused ids, also the checks of this file)
FUNCS = {"tisp_clm_param_array_set": ("plain", "t21pa_clmset", 1, 0), "tisp_defog_param_array_get": ("plain", "t21pa_defogget", 1, 0),
         "tx_isp_core_probe": ("noinl", "t21probe_core", 0, 0), "tx_isp_fs_probe": ("noinl", "t21probe_fs", 0, 1),
         "tx_isp_vic_probe": ("noinl", "t21probe_vic", 0, 0), "t21_tuning_ctl_s": ("noinl", None, 0, 1)}


SETS = {"probes": ("tx_isp_core_probe", "tx_isp_fs_probe", "tx_isp_vic_probe", REL), "params": ("tisp_clm_param_array_set", "tisp_defog_param_array_get", "t21_tuning_ctl_s")}


SAVED = [getattr(mc, "UC_MIPS_REG_" + r) for r in ("S0", "S1", "S2", "S3", "S4", "S5", "S6", "S7", "FP", "GP", "SP")]
SIZE = {"tx_isp_core_probe": 0x1a0, "tx_isp_fs_probe": 0xe8, "tx_isp_vic_probe": 0x164}
SLOT = {"tx_isp_core_probe": 0xa0, "tx_isp_fs_probe": 0x2c0, "tx_isp_vic_probe": 0}


def probe_trace(e, fn, npads=3, types=(1, 1, 1), nomem=None, init=0, reg_fail=None, tuning=1, state=0, badpads=0):
    """(return value, calls with their arguments, blocks after the call) of one probe run"""
    log = []; blk = []; e.heap_reset(); g = e.get_reg; e.max_insns = 200000
    pads = e.alloc(0x24 * 4, b"".join(bytes([0, 0, 0, 0, i, types[i % 3]]) + bytes([0x40 + i]) * 0x1e for i in range(4)))
    pd = e.alloc(16, bytes(range(0x31, 0x41))); pdev = e.alloc(0x100, bytes(0x58) + struct.pack("<I", pd) + bytes(0xa4)); tun = e.alloc(0x5000, struct.pack("<5120I", *range(0x1000, 0x2400)))
    def where(a):
        for n, base, size in [("pads", pads, 0x90), ("pdata", pd, 16), ("pdev", pdev, 0x100), ("tuning", tun, 0x5000)] + [("block%d" % i, x, n + 16) for i, (x, n) in enumerate(blk)]:
            if base <= a < base + size: return "%s+%#x" % (n, a - base)
        return "?" if a > 0xffff else a
    s = lambda a: e.read(a, 200).split(b"\0")[0].decode("latin1")
    def trap(n, f):
        if e.symaddr.get(n) is not None: e.stubname[e.symaddr[n]] = n
        def h(_): r = f(*[g(getattr(mc, "UC_MIPS_REG_A%d" % i)) for i in range(4)]); return ((r or 0) & M, 0)
        e.hle[n] = h
    def kmalloc(n, flags, *_):
        i = sum(1 for x in log if x[0] == "kmalloc"); log.append(("kmalloc", n, flags))
        if i == nomem: return 0
        b = e.alloc(n + 16, bytes([0xa5]) * (n + 16)); blk.append((b, n)); return b
    def sdinit(dev, sd, ops, _):
        log.append(("subdev_init", where(dev), where(sd)))
        if not init and SLOT[fn]: e.write(sd + 0xc8, struct.pack("<2I", npads, badpads or pads)); e.write(sd + 0xe8, struct.pack("<I", state)) if fn == "tx_isp_core_probe" else None
        return init
    def reg(a, *_):
        i = (a - blk[1][0]) // 0x2c0 if len(blk) > 1 else "?"; log.append(("register", i, where(a), s(struct.unpack("<I", e.read(a + 4, 4))[0]))); return -5 if i == reg_fail else 0
    def printf(lv, f, a2, a3): it = iter((a2, a3)); log.append(("note", lv, re.sub(r"%([sd])", lambda m: s(next(it)) if m.group(1) == "s" else str(next(it)), s(f))))
    def spr(d, f, v, _): log.append(("sprintf", where(d))); e.write(d, s(f).replace("%d", str(v)).encode() + b"\0")
    def free(a, *_):      # what the freed device still points at: ours clears the channel pointer before the release
        w = where(a); log.append(("free", w, struct.unpack("<2I", e.read(a + 0xdc, 8))[0] == 0) if fn == "tx_isp_fs_probe" and w.startswith("block0") else ("free", w))
    plain = lambda n, k: lambda *r: log.append((n,) + tuple(where(x) for x in r[:k]))
    for n, f in (("private_kmalloc", kmalloc), ("tx_isp_subdev_init", sdinit), ("private_misc_register", reg), ("isp_printf", printf), ("sprintf", spr), ("private_kfree", free), ("kfree", free),
                 ("__mutex_init", lambda l, n, *_: log.append(("mutex", where(l), s(n)))), ("isp_core_tuning_init", lambda c, *_: log.append(("tuning_init", where(c))) or (tun if tuning else 0))): trap(n, f)
    for n, k in (("tx_isp_subdev_deinit", 1), ("tx_isp_frame_chan_deinit", 1), ("private_platform_set_drvdata", 2), ("private_init_completion", 1), ("__init_waitqueue_head", 1),
                 ("private_spin_lock_init", 1), ("ispcore_slake_module", 1), ("sensor_early_init", 1), ("private_misc_deregister", 1)): trap(n, plain(n, k))
    def fill(_): a, v, n, x = (g(getattr(mc, "UC_MIPS_REG_A%d" % i)) for i in range(4)); log.append(("memset", where(a), v, n)); e.write(a, bytes([v & 255]) * n); return a, 0
    e.hle["memset"] = fill
    old = None
    def first(uc, ad, sz, u):
        nonlocal old
        if old is not None: return
        for i, r in enumerate(SAVED[:9]): e.uc.reg_write(r, 0x5a000001 + 16 * i)
        old = [g(r) for r in SAVED]; e.write(old[-1] - 0x400, bytes([0x5a]) * 0x400)
    hk = e.uc.hook_add(UC_HOOK_CODE, first, begin=e.symaddr[fn], end=e.symaddr[fn] + 3)
    try: r = e.call(fn, pdev)
    except Exception as x: return ("exception", type(x).__name__), log, []
    finally: e.uc.hook_del(hk)
    if r.stop is not None: return ("stop", str(r.stop)[:80]), log, []
    if [g(x) for x in SAVED] != old: return ("saved registers changed",), log, []
    def words(a, n):      # pointers into the module by class only: tests/t21probe_*.spec compares them by symbol
        out = []
        for w in struct.unpack("<%dI" % (n // 4), e.read(a, n)):
            x = where(w); out.append(x if x != "?" else "module" if BASE <= w < e.end or w >> 16 == 0x7000 else w)
        return out
    return ("ret", g(mc.UC_MIPS_REG_V0)), log, [words(x, n + 16) for x, n in blk] + [words(pads, 0x90)]


CASES = {"tx_isp_vic_probe": [{}, {"nomem": 0}, {"init": -5}],
         "tx_isp_fs_probe": [{"npads": n, "types": t} for n in range(4) for t in ((1, 1, 1), (0, 1, 1), (1, 0, 1), (1, 1, 0))] + [{"nomem": 0}, {"init": -5}]}
CASES["tx_isp_core_probe"] = CASES["tx_isp_fs_probe"] + [{"nomem": 1}] + [{"tuning": 0, "state": i} for i in range(4)] + [{"state": 3}]


PIDS = {"tisp_clm_param_array_set": range(0x151, 0x154), "tisp_defog_param_array_get": range(0x154, 0x16b)}      # accepted ids


def guarded(e, fn, *args):
    """run fn with garbage in the callee-saved registers; (result or None when it stopped or broke a saved register, executed instructions)"""
    old = []; g = e.get_reg
    def first(uc, ad, sz, u):
        if old: return
        for i, r in enumerate(SAVED[:9]): e.uc.reg_write(r, 0x5a000001 + 16 * i)
        old.extend(g(r) for r in SAVED); e.write(old[-1] - 0x400, bytes([0x5a]) * 0x400)
    hk = e.uc.hook_add(UC_HOOK_CODE, first, begin=e.symaddr[fn], end=e.symaddr[fn] + 3)
    try: r = e.call(fn, *args)
    except Exception: return None, 0
    finally: e.uc.hook_del(hk)
    return (None if r.stop is not None or [g(x) for x in SAVED] != old else g(UC_MIPS_REG_V0)), r.insns


def param_trace(e, fn, pid):
    """(return value, copies as (offset in the caller's buffer, length), size word) of one tuning table entry call, instructions"""
    log = []; e.heap_reset(); g = e.get_reg; e.max_insns = 20000; b = e.alloc(8192, bytes(range(256)) * 32); q = e.alloc(4, bytes(4))
    def copy(_):
        d, s, n = (g(getattr(mc, "UC_MIPS_REG_A%d" % i)) for i in range(3)); e.write(d, e.read(s, n)); log.append(((s if fn.endswith("set") else d) - b, n)); return d, 0
    e.hle["memcpy"] = copy
    for n in ("isp_printf", "tiziano_set_parameter_clm"):
        if e.symaddr.get(n) is not None: e.stubname[e.symaddr[n]] = n
        e.hle[n] = lambda _, n=n: (log.append(n), 0)[1:] + (0,)
    v, insns = guarded(e, fn, pid, b, q); return (v, log, bytes(e.read(q, 4))), insns


def param_diff(vendor, path, fns, first=False):
    n = 0; bad = []
    if not fns: return n, bad
    V = KoEmu(vendor); O = KoEmu(path)
    for fn in fns:
        for i in PIDS[fn]:
            if bad and first: return n, bad
            n += 1; v, o = param_trace(V, fn, i)[0], param_trace(O, fn, i)[0]
            if v != o or v[0] is None: bad.append((fn, "id %#x: stock %s ours %s" % (i, v, o)))
        far = param_trace(O, fn, 0x7fffffff)
        for i in list(range(0x100, 0x200)) + [0, 0x80000000, M]:      # a refused id never gets to the jump table: same path for all
            if i in PIDS[fn]: continue
            if bad and first: return n, bad
            n += 1; o = param_trace(O, fn, i)
            if o != far or far[0][0] != M: bad.append((fn, "refused id %#x: %s, id 0x7fffffff: %s" % (i, o, far)))
    return n, bad


def probe_diff(vendor, path, fns, first=False):
    """stock against ours over CASES: (cases, differences)"""
    n = 0; bad = []
    if not fns: return n, bad
    V = KoEmu(vendor); O = KoEmu(path)
    for fn in fns:
        for c in CASES[fn]:
            if bad and first: return n, bad
            n += 1; v, o = probe_trace(V, fn, **c), probe_trace(O, fn, **c)
            if v != o: bad.append((fn, "%s: %s" % (c, next("stock %s ours %s" % (x, y) for x, y in zip(flat(v), flat(o)) if x != y) if len(flat(v)) == len(flat(o)) or flat(v)[:3] != flat(o)[:3] else "stock calls %s ours %s" % (v[1], o[1]))))
    return n, bad


def flat(t): return [t[0]] + list(t[1]) + [("block", i, "+%#x" % (4 * j), w) for i, b in enumerate(t[2]) for j, w in enumerate(b)]


def fs_fail(e, k):
    """(return value, calls after the last registration) of tx_isp_fs_probe when the registration of channel k fails"""
    r, log, _ = probe_trace(e, "tx_isp_fs_probe", reg_fail=k); regs = [x[1] for x in log if x[0] == "register"]
    i = max((j for j, x in enumerate(log) if x[0] == "register"), default=0); return (r[-1], regs, log[i + 1:])


def own(path, fns):
    """the checks of this file on our object: list of (function, text); counts the cases"""
    bad = []; n = 0
    if "tx_isp_fs_probe" in fns:
        e = KoEmu(path)
        for k in range(3):
            n += 1; r = fs_fail(e, k)
            want = (M - 1, list(range(k + 1)), [("note", 2, "Failed to register framechan%d!\n" % k)] + [("tx_isp_frame_chan_deinit", "block1+%#x" % (i * 0x2c0)) for i in range(k - 1, -1, -1)] + [("free", "block1+0x0"), ("tx_isp_subdev_deinit", "block0+0x0"), ("free", "block0+0x0", True)])
            if r != want: bad.append(("tx_isp_fs_probe", "registration %d fails: %s, expected %s" % (k, r, want)))
        n += 1; r, log, _ = probe_trace(e, "tx_isp_fs_probe", badpads=0xfffff100)
        if r != ("ret", M - 21) or log[-3:] != [("free", "block1+0x0"), ("tx_isp_subdev_deinit", "block0+0x0"), ("free", "block0+0x0", True)] or any(x[0] == "register" for x in log): bad.append(("tx_isp_fs_probe", "error pointer as pads: %s %s" % (r, log)))
        n += 1; r, log, _ = probe_trace(e, "tx_isp_fs_probe", nomem=1); i = [x[0] for x in log].index("subdev_init") if len(log) > 1 else 0
        if r != ("ret", M - 11) or log[i + 1:] != [("kmalloc", 0x840, 0xd0), ("tx_isp_subdev_deinit", "block0+0x0"), ("free", "block0+0x0", True)]: bad.append(("tx_isp_fs_probe", "no memory for the channels: %s %s" % (r, log)))
    if "t21_tuning_ctl_s" in fns:
        e = KoEmu(path, max_insns=20000)
        for v in [0, 1, 0x7fff, 0x8000, 0xffff, 0x10000, 0x10001, 0x190000, 0x190001, 0x7fff0000, 0x80000000, 0xffff0000, M]:
            n += 1; e.heap_reset(); c = e.alloc(16, struct.pack("<4I", FPS, v, 0x11111111, 0x22222222)); q = e.alloc(4, struct.pack("<I", 0x5a5a5a5a)); r = guarded(e, "t21_tuning_ctl_s", c, q)[0]
            got = ("stop",) if r is None else (r, struct.unpack("<I", e.read(q, 4))[0], struct.unpack("<4I", e.read(c, 16)))
            want = ((0, 0x5a5a5a5a) if v & 0xffff else (1, (-22) & M)) + ((FPS, v, 0x11111111, 0x22222222),)
            if got != want: bad.append(("t21_tuning_ctl_s", "fps word %#x: %s, expected %s" % (v, got, want)))
        arms = set(ARMS)      # ids of the switch: every other id is handed on
        for i in sorted({0x8000000 + i for i in range(0x200)} | {b + i for b in (0x9808f0, 0x9a08f0) for i in range(0x50)} | {x + d & M for x in (0, 0x9e0000, 0x80000000) for d in (-1, 0, 1)}):
            if i == FPS or i in arms: continue
            n += 1; e.heap_reset(); q = e.alloc(4, struct.pack("<I", 0x5a5a5a5a)); r = guarded(e, "t21_tuning_ctl_s", e.alloc(16, struct.pack("<4I", i, 0x190001, 0, 0)), q)[0]
            if r != 0 or e.read(q, 4) != b"ZZZZ": bad.append(("t21_tuning_ctl_s", "id %#x is not handed on: %s" % (i, r)))
    if REL in fns:
        n += 1; f = ELFFile(open(path, "rb")); s = [s for s in f.get_section_by_name(".symtab").iter_symbols() if s.name == REL]
        d = f.get_section(s[0]["st_shndx"]).data()[s[0]["st_value"]:][:s[0]["st_size"]] if len(s) == 1 else b""
        if d != struct.pack("<2I", 0x03e00008, 0): bad.append((REL, "not empty: %s" % d.hex()))
    return n, bad


def fails(a, fn, path):
    """does an oracle of fn report a difference on this object?"""
    kind, spec, refuse, mine = FUNCS[fn]; py = sys.executable
    if subprocess.run([py, os.path.abspath(__file__), a.vendor, path, path, "--only", fn], capture_output=True).returncode: return True
    for n in ("40", "400") if spec else ():      # most mutants die in the first cases
        if subprocess.run([py, os.path.join(H, "t33_binoracle.py"), a.vendor, path, os.path.join(H, "../../tests", spec + ".spec"), "--n", n, "--stop-first"], capture_output=True).returncode: return True
    return bool(refuse and subprocess.run([py, os.path.join(H, "oracle_t21_param_refuse.py"), a.vendor, path, "--only", fn], capture_output=True).returncode)


def fps_arm(path, off):
    """only the fps arm of t21_tuning_ctl_s belongs to the change: is the instruction run for one of its words?"""
    return off in fps_arm.seen.setdefault(path, fps_run(path))
fps_arm.seen = {}


def fps_run(path):
    e = KoEmu(path, max_insns=20000); a0 = e.symaddr["t21_tuning_ctl_s"]; seen = set()
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, u: seen.add(ad - a0))
    for v in (0, 0x190001): c = e.alloc(16, struct.pack("<4I", FPS, v, 0, 0)); e.call("t21_tuning_ctl_s", c, e.alloc(4, bytes(4)))
    return seen


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("noinl"); ap.add_argument("--set", choices=sorted(SETS)); ap.add_argument("--only", choices=sorted(FUNCS)); ap.add_argument("--mutate", action="store_true"); ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args(); fset = (a.only,) if a.only else SETS[a.set] if a.set else sum(SETS.values(), ())
    n = 0; bad = []
    for part in (lambda: probe_diff(a.vendor, a.noinl, [f for f in fset if f in CASES], a.only), lambda: own(a.noinl, fset), lambda: param_diff(a.vendor, a.ours, [f for f in fset if f in PIDS], a.only)):
        if bad and a.only: break
        m, b = part(); n += m; bad += b
    for f, t in bad: print("MISMATCH %s: %s" % (f, t[:600]))
    print("oracle_t21_cov_539: %d cases, %d mismatches" % (n, len(bad)))
    if bad: sys.exit(1)
    if a.only and not a.mutate: return
    for k in (1, 2) if "tx_isp_fs_probe" in fset else (): print("oracle_t21_cov_539: note: stock, registration %d fails: %s" % (k, fs_fail(KoEmu(a.vendor), k)))
    if not a.mutate: return
    funcs = {f: x for f, x in FUNCS.items() if f in fset}
    todo = []; alive = []; equiv = []; cnt = {}; blob = {"plain": open(a.ours, "rb").read(), "noinl": open(a.noinl, "rb").read()}
    for fn, (kind, *_) in funcs.items():
        p = a.ours if kind == "plain" else a.noinl
        todo += [(fn, kind) + s for s in sites(ELFFile(open(p, "rb")), fn) if fn != "t21_tuning_ctl_s" or fps_arm(p, s[0])]
    def one(t):
        fn, kind, off, pos, w = t; b = bytearray(blob[kind]); struct.pack_into("<I", b, pos, w)
        with tempfile.NamedTemporaryFile(suffix=".o") as f: f.write(b); f.flush(); return fn, off, fails(a, fn, f.name), struct.unpack_from("<I", blob[kind], pos)[0]
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for fn, off, dead, word in ex.map(one, todo):
            c = cnt.setdefault(fn, [0, 0]); c[1] += 1; c[0] += dead
            if not dead: (equiv if (fn, word) in EQUIV else alive).append("%s+%#x" % (fn, off))
    for fn, (k, t) in cnt.items(): print("oracle_t21_cov_539: %s %d/%d mutants killed" % (fn, k, t))
    if equiv: print("oracle_t21_cov_539: equivalent (EQUIV): " + " ".join(equiv))
    if len(cnt) != len(funcs): sys.exit("oracle_t21_cov_539: a function without a mutant")
    if alive: sys.exit("oracle_t21_cov_539: alive: " + " ".join(alive))


if __name__ == "__main__":
    main()
