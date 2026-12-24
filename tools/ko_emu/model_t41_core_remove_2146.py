#!/usr/bin/env python3
"""model_t41_core_remove_2146.py OUR_T41_NOINL_O [VENDOR_T41_KO] [--n 400] [--seed 2146]

tx_isp_core_remove order (openimp #2146 A-04, beyond vendor): our object in Unicorn with the kernel calls stubbed
(logged in order).  Per case: drvdata / core present or NULL, bring-up level, core state, tuning pointer, and
ispcore_sd = this subdev or another one.  Required: when the core is present, the three frame works
(main_fs_work, main_fd_work, t41_native_awb_work) are cancelled (cancel_work_sync) before tx_isp_subdev_deinit,
which comes before kfree(core); ispcore_sd is 0 at the first cancel when it pointed to this subdev and untouched
otherwise.  With VENDOR_T41_KO the stock call list of 0x750c4 is printed once for reference (stock has no work
cancel; it calls tisp_deinit(0) after the deinit, see #2146 A-06).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V0

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000; PDEV, SD, CORE, OTHER = 0x0, 0x200, 0x800, 0x1800
CALLS = ("private_platform_get_drvdata", "private_platform_set_drvdata", "private_kfree", "cancel_work_sync",
         "tx_isp_subdev_deinit", "isp_core_tuning_deinit", "ispcore_slake_module", "tisp_deinit")


class Side:
    def __init__(self, path, ours=True):
        self.ours = ours; self.log = []; self.drv = 0
        hle = {n: (lambda n: lambda e: self.call(n, e))(n) for n in CALLS}
        self.e = e = KoEmu(path, hle=hle, max_insns=100_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.sd = e.symaddr.get("ispcore_sd")
        self.works = {e.symaddr[n]: n for n in ("main_fs_work", "main_fd_work", "t41_native_awb_work") if n in e.symaddr}
    def call(self, n, e):
        a0 = e.get_reg(UC_MIPS_REG_A0)
        sd = struct.unpack("<I", e.read(self.sd, 4))[0] if self.sd else None
        self.log.append((n, self.works.get(a0, a0), sd))
        return self.drv if n == "private_platform_get_drvdata" else 0
    def run(self, c):
        e = self.e; e.write(KVA, c["mem"]); self.log = []; self.drv = c["drv"]
        if self.ours:
            e.write(e.symaddr["t41_bringup_at_load"], struct.pack("<i", c["bring"]))
            e.write(self.sd, struct.pack("<I", c["sd"]))
        r = e.call("tx_isp_core_remove", KVA + PDEV)
        return r.stop, e.get_reg(UC_MIPS_REG_V0), list(self.log)


def gen(rnd):
    mem = bytearray(rnd.randbytes(KSZ)); w = lambda o, v: mem.__setitem__(slice(o, o + 4), struct.pack("<I", v & M))
    core = rnd.random() < 0.85
    w(SD + 0x10c, KVA + CORE if core else 0); w(CORE + 0x128, rnd.choice([0, 1, 2, 3, 4])); w(CORE + 0x230, rnd.choice([0, KVA + OTHER]))
    drv = KVA + SD if rnd.random() < 0.9 else 0
    return {"mem": bytes(mem), "drv": drv, "core": core and drv != 0, "bring": rnd.choice([3, 3, 2, 0]),
            "sd": rnd.choice([KVA + SD, KVA + SD, KVA + OTHER, 0])}


def check(c, r):
    if r[0] is not None: return "stop %s" % r[0]
    names = [x[0] for x in r[2]]
    if not c["core"]: return "" if "tx_isp_subdev_deinit" not in names and "cancel_work_sync" not in names else "work on a missing core"
    cw = [x for x in r[2] if x[0] == "cancel_work_sync"]
    if sorted(x[1] for x in cw) != ["main_fd_work", "main_fs_work", "t41_native_awb_work"]: return "cancels %s" % [x[1] for x in cw]
    if names.count("tx_isp_subdev_deinit") != 1: return "deinit count"
    di = names.index("tx_isp_subdev_deinit")
    if max(i for i, n in enumerate(names) if n == "cancel_work_sync") > di: return "cancel after deinit"
    kf = [i for i, x in enumerate(r[2]) if x[0] == "private_kfree" and x[1] == KVA + CORE]
    if len(kf) != 1 or kf[0] < di: return "kfree(core) not after the deinit"
    want_sd = 0 if c["sd"] == KVA + SD else c["sd"]
    if cw[0][2] != want_sd: return "ispcore_sd %#x at the first cancel (want %#x)" % (cw[0][2], want_sd)
    return ""


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours"); ap.add_argument("vendor", nargs="?")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=2146); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); bad = full = 0
    if a.vendor:
        V = Side(a.vendor, ours=False); c = gen(random.Random(1)); c["drv"] = KVA + SD
        print("stock 0x750c4 calls: %s" % " ".join(x[0] for x in V.run(c)[2]))
    for n in range(a.n):
        c = gen(rnd); r = O.run(c); full += c["core"]
        if r[0] is not None: O = Side(a.ours)
        d = check(c, r)
        if d:
            bad += 1
            if bad <= a.show: print("case %d core %s sd %#x: %s (%s)" % (n, c["core"], c["sd"], d, " ".join(x[0] for x in r[2])))
    print("model_t41_core_remove_2146: %d cases (%d with a core), %d mismatches" % (a.n, full, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
