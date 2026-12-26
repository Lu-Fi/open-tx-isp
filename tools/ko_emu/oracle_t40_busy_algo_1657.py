#!/usr/bin/env python3
"""oracle_t40_busy_algo_1657.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 400] [--seed 1657] [--only KEY[,KEY]] [--mutants K]

openimp #1657: functions the T40 chain changed without an executed proof, on the hand-oracle harness of
oracle_t40_ho1224.py (valid objects, planned callee results, ordered callee log with rendered log lines).
Stock against ours, shadow DMA idle and busy (Tzn_Msca_Shd_Sta runs natively on both sides, only the register read is
answered, openimp #1916):
  osd    update_isp_osd: busy = no control call, selector and pending words untouched
  mask   tisp_s_mscaler_mask_attr: waits while busy, then Tzn_Msca_Shd_mask runs natively; when that one finds the DMA
         busy again stock returns with the state lock held, ours releases it (docs/BEYOND_VENDOR.md, #1916): the stock
         log gets that one unlock appended, nothing else is relaxed
  secfd  ispcore_irq_sec_fd_work: busy = slot index not advanced, the sensor ioctl and the exposure slots still run
Ours against a model of what they have to do (no stock counterpart, #65, #1723):
  close  tx_isp_ioctl_algo_close       open  tx_isp_ioctl_awb_algo_open
Every case also checks that each lock taken is released.  --mutants K: K single-instruction mutants of OUR function;
a survivor makes the run fail.  Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t40_ho1224 as H
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V1

u32 = H.u32; M = H.M; FP = H.FP
BUSY = "[Tzn Msca Err] : SHD dma is busy, write reg value is err\n"
H.NARGS.update({"tisp_msca_Shd_ctrl": 2, "msleep": 1, "mutex_lock": 1, "mutex_unlock": 1, "tisp_awb_algo_deinit": 1, "tisp_ae_algo_deinit": 1,
                "tisp_awb_algo_init": 3, "tisp_ae_algo_init": 3, "t40_algo_release_locked": 2, "t40_algo_comp_arm_locked": 2,
                "private_copy_to_user": 3})
STA = [0, 0, 0, 0x100, 0x100, 0xfffffeff, M, 0x12345778]        # shadow status words: bit 8 = busy


def h_sensor(self, _):          # (sd, cmd, {channel, value}): the two words, not the stack address
    a = self.a(3); self.log.append(("ispcore_sensor_ops_ioctl", a[0], a[1]) + struct.unpack("<2I", self.e.read(a[2], 8)))
    return (0, self.g(UC_MIPS_REG_V1))
H.Side.h_ispcore_sensor_ops_ioctl = h_sensor


def fp0(self):                  # the sensor callback of the subdevice: (sd, cmd, {channel, -}): the word, not the stack address
    a = self.a(3); self.log.append(("fp0", a[0], a[1], a[2] & 3, struct.unpack("<I", self.e.read(a[2], 4))[0])); return (0, self.g(UC_MIPS_REG_V1))
def alloc4k(self):              # our kmalloc(2732): GFP_KERNEL from the cache pointer kmalloc_caches[12]
    self.log.append(("kmem_cache_alloc", self.a(2)[1])); return (self.c["rv"]["kmem_cache_alloc"], self.g(UC_MIPS_REG_V1))


def core_obj(s, c):
    core = s.new(c["core"]); sd = s.new(c["sd"]); ops = s.new(bytes(0x20)); sens = s.new(bytes(0x20)); attr = s.new(c["attr"]); e = s.e
    e.write(sd + 268, u32(core)); e.write(sd + 252, u32(ops)); e.write(ops + 12, u32(sens)); e.write(sens + 8, u32(FP)); e.write(core + 464, u32(attr))
    e.write(e.symaddr["ispcore_sd"], u32(sd)); return core


def g_osd(r):
    core = bytearray(r.randbytes(0x700)); struct.pack_into("<I", core, 692, r.randrange(3))
    for i in range(3): struct.pack_into("<I", core, 656 + 12 * i, r.choice([0, 1, 2, 5]))
    return {"core": bytes(core), "sd": r.randbytes(0x200), "attr": r.randbytes(0x200), "rv": {"system_reg_read": r.choice(STA)}}
def b_osd(s, c): core_obj(s, c); return ()


def g_secfd(r):
    core = bytearray(r.randbytes(0x700)); struct.pack_into("<I", core, 696, r.randrange(3))
    for i in range(3): struct.pack_into("<I", core, 660 + 12 * i, r.choice([0, 1, 7]))
    for i in range(9): struct.pack_into("<I", core, 840 + 8 * i, r.choice([0, 0, 1]))
    attr = bytearray(r.randbytes(0x200)); struct.pack_into("<I", attr, 292, r.choice([0, 0, 1]))
    return {"core": bytes(core), "sd": r.randbytes(0x200), "attr": bytes(attr), "rv": {"system_reg_read": r.choice(STA)}}


def g_mask(r):
    buf = bytearray(r.randbytes(288))
    for i in range(12): buf[24 * i] = r.choice([0, 1, 1, 2, 255])
    return {"buf": bytes(buf), "vin": r.choice([0, 0, 1, 2]), "s0": r.randbytes(0x744), "s1": r.randbytes(0x744), "sta": [r.choice(STA) for _ in range(6)] + [0]}
def b_mask(s, c):
    s.e.write(s.e.symaddr["mscaler_s0"], c["s0"]); s.e.write(s.e.symaddr["mscaler_s1"], c["s1"]); return (c["vin"], s.new(c["buf"]))
_plan = H.Side.plan
def plan(self, name):           # "sta": the status words of a case in reading order, the last one repeats
    if name == "system_reg_read" and "sta" in (self.c or {}):
        k = sum(1 for x in self.log if x[0] == name); return self.c["sta"][min(k, len(self.c["sta"]) - 1)]
    return _plan(self, name)
H.Side.plan = plan


def x_mask(s, c, log):
    """ours releases the state lock on the busy return of Tzn_Msca_Shd_mask"""
    if log and log[-1][0] == "isp_printf" and log[-1][-1] == BUSY and log[-3][0] == "_raw_spin_lock_irqsave":
        k = sum(1 for x in log if x[0] == "_raw_spin_lock_irqsave") - 1
        flags = random.Random("%d/%s/%d" % (c["seed"], "_raw_spin_lock_irqsave", k)).choice(H.RV["_raw_spin_lock_irqsave"])
        return log + (("_raw_spin_unlock_irqrestore", log[-3][1], flags),)
    return log


def g_close(r): return {"awb": r.randrange(2), "ch": r.choice([0, 0, 1, 1, 2, 3, M])}
def b_close(s, c): return (c["awb"], c["ch"])
def m_close(s, c):
    if c["ch"] > 1: return -22 & M, ()
    mx = s.e.symaddr["t40_algo_mutex"]; n = "awb" if c["awb"] else "ae"
    return 0, (("mutex_lock", mx), ("tisp_%s_algo_deinit" % n, c["ch"]), ("tisp_%s_algo_init" % n, c["ch"], 0, 0),
               ("t40_algo_release_locked", c["awb"], c["ch"]), ("mutex_unlock", mx))


def g_open(r):
    return {"arg": r.choice([0, 0x7f001000, r.randrange(1 << 32)]), "req": r.randbytes(68), "ch": r.choice([0, 0, 1, 1, 2, 7, M]), "info": [r.choice([0, 0x60700000]) for _ in range(2)],
            "rv": {"kmem_cache_alloc": r.choice([0, 0x60600000, 0x60600000]), "private_copy_to_user": r.choice([0, 0, 0, 28, 5])}}
def b_open(s, c):
    s.req = s.new(c["req"]); s.e.write(s.req + 4, u32(c["ch"])); s.e.write(s.e.symaddr["awb_info_mine"], u32(*c["info"])); return (c["arg"], s.req)
def m_open(s, c):
    ch = c["ch"]
    if ch > 1: return -22 & M, ()
    mx = s.e.symaddr["t40_algo_mutex"]; log = [("mutex_lock", mx), ("t40_algo_comp_arm_locked", 1, ch)]; info = c["info"][ch]
    if not info: log.append(("kmem_cache_alloc", 0x24000c0)); info = c["rv"]["kmem_cache_alloc"]
    s.want_info = list(c["info"]); s.want_info[ch] = info
    if not info: return -12 & M, tuple(log + [("mutex_unlock", mx)])
    log += [("tisp_awb_algo_init", ch, 1, s.req), ("mutex_unlock", mx), ("private_copy_to_user", c["arg"], s.req, 28)]
    if c["rv"]["private_copy_to_user"]:
        return -14 & M, tuple(log + [("isp_printf", 2, 2)])
    return 0, tuple(log)


FNS = {
    "osd": dict(names=("update_isp_osd",), gen=g_osd, build=b_osd, traps=("system_reg_read", "tisp_msca_Shd_ctrl")),
    "secfd": dict(names=("ispcore_irq_sec_fd_work",), gen=g_secfd, build=b_osd, void=1, traps=("system_reg_read", "tisp_msca_Shd_ctrl", "ispcore_sensor_ops_ioctl")),
    "mask": dict(names=("tisp_s_mscaler_mask_attr",), gen=g_mask, build=b_mask, globals=(("mscaler_s0", 0x744), ("mscaler_s1", 0x744)), fixlog=x_mask,
                 traps=("system_reg_read", "system_reg_write")),
    "close": dict(names=("tx_isp_ioctl_algo_close",), gen=g_close, build=b_close, model=m_close,
                  traps=("tisp_awb_algo_deinit", "tisp_awb_algo_init", "tisp_ae_algo_deinit", "tisp_ae_algo_init", "t40_algo_release_locked")),
    "open": dict(names=("tx_isp_ioctl_awb_algo_open",), gen=g_open, build=b_open, model=m_open, globals=(("awb_info_mine", 8),),
                 traps=("tisp_awb_algo_init", "t40_algo_comp_arm_locked", "private_copy_to_user")),
}


def balance(log):
    held = []
    for t in log:
        if t[0] in ("mutex_lock", "_raw_spin_lock_irqsave"): held.append(t[1])
        elif t[0] in ("mutex_unlock", "_raw_spin_unlock_irqrestore"):
            if t[1] not in held: return "unlock without lock"
            held.remove(t[1])
    return "lock still held" if held else None


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1657); ap.add_argument("--only", default=""); ap.add_argument("--mutants", type=int, default=0)
    a = ap.parse_args(); rc = 0
    for key in a.only.split(",") if a.only else FNS:
        f = FNS[key]; O = H.Side(a.ours, f["traps"], True); V = None if "model" in f else H.Side(a.vendor, f["traps"]); R = V or O
        if key == "secfd":              # our pointer plausibility test (heap addresses are no kernel addresses here), our flip hook
            for n, h in (("regtrace_is_kernel_ptr", lambda _: (int(O.g(UC_MIPS_REG_A0) >= 0x60000000), O.g(UC_MIPS_REG_V1))), ("t40_sensor_flip_apply", lambda _: (0, O.g(UC_MIPS_REG_V1)))):
                O.e.stubname[O.e.symaddr[n]] = n; O.e.hle[n] = h
        for s in (O, V) if key == "secfd" and V else ():
            s.e.hle["fp0"] = lambda _, s=s: fp0(s)
        copies = set()
        if key == "mask":               # our field copies: 2 (position words) or 4 bytes (colour); a longer one reads past its variable
            mc = O.e.hle["memcpy"]; O.e.hle["memcpy"] = lambda e: (copies.add(O.g(UC_MIPS_REG_A2)), mc(e))[1]
        if key == "open": O.e.hle["kmem_cache_alloc"] = lambda _: alloc4k(O)
        fn = f["names"][0]; A0 = R.e.symaddr[fn]; size = [s["st_size"] for s in R.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
        seen = set(); R.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, A0, A0 + size - 1)
        def differs1(c, rv):
            if key == "secfd": O.e.write(O.e.symaddr["t40_worker_runs"], bytes(8))
            copies.clear(); ro = O.run(f, c)
            if copies - {2, 4}: return "copy of %s bytes" % sorted(copies)
            if ro[0] is not None: return "ours stops: %s" % (ro[0],)
            if balance(ro[2]): return balance(ro[2])
            if V is None:
                want, log = f["model"](O, c)         # the error print: level and its line number (twice in the text)
                got = tuple((x[0], x[1], x[-1].count("1756")) if x[0] == "isp_printf" else x for x in ro[2])
                if ro[1] != want: return "ret %#x, model %#x" % (ro[1], want)
                if got != log: return "log %s, model %s" % (got, log)
                if key == "open" and c["ch"] < 2 and ro[3][-1] != u32(*O.want_info): return "awb_info_mine"
                return None
            if key == "secfd" and O.e.read(O.e.symaddr["t40_worker_runs"], 8) != u32(0, 1): return "t40_worker_runs (our counter)"
            return None if H.same(V, O, rv, ro) else H.first_diff(V, O, rv, ro)
        rnd = random.Random(a.seed); bad = 0; cases = []; busy = 0
        for k in range(a.n):
            c = f["gen"](rnd); c["seed"] = a.seed * 100000 + k; rv = None
            if V is not None:
                rv = V.run(f, c)
                if rv[0] is not None: sys.exit("%s: the stock function stopped in case %d: %s" % (fn, k, rv[0]))
                if "fixlog" in f: rv = rv[:2] + (f["fixlog"](V, c, rv[2]),) + rv[3:]
                busy += bool((c["sta"][0] if "sta" in c else c["rv"]["system_reg_read"]) & 0x100)
            cases.append((c, rv)); d = differs1(c, rv)
            if d:
                bad += 1
                if bad <= 3: print("%s case %d: %s" % (fn, k, str(d)[:700]))
        cov = len(seen)         # before the mutants
        print("oracle_t40_busy_algo_1657 %s/%s: %d cases%s, %d mismatches; %s insns run %d/%d" % (key, fn, a.n, " (%d busy)" % busy if V else "", bad, "vendor" if V else "our", cov, size // 4))
        if bad or cov != size // 4: rc = 1
        if a.mutants and not bad:
            sub = cases[:150]
            killed, nm, alive = H.mutants(O, fn, a.mutants, random.Random(a.seed), lambda: any(differs1(c, rv) for c, rv in sub), f.get("equiv", {}))
            print("oracle_t40_busy_algo_1657 %s/%s: mutants %d of %d killed; alive: %s" % (key, fn, killed, nm, " ".join(alive) or "-"))
            if not killed or alive: rc = 1
    sys.exit(rc)


if __name__ == "__main__":
    main()
