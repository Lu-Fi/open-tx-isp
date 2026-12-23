#!/usr/bin/env python3
"""oracle_t21_sensor_ioctl.py VENDOR_T21_KO OUR_T21_O [--base OLD_T21_O] [--n 1500] [--seed 539] [--show K]

openimp #539: subdev_sensor_ops_ioctl of the T21 VIN (vendor tx-isp-t21.ko 0x30d0) against our object
(OUR_T21_O = tx_isp_t21_recovered.o built with the check-soc flags) in Unicorn, on the same random state:
the 17 VIN events 0x2000000..0x2000010 and commands outside that range, with and without an active sensor,
sensor ops / core ops / handlers present or missing, the handler return values (0, -515, errors), the
register path (i2c adapter / subdevice / chip ident results, bus types) and the release path (sensor list
with 0..3 entries, found / not found / active, bus types).
Every callee (isp_printf, mutex, i2c helpers, isp_i2c_new_subdev_board, tx_isp_subdev_deinit, enum / set
input, the sensor's handlers) is a Python stub that logs its arguments and returns the value of the case.
Compared: stop reason, v0, the call log and the bytes of the VIN object, the argument record and all
sensor entries after the call.  Our own additions are not part of the vendor comparison: the stale-sensor
reaping and the exposure re-arm (logged apart), and the classes in OWN (documented fixes of stock faults).
--base OLD_T21_O compares a second object of ours on EVERY case, own callees included (refactor proof).
Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1

M = 0xffffffff
CB = 0x71000000
FN = "subdev_sensor_ops_ioctl"
EV = 0x2000000
ENT = 0x140                # sensor entry: the 0x50-byte register record is copied to +0xec
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])
# classes where our code leaves the stock behaviour on purpose (comments in the driver source)
OWN = {"register_spi": "SBUS type 2: stock copies the record to a wild address; ours -EINVAL",
       "event_noops": "active sensor without an ops table: stock reads NULL + 0xc; ours returns 0",
       "register_noident": "subdevice without ops / core ops / g_chip_ident: stock calls through NULL; ours -22 and cleanup",
       "xreg_nohandler": "S/G_REGISTER without ops / core ops / handler: stock 0 (or a NULL read); ours -ENODEV / -ENOIOCTLCMD",
       "xreg_enoioctl": "S/G_REGISTER handler returns -515: stock 0; ours hands -515 on (same meaning as no handler)",
       "release_notfound": "stock unlinks the list head as a sensor; ours returns 0"}


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000)
        self.log = []; self.own = []; self.case = None; self.ncb = 0
        e.uc.mem_map(CB, 0x1000)
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: None, None, CB, CB + 0xfff)
        g = lambda n: (lambda _: self.h_gen(n))
        trap = {"isp_printf": self.h_print, "private_mutex_lock": g("lock"), "private_mutex_unlock": g("unlock"),
                "private_i2c_get_adapter": g("get_adapter"), "private_i2c_put_adapter": g("put_adapter"),
                "private_i2c_unregister_device": g("unregister"), "isp_i2c_new_subdev_board": self.h_board,
                "tx_isp_subdev_deinit": g("deinit"), "subdev_sensor_ops_enum_input": g("enum_input"),
                "subdev_sensor_ops_set_input": g("set_input"),
                # our private_* wrappers are inlined: the kernel functions behind them
                "mutex_lock": g("lock"), "mutex_unlock": g("unlock"), "i2c_get_adapter": g("get_adapter"),
                "i2c_put_adapter": g("put_adapter"), "i2c_unregister_device": g("unregister"),
                "t21_vin_reap_stale_sensors": lambda _: self.h_own("reap"),
                "t21_sensor_exposure_invalidate": lambda _: self.h_own("rearm")}
        for n, f in trap.items():
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.pc0 = e.symaddr[FN]; self.seen = set()
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, a, s, u: self.seen.add(a), None, self.pc0, self.pc0 + 0x5cc - 1)

    NARG = {"lock": 1, "unlock": 1, "get_adapter": 1, "put_adapter": 1, "unregister": 1, "deinit": 1,
            "enum_input": 2, "set_input": 2, "chip_ident": 2, "ioctl": 3, "g_register": 2, "s_register": 2}

    def r(self, v): return (v & M, self.e.get_reg(UC_MIPS_REG_V1))      # trapped callees keep v1
    def reg(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        try: d = self.e.read(a, 64)
        except Exception: return ("bad", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_gen(self, name):
        regs = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)[:self.NARG[name]]
        self.log.append((name,) + tuple(self.reg(x) for x in regs))
        rv = self.case["ret"].get(name, 0)
        return self.r(rv)
    def h_own(self, name): self.own.append(name); return self.r(0)
    def h_board(self, _):
        self.log.append(("board", self.reg(UC_MIPS_REG_A0), self.e.read(self.reg(UC_MIPS_REG_A1), 0x28), self.reg(UC_MIPS_REG_A2)))
        return self.r(self.case["ret"]["board"])
    def h_print(self, _):
        f = self.cstr(self.reg(UC_MIPS_REG_A1)); n = f.count(b"%") if isinstance(f, bytes) else 0
        ent = ["print", self.reg(UC_MIPS_REG_A0), f]
        if ent[1] == 0: return self.r(0)        # level 0: our isp_printf macro drops it at compile time

        if n:
            a2 = self.reg(UC_MIPS_REG_A2)
            ent.append(self.cstr(a2) if f.split(b"%")[1][:1] == b"s" else a2)
        if n > 1: ent.append(self.reg(UC_MIPS_REG_A3))
        self.log.append(tuple(ent)); return self.r(0)
    def callback(self, name):
        a = CB + 0x10 * self.ncb; self.ncb += 1
        self.e.stubname[a] = name; self.e.hle[name] = lambda _: self.h_gen(name); return a
    def w(self, a, *ws): self.e.write(a, P(list(ws)))


def gen(rnd):
    ch = rnd.choice; rv = lambda: ch([0, 0, 0, -515 & M, -22 & M, 1, rnd.randrange(1 << 32)])
    cmd = ch([EV + k for k in range(0x11)] * 6 + [EV - 1, EV + 0x11, 0, 0x805056c1, rnd.randrange(1 << 32), EV + 0x100])
    c = {"cmd": cmd, "arg": rnd.random() < 0.93, "state": ch([1, 2, 2, 3, 3, 4]),
         "active": ch(["none", "sensor", "sensor", "sensor"]),
         "ops": rnd.random() < 0.9, "sops": rnd.random() < 0.9, "ioctl": rnd.random() < 0.9,
         "core": rnd.random() < 0.9, "g_reg": rnd.random() < 0.85, "s_reg": rnd.random() < 0.85,
         # enum_input only ever returns 0 or -22 (GCC drops the -515 test for it in our object)
         "ret": {"ioctl": rv(), "g_register": rv(), "s_register": rv(), "enum_input": ch([0, 0, -22 & M]), "set_input": rv(),
                 "chip_ident": ch([0, 0, 1, -22 & M])},
         "argw": [rnd.randrange(1 << 32) for _ in range(24)]}
    if cmd == EV + 3: c["active"] = ch(["none", "sensor", "sensor", "errptr"])
    # register record
    c["bus"] = ch([1, 1, 1, 1, 2, 3, 0]); c["adapter"] = rnd.random() < 0.85
    c["board"] = ch(["ok", "ok", "ok", "null", "errptr"]); c["sub_ops"] = rnd.random() < 0.85
    c["sub_core"] = rnd.random() < 0.85; c["sub_ident"] = rnd.random() < 0.85; c["cl_adap"] = rnd.random() < 0.8
    c["name"] = bytes(rnd.choice(b"abcxyz019") for _ in range(rnd.randrange(1, 12)))
    # release: sensor list
    n = rnd.randrange(0, 4); names = [bytes(rnd.choice(b"abc") for _ in range(rnd.randrange(1, 4))) for _ in range(n)]
    c["list"] = [(nm, ch([1, 1, 2, 3])) for nm in names]
    c["pick"] = rnd.randrange(n) if n and rnd.random() < 0.75 else None       # arg names this entry
    c["act_pick"] = rnd.random() < 0.25                                       # ... and it is the active sensor
    return c


def run(S, c):
    e = S.e; e.heap_reset(); S.ncb = 0; S.log = []; S.own = []; S.case = c
    cb = {n: S.callback(n) for n in ("ioctl", "g_register", "s_register", "chip_ident")}
    vin = e.alloc(0x100); arg = e.alloc(0x60); sen = e.alloc(ENT); ops = e.alloc(0x20); core = e.alloc(0x20)
    sops = e.alloc(0x10); sub = e.alloc(ENT); host = e.alloc(ENT); subops = e.alloc(0x20); subcore = e.alloc(0x20)
    client = e.alloc(0x80); adap = e.alloc(0x40); adap2 = e.alloc(0x40); sname = e.alloc(16)
    ents = [e.alloc(ENT) for _ in c["list"]]; clients = [e.alloc(0x80) for _ in c["list"]]
    blocks = [(vin, 0x100), (arg, 0x60), (sen, ENT), (sub, ENT), (host, ENT)] + [(a, ENT) for a in ents]
    for a, n in blocks + [(ops, 0x20), (core, 0x20), (sops, 0x10), (subops, 0x20), (subcore, 0x20), (adap, 0x40), (adap2, 0x40)]:
        e.write(a, b"\0" * n)
    e.write(sname, b"subdev-name\0")
    cmd = c["cmd"]; rel = cmd == EV + 1; regi = cmd == EV
    # active sensor and its ops
    S.w(sen + 0xc4, ops if c["ops"] else 0); S.w(sen + 0xdc, 5)
    S.w(ops, core if c["core"] else 0); S.w(ops + 0xc, sops if c["sops"] else 0)
    S.w(core + 0xc, cb["g_register"] if c["g_reg"] else 0); S.w(core + 0x10, cb["s_register"] if c["s_reg"] else 0)
    S.w(sops + 8, cb["ioctl"] if c["ioctl"] else 0)
    active = {"none": 0, "sensor": sen, "errptr": 0xfffffff4}[c["active"]]
    # sensor list
    head = vin + 0xdc; links = [a + 0xe4 for a in ents]; ring = [head] + links
    for k, a in enumerate(ring):
        S.w(a, ring[(k + 1) % len(ring)], ring[(k - 1) % len(ring)])
    for a, cl, (nm, bus) in zip(ents, clients, c["list"]):
        e.write(a + 0xec, nm + b"\0"); S.w(a + 0x10c, bus); S.w(a + 0xd4, cl)
        e.write(cl, P([adap2 if c["cl_adap"] else 0] * 0x20))
    if rel and c["pick"] is not None and c["act_pick"]: active = ents[c["pick"]]
    S.w(vin + 0x78, 0x12340000); S.w(vin + 0xd8, 0x56780000); S.w(vin + 0xe4, active); S.w(vin + 0xf4, c["state"])
    # argument record
    e.write(arg, P(c["argw"]))
    if rel:
        nm = c["list"][c["pick"]][0] if c["pick"] is not None else b"zz" + c["name"]
        e.write(arg, nm + b"\0")
    if regi:
        e.write(arg, c["name"] + b"\0"); S.w(arg + 0x20, c["bus"]); e.write(arg + 0x24, b"chip-" + c["name"][:8] + b"\0")
    # register path objects
    S.w(sub + 8, sname); S.w(sub + 0xc4, subops if c["sub_ops"] else 0); S.w(sub + 0xd4, client); S.w(sub + 0xd8, host)
    S.w(subops, subcore if c["sub_core"] else 0); S.w(subcore, cb["chip_ident"] if c["sub_ident"] else 0)
    e.write(client, P([adap2 if c["cl_adap"] else 0] * 0x20))
    c["ret"]["get_adapter"] = adap if c["adapter"] else 0
    c["ret"]["board"] = {"ok": sub, "null": 0, "errptr": 0xfffffff4}[c["board"]]
    r = e.call(FN, vin, cmd, arg if c["arg"] else 0)
    mem = tuple(e.read(a, n) for a, n in blocks)
    return (r.stop, r.v0 if r.stop is None else None, tuple(S.log), mem), tuple(S.own)


def kind(c, rv):
    k = c["cmd"] - EV; log = rv[2]; names = [x[0] for x in log]
    if not 0 <= k <= 0x10:
        if c["active"] == "sensor" and not c["ops"]: return "event_noops"
        return "outside_fwd" if "ioctl" in names else "outside_none"
    if k == 0:
        if not c["arg"]: return "register_noarg"
        if c["state"] == 1: return "register_closed"
        if c["bus"] == 2: return "register_spi"
        if c["bus"] != 1: return "register_badbus"
        if "board" not in names: return "register_noadapter"
        if c["board"] != "ok": return "register_noboard"
        if not (c["sub_ops"] and c["sub_core"] and c["sub_ident"]): return "register_noident"
        return "register_ok" if rv[1] == 0 else "register_identfail"
    if k == 1:
        if not c["arg"]: return "release_noarg"
        if c["state"] == 1: return "release_closed"
        if c["pick"] is None: return "release_notfound"
        if c["act_pick"]: return "release_active"
        return "release_i2c" if "unregister" in names else "release_other"
    if k == 2: return "enum_input"
    if k == 3: return "get_input" if c["arg"] else "get_input_noarg"
    if k == 4: return "set_input"
    if k in (0xf, 0x10):
        p = "sreg" if k == 0xf else "greg"; h = "s_register" if k == 0xf else "g_register"
        if c["active"] != "sensor": return p + "_noactive"
        if h not in names: return "xreg_nohandler"
        return "xreg_enoioctl" if c["ret"][h] == -515 & M else p + "_call"
    if c["active"] == "sensor" and not c["ops"]: return "event_noops"
    return "event_fwd" if "ioctl" in names else "event_none"


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--base")
    ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=539)
    ap.add_argument("--show", type=int, default=3)
    a = ap.parse_args()
    V = Side(a.vendor); O = Side(a.ours); B = Side(a.base) if a.base else None
    rnd = random.Random(a.seed); bad = badb = 0; kinds = {}; own = {}; shown = 0
    for i in range(a.n):
        c = gen(rnd)
        cv, co, cb_ = (dict(c, ret=dict(c["ret"])) for _ in range(3))
        ro, oo = run(O, co); k = kind(c, ro); kinds[k] = kinds.get(k, 0) + 1
        if B:
            rb, ob = run(B, cb_)
            if (rb, ob) != (ro, oo):
                badb += 1
                if shown < a.show: shown += 1; print("BASE MISMATCH case %d %s\n  base %r %r\n  ours %r %r" % (i, k, rb[:3], ob, ro[:3], oo))
        rv, _ = run(V, cv)
        if k in OWN: own[k] = own.get(k, 0) + 1; continue      # the vendor ran for the coverage count only
        # failed chip ident: stock still calls tx_isp_subdev_deinit on the subdevice that the i2c remove() just
        # freed (use after free); ours stops after the unregister.  Everything before that call is compared.
        if k == "register_identfail" and rv[2][-1:] == (("deinit", cv["ret"]["board"]),):
            rv = rv[:2] + (rv[2][:-1],) + rv[3:]
        if rv != ro:
            bad += 1
            if shown < a.show:
                shown += 1; print("MISMATCH case %d %s cmd %#x" % (i, k, c["cmd"]))
                print("  vendor stop=%r v0=%r log=%r\n  ours   stop=%r v0=%r log=%r" % (rv[0], rv[1], rv[2], ro[0], ro[1], ro[2]))
                for j, (x, y) in enumerate(zip(rv[3], ro[3])):
                    if x != y: print("  block %d differs at %s" % (j, [hex(q) for q in range(len(x)) if x[q] != y[q]][:12]))
    seen = len(V.seen); tot = 0x5cc // 4
    print("oracle_t21_sensor_ioctl: %d mismatches in %d cases; vendor instructions executed %d/%d; own (not compared with the vendor): %s"
          % (bad, a.n, seen, tot, " ".join("%s:%d" % kv for kv in sorted(own.items())) or "-"))
    print("  classes: " + " ".join("%s:%d" % kv for kv in sorted(kinds.items())))
    if B: print("oracle_t21_sensor_ioctl: base object: %d mismatches in %d cases (all classes, own callees included)" % (badb, a.n))
    if seen < tot:
        miss = sorted(x - V.pc0 for x in range(V.pc0, V.pc0 + 0x5cc, 4) if x not in V.seen)
        print("  vendor offsets never run: " + " ".join("%#x" % x for x in miss[:40]))
    sys.exit(1 if bad or badb else 0)


if __name__ == "__main__":
    main()
