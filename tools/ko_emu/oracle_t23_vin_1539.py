#!/usr/bin/env python3
"""oracle_t23_vin_1539.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 1539] [--only NAME]

openimp #1539 #1532 #1523 #1547: the vendor (tx-isp-t23.ko) against our object (OUR_T23_O = tx_isp_t23_core.o built
by check-soc.sh) in Unicorn for
  vin_s_stream               state test on +0xf4, ops->video->s_stream, -515                      (#1523)
  ioctl_set_input            subdev_sensor_ops_ioctl(sd, 0x2000004, &input) -> set_input           (#1532, #1547)
  ioctl_get_input            subdev_sensor_ops_ioctl(sd, 0x2000003, &input)                         (#1547)
  ispcore_activate_module    clocks, channel states, tuning event, the 16 subdev activate calls     (#1539)
Every callee (sensor / subdev ops, isp_printf, mutex, clocks) is a Python stub that logs its arguments and returns
the value of the case; pointers into the stack are logged as the word they point to.  Compared: stop reason, v0 and
the call log, plus the state words the function writes.  Coverage: share of the vendor instructions executed.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1,
                                UC_MIPS_REG_SP)

M = 0xffffffff
CB = 0x71000000            # callback page: one 16-byte slot per Python callback
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000)
        self.ours = ours; self.log = []; self.case = None; self.ncb = 0; self.handles = {}
        e.uc.mem_map(CB, 0x1000)
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: None, None, CB, CB + 0xfff)
        self.sp0 = None
        trap = {"isp_printf": self.h_print, "printf": self.h_printf, "private_mutex_lock": self.h_lock,
                "private_mutex_unlock": self.h_unlock, "mutex_lock": self.h_lock, "mutex_unlock": self.h_unlock,
                "private_clk_get_rate": self.h_get_rate, "private_clk_set_rate": self.h_set_rate,
                "private_clk_enable": self.h_enable, "clk_get_rate": self.h_get_rate, "clk_set_rate": self.h_set_rate,
                "clk_enable": self.h_enable, "clk_prepare_enable": self.h_enable,
                "get_isp_clk": lambda _: self.r(self.case["isp_clk"]), "get_isp_clka": lambda _: self.r(self.case["isp_clka"]),
                "get_clk_name": lambda _: self.r(self.s_clk), "get_clka_name": lambda _: self.r(self.s_clka),
                "ispcore_set_clk_parent.isra.0": self.h_parent_v, "t23_clk_op_get": self.h_get,
                "clk_set_parent": self.h_parent_o, "clk_put": lambda _: self.r(0), "t23_clk_op_log": lambda _: self.r(0),
                "clk_get": self.h_get2}
        for n, f in trap.items():
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.s_clk = self.cstr_alloc(b"mpll"); self.s_clka = self.cstr_alloc(b"sclka")
        for var, val in (("clk_name", self.s_clk), ("clka_name", self.s_clka)):
            if ours and var in e.symaddr: e.write(e.symaddr[var], P([val]))

    def cstr_alloc(self, b): a = self.e.alloc(len(b) + 1); self.e.write(a, b + b"\0"); return a
    def cstr(self, a):
        if not a or a >= 0xfffff000: return a
        try: d = self.e.read(a, 96)
        except Exception: return ("bad", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def reg(self, r): return self.e.get_reg(r)
    def r(self, v): return (v & M, self.e.get_reg(UC_MIPS_REG_V1))     # trapped callees keep v1
    def arg(self, a):                                                    # stack pointers -> the word they point to
        sp = self.reg(UC_MIPS_REG_SP)
        if sp <= a < sp + 0x400: return ("stk", struct.unpack("<I", self.e.read(a, 4))[0])
        return a
    def stackarg(self, k): return struct.unpack("<I", self.e.read(self.reg(UC_MIPS_REG_SP) + 16 + 4 * k, 4))[0]
    def callback(self, name, fn):
        a = CB + 0x10 * self.ncb; self.ncb += 1
        self.e.stubname[a] = name; self.e.hle[name] = fn; return a
    def fixed_callbacks(self, names):
        """one callback per name, created in the same order on both sides (same addresses)"""
        self.cbaddr = {}
        for n in names:
            self.cbaddr[n] = self.callback(n, (lambda nm: lambda _: self.h_cb(nm))(n))

    # ---- stubs ----
    def h_print(self, _):
        f = self.cstr(self.reg(UC_MIPS_REG_A1)); a2 = self.reg(UC_MIPS_REG_A2)
        a2 = self.cstr(a2) if isinstance(f, bytes) and f.count(b"%") and f.split(b"%")[1][:1] == b"s" else a2
        self.log.append(("print", self.reg(UC_MIPS_REG_A0), f, a2)); return self.r(0)
    def h_printf(self, _): self.log.append(("printf", self.cstr(self.reg(UC_MIPS_REG_A0)))); return self.r(0)
    def h_lock(self, _): self.log.append(("lock", self.reg(UC_MIPS_REG_A0))); return self.r(0)
    def h_unlock(self, _): self.log.append(("unlock", self.reg(UC_MIPS_REG_A0))); return self.r(0)
    def h_get_rate(self, _):
        a = self.reg(UC_MIPS_REG_A0); self.log.append(("get_rate", a)); return self.r(self.case["rate"].get(a, 0))
    def h_set_rate(self, _): self.log.append(("set_rate", self.reg(UC_MIPS_REG_A0), self.reg(UC_MIPS_REG_A1))); return self.r(0)
    def h_enable(self, _): self.log.append(("enable", self.reg(UC_MIPS_REG_A0))); return self.r(0)
    def h_parent_v(self, _):
        # stock ispcore_set_clk_parent(parent, clk): logged as (clk, parent) like clk_set_parent
        self.log.append(("parent", self.cstr(self.reg(UC_MIPS_REG_A1)), self.cstr(self.reg(UC_MIPS_REG_A0)))); return self.r(0)
    def h_get(self, _):
        n = self.cstr(self.reg(UC_MIPS_REG_A0)); h = 0x7300_0000 + 0x100 * (len(self.handles) + 1); self.handles[h] = n
        return self.r(h)
    def h_get2(self, _):
        n = self.cstr(self.reg(UC_MIPS_REG_A1)); h = 0x7300_0000 + 0x100 * (len(self.handles) + 1); self.handles[h] = n
        return self.r(h)
    def h_parent_o(self, _):
        self.log.append(("parent", self.handles.get(self.reg(UC_MIPS_REG_A0)), self.handles.get(self.reg(UC_MIPS_REG_A1))))
        return self.r(0)
    def h_cb(self, name):
        # only the arguments the callee takes (s_stream 2, subdev activate 1, ioctl-style ops 3): the rest is junk
        n = 2 if name == "s_stream" else 1 if name.startswith("act") else 3
        regs = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[:n]
        self.log.append(("cb", name) + tuple(self.arg(self.reg(r)) if k else self.reg(r) for k, r in enumerate(regs)))
        rv = self.case["ret"].get(name, 0)
        return self.r(rv.pop(0) if isinstance(rv, list) else rv)

    def w(self, a, *ws): self.e.write(a, P(list(ws)))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))


# --------------------------------------------------------------------------------------------- vin_s_stream (#1523)
def gen_vin(rnd):
    ch = rnd.choice
    return {"state": ch([3, 4, 4, 3, 0, 1, 2, 5, rnd.randrange(1 << 32)]), "enable": ch([0, 1, 1, 0, 0x55]),
            "sensor": rnd.random() < 0.75, "ops": rnd.random() < 0.97, "video": rnd.random() < 0.85,
            "fn": rnd.random() < 0.85, "ret": {"s_stream": ch([0, 0, 0, -22 & M, -515 & M, 1])}}

def run_vin(S, c):
    e = S.e; e.heap_reset(); S.ncb = 0; S.log = []; S.case = c; S.fixed_callbacks(["s_stream"])
    sd = e.alloc(0x200); sen = e.alloc(0x200); ops = e.alloc(0x40); vid = e.alloc(0x20)
    e.write(sd, b"\0" * 0x200); e.write(sen, b"\0" * 0x200); e.write(ops, b"\0" * 0x40); e.write(vid, b"\0" * 0x20)
    S.w(sd + 0xf4, c["state"]); S.w(sd + 0xe4, sen if c["sensor"] else 0)
    S.w(sen + 0xc4, ops if c["ops"] else 0); S.w(ops + 4, vid if c["video"] else 0)
    S.w(vid, S.cbaddr["s_stream"] if c["fn"] else 0)
    r = e.call("vin_s_stream", sd, c["enable"])
    return (r.stop, r.v0 if r.stop is None else None, tuple(S.log), S.rd(sd + 0xf4)[0], S.rd(sd + 0xe4)[0])

def kind_vin(c, rv):
    if not c["sensor"]: return "nosensor"
    return "noop" if rv[1] == 0xfffffdfd else "call" if any(x[0] == "cb" for x in rv[2]) else "skip"


# ------------------------------------------------------------------------- subdev_sensor_ops_ioctl inputs (#1532 #1547)
def gen_set(rnd):
    ch = rnd.choice; n = ch([0, 1, 2, 3])
    idx = [ch([0, 1, 2, 3, 5]) + 0 for _ in range(n)]
    return {"n": n, "idx": idx, "active": ch([None] + list(range(n)) * 3) if n else None,
            "state": ch([3, 3, 4, 1, 2]), "vin_op": rnd.random() < 0.6,
            "sen_op": [rnd.random() < 0.85 for _ in range(n)],
            "input": ch(idx + idx + [-1 & M, 7, rnd.randrange(1 << 32)]) if n else ch([-1 & M, 0, 1]),
            "sd_null": rnd.random() < 0.03, "arg_null": rnd.random() < 0.03,
            "mbus": [(rnd.randrange(1 << 32), rnd.randrange(1 << 16)) for _ in range(n)],
            "ret": {"vin_op": [ch([0, 0, 0, -22 & M, -515 & M])], "sen_op": [ch([0, 0, 0, -5 & M, -515 & M]) for _ in range(4)]},
            "err_active": rnd.random() < 0.1}

def setup_vin_dev(S, c):
    e = S.e; e.heap_reset(); S.ncb = 0; S.log = []; S.case = c; S.fixed_callbacks(["vin_op", "sen_op"])
    sd = e.alloc(0x200); e.write(sd, b"\0" * 0x200)
    sens = [e.alloc(0x300) for _ in range(c["n"])]
    names = [S.cstr_alloc(b"sensor%d" % k) for k in range(c["n"])]
    head = sd + 0xdc; prev = head; S.w(head, head, head)       # empty list: next = prev = head
    for k, s in enumerate(sens):
        e.write(s, b"\0" * 0x300)
        S.w(s + 0xdc, c["idx"][k]); S.w(s + 0x7c, S.cbaddr["sen_op"] if c["sen_op"][k] else 0)
        S.w(s + 0x140, names[k]); S.w(s + 0x274, c["mbus"][k][0]); S.w(s + 0x278, c["mbus"][k][1] | 0xabcd0000)
        node = s + 0xe4; S.w(node, head, prev); S.w(prev, node); S.w(head + 4, node); prev = node
    S.w(sd + 0xf4, c["state"]); S.w(sd + 0x7c, S.cbaddr["vin_op"] if c["vin_op"] else 0)
    act = sens[c["active"]] if c["active"] is not None else 0
    S.w(sd + 0xe4, act)
    arg = e.alloc(16); S.w(arg, c["input"])
    return sd, sens, arg

def run_set(S, c):
    sd, sens, arg = setup_vin_dev(S, c)
    r = S.e.call("subdev_sensor_ops_ioctl", 0 if c["sd_null"] else sd, 0x2000004, 0 if c["arg_null"] else arg)
    act = S.rd(sd + 0xe4)[0]
    act = ("sensor", sens.index(act)) if act in sens else act - sd if act else 0
    return (r.stop, r.v0 if r.stop is None else None, tuple(S.log), S.rd(arg)[0], act)

def kind_set(c, rv):
    if c["sd_null"] or c["arg_null"]: return "null"
    return "ok" if rv[1] == 0 and any(x[1] == "sen_op" for x in rv[2] if x[0] == "cb") else "v0=%d" % (rv[1] - (1 << 32) if rv[1] and rv[1] >> 31 else rv[1] or 0)

def run_get(S, c):
    sd, sens, arg = setup_vin_dev(S, c)
    if c["err_active"]: S.w(sd + 0xe4, 0xfffff800)
    r = S.e.call("subdev_sensor_ops_ioctl", 0 if c["sd_null"] else sd, 0x2000003, 0 if c["arg_null"] else arg)
    return (r.stop, r.v0 if r.stop is None else None, tuple(S.log), S.rd(arg)[0])

def kind_get(c, rv):
    return "null" if c["sd_null"] or c["arg_null"] else "err" if c["err_active"] else "none" if c["active"] is None else "valid"


# ------------------------------------------------------------------------------------ ispcore_activate_module (#1539)
def gen_act(rnd):
    ch = rnd.choice
    # every fourth case is a full walk: nothing faults or fails before slot 15, so the end of the 16-slot table
    # (core+0x78) is pinned too (a 15-slot walk passed the mixed cases, openimp #539)
    full = ch([0, 0, 0, 1])
    subs = [ch(["null", "err", "sub", "sub", "sub", "noint", "nofn"] + ([] if full else ["noops"])) for _ in range(16)]
    if full: subs[15] = "sub"
    return {"arg": "ok" if full else ch(["ok"] * 12 + ["null", "err"]), "core": "ok" if full else ch(["ok"] * 12 + ["null", "err"]),
            "state": 1 if full else ch([1, 1, 1, 2, 0]), "nclk": ch([0, 1, 2, 2, 3]), "nch": ch([0, 1, 2, 3]),
            "chst": [1 if full else ch([1, 1, 1, 1, 2]) for _ in range(4)], "subs": subs,
            "rate": {}, "rates": [ch([0xffff, 24000000, 0]) for _ in range(4)],
            "isp_clk": ch([100000000, 125000000]), "isp_clka": ch([200000000, 250000000]),
            "ret": {"act%d" % k: ch([0, -515 & M] if full and k < 15 else [0, 0, 0, -515 & M, -22 & M, 1]) for k in range(16)} | {"event": 0}}

def run_act(S, c):
    e = S.e; e.heap_reset(); S.ncb = 0; S.log = []; S.case = c
    S.fixed_callbacks(["event"] + ["act%d" % k for k in range(16)])
    S.s_clk = S.cstr_alloc(b"mpll"); S.s_clka = S.cstr_alloc(b"sclka"); S.handles = {}
    if S.ours:
        for var, val in (("clk_name", S.s_clk), ("clka_name", S.s_clka)): S.w(e.symaddr[var], val)
        S.w(e.symaddr["isp_clk"], c["isp_clk"]); S.w(e.symaddr["isp_clka"], c["isp_clka"])
    sd = e.alloc(0x100); core = e.alloc(0x200); clks = e.alloc(16); chs = e.alloc(196 * 4); tun = e.alloc(0x4100)
    for a, n in ((sd, 0x100), (core, 0x200), (chs, 196 * 4), (tun, 0x4100)): e.write(a, b"\0" * n)
    S.w(sd + 0xd4, {"ok": core, "null": 0, "err": 0xfffff800}[c["core"]])
    S.w(sd + 0xbc, clks); S.w(sd + 0xc0, c["nclk"])
    c["rate"] = {0x7400_0000 + 0x40 * k: c["rates"][k] for k in range(4)}
    S.w(clks, *[0x7400_0000 + 0x40 * k for k in range(4)])
    S.w(core + 0xe8, c["state"]); S.w(core + 0x158, c["nch"]); S.w(core + 0x154, chs); S.w(core + 0x1c0, tun)
    for k in range(4): S.w(chs + 196 * k + 0x74, c["chst"][k])
    S.w(tun + 0x40d0, S.cbaddr["event"])
    subs = []
    for k, t in enumerate(c["subs"]):
        if t == "null": S.w(core + 0x38 + 4 * k, 0); continue
        if t == "err": S.w(core + 0x38 + 4 * k, 0xfffff800 + k); continue
        s = e.alloc(0xd0); ops = e.alloc(0x20); it = e.alloc(8); e.write(s, b"\0" * 0xd0); e.write(ops, b"\0" * 0x20)
        S.w(s + 8, S.cstr_alloc(b"sub%d" % k)); S.w(s + 0xc4, 0 if t == "noops" else ops)
        S.w(ops + 0x10, 0 if t == "noint" else it); S.w(it, 0 if t == "nofn" else S.cbaddr["act%d" % k])
        S.w(core + 0x38 + 4 * k, s); subs.append(s)
        if t == "noops": S.w(core + 0x38 + 4 * k, s)     # ops NULL: both read *(0 + 0x10) -> same fault
    a0 = {"ok": sd, "null": 0, "err": 0xfffff800}[c["arg"]]
    r = e.call("ispcore_activate_module", a0)
    return (r.stop, r.v0 if r.stop is None else None, tuple(S.log), S.rd(core + 0xe8)[0],
            tuple(S.rd(chs + 196 * k + 0x74)[0] for k in range(4)))

def kind_act(c, rv):
    if rv[0]: return "fault"
    if c["arg"] != "ok" or c["core"] != "ok": return "bad-arg"
    if c["state"] != 1: return "state"
    return "v0=%x" % rv[1] if rv[1] else "ok%d" % sum(1 for x in rv[2] if x[0] == "cb" and x[1].startswith("act"))


TESTS = {"vin_s_stream": ("vin_s_stream", gen_vin, run_vin, kind_vin),
         "ioctl_set_input": ("subdev_sensor_ops_set_input", gen_set, run_set, kind_set),
         "ioctl_get_input": ("subdev_sensor_ops_ioctl", gen_set, run_get, kind_get),
         "ispcore_activate_module": ("ispcore_activate_module", gen_act, run_act, kind_act)}

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1539)
    ap.add_argument("--only", default=None)
    a = ap.parse_args()
    V = Side(a.vendor, False); O = Side(a.ours, True); bad_total = 0
    for name, (vfn, gen, run, kind) in TESTS.items():
        if a.only and name != a.only: continue
        if vfn not in V.e.symaddr: sys.exit("vendor: no symbol %s" % vfn)
        VA = V.e.symaddr[vfn]
        size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == vfn][0]
        seen = set(); h = V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
        rnd = random.Random(a.seed); bad = 0; cov = {}
        for n in range(a.n):
            c = gen(rnd)
            import copy
            rv = run(V, copy.deepcopy(c)); ro = run(O, copy.deepcopy(c))
            k = kind(c, rv); cov[k] = cov.get(k, 0) + 1
            if rv[0] is not None and not str(rv[0]).startswith("unmapped"):
                sys.exit("oracle %s: the vendor function stopped in case %d: %s" % (name, n, rv[0]))
            if rv != ro:
                bad += 1
                if bad <= 3:
                    print("%s case %d %s:\n  vendor %s\n  ours   %s" % (name, n, {x: c[x] for x in list(c)[:6]}, str(rv)[:600], str(ro)[:600]))
        V.e.uc.hook_del(h)
        miss = sorted(set(range(VA, VA + size, 4)) - seen)
        print("oracle_t23_vin_1539 %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
            name, a.n, bad, len(seen), size // 4, " ".join("+%x" % (x - VA) for x in miss[:12]) or "-",
            " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
        bad_total += bad
    sys.exit(1 if bad_total else 0)

if __name__ == "__main__":
    main()
