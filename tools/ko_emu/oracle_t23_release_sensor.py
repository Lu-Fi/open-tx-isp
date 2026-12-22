#!/usr/bin/env python3
"""oracle_t23_release_sensor.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 539]

openimp #539: subdev_sensor_ops_ioctl command 0x2000001 (stock subdev_sensor_ops_release_sensor, inlined in
tx-isp-t23.ko 0x4ea8-0x4fb4) of the vendor module against ours (OUR_T23_O = tx_isp_t23_core.o, Kbuild flags) in
Unicorn on the same random VIN state: a circular sensor list (head VIN+0xdc, entry link sensor+0xe4, name
sensor+0xec), the active sensor (VIN+0xe4), the devnode flag (VIN+0xf4), the SBUS type (sensor+0x110) and the I2C
client (sensor+0xd4, adapter client+0x18).  Trapped and logged on both sides: private_mutex_lock / _unlock,
private_i2c_put_adapter, private_i2c_unregister_device, isp_printf (format string), strcmp (ours; stock inlines
it).  Compared: v0, the call log and every byte of the VIN block and the sensor blocks after the call.
"""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--ioctl", action="store_true", help="the other commands: 0x2000003, 0x2000005..0x2000012, default dispatch")
a = ap.parse_args()
NAMES = [b"sc2336", b"gc2053", b"sc2335", b"sc233", b"", b"sc2336x"]
VIN_SZ, SEN_SZ = 0x200, 0x140


def cstr(e, p):
    s = b""
    while True:
        c = e.read(p + len(s), 1)
        if c == b"\0" or len(s) > 64: return s
        s += c


def mk(path):
    log = []
    def rec(name, v0=0, arg=None):
        def f(e):
            x = e.get_reg(UC_MIPS_REG_A0)
            log.append((name, arg(e) if arg else x)); return v0
        return f
    hle = {"private_mutex_lock": rec("lock"), "private_mutex_unlock": rec("unlock"),
           "private_i2c_put_adapter": rec("put_adapter"), "private_i2c_unregister_device": rec("unregister"),
           "isp_printf": rec("printf", 0, lambda e: cstr(e, e.get_reg(UC_MIPS_REG_A1))),
           "printk": rec("printk", 0, lambda e: cstr(e, e.get_reg(UC_MIPS_REG_A0))),
           "strcmp": lambda e: (lambda x, y: (x > y) - (x < y))(cstr(e, e.get_reg(UC_MIPS_REG_A0)), cstr(e, e.get_reg(UC_MIPS_REG_A1))) & 0xffffffff}
    for k, x in (("mutex_lock", "lock"), ("mutex_unlock", "unlock"), ("i2c_put_adapter", "put_adapter"),
                 ("i2c_unregister_device", "unregister")):
        hle[k] = rec(x)
    e = KoEmu(path, max_insns=200_000); e.log = log
    for name, f in hle.items():    # trapped whether imported or defined in the module (both kos define private_*)
        if name in e.symaddr:
            def h(uc, ad, sz, ud, f=f, e=e):
                e.set_reg(UC_MIPS_REG_V0, f(e)); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, None, e.symaddr[name], e.symaddr[name])
        else:
            e.hle[name] = f
    return e


V, O = mk(a.vendor), mk(a.ours)
CB = 0x60f00000                       # callback code addresses (heap, executable), trapped on both sides
RVS = (0, 1, -1, -22, -515, 7)
for e in (V, O):
    for k in range(4):
        def cb(uc, ad, sz, ud, e=e, k=k):
            g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]
            e.log.append(("cb%d" % k, tuple(g))); e.set_reg(UC_MIPS_REG_V0, RVS[e.cbret[k]] & 0xffffffff)
            e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, cb, None, CB + 0x10 * k, CB + 0x10 * k)
if a.ioctl:
    rng = random.Random(a.seed); bad = 0; paths = {}
    CMDS = [0x2000003, 0x2000011, 0x2000012] + list(range(0x2000005, 0x2000011)) + [0x2000013, 0x1fffffff, 0x3000000, 0x80000000]
    for case in range(a.n):
        cmd = rng.choice(CMDS); act = rng.random() < 0.85; nullarg = rng.random() < 0.1
        idx = rng.choice((0, 1, 5, 0xffffffff)); cbret = [rng.randrange(len(RVS)) for _ in range(4)]
        nul = [rng.random() < 0.2 for _ in range(4)]
        res = []
        for e in (V, O):
            e.heap_reset(); del e.log[:]; e.cbret = cbret
            vin = e.alloc(VIN_SZ, bytes(VIN_SZ)); sen = e.alloc(SEN_SZ, bytes(SEN_SZ))
            ops = e.alloc(0x40, bytes(0x40)); core = e.alloc(0x40, bytes(0x40)); sops = e.alloc(0x40, bytes(0x40))
            out = e.alloc(0x40, bytes(range(0x40)))
            e.write(vin + 0xe4, (sen if act else 0).to_bytes(4, "little"))
            e.write(sen + 0xc4, ops.to_bytes(4, "little")); e.write(sen + 0xdc, idx.to_bytes(4, "little"))
            e.write(ops + 0x0, (0 if nul[0] else core).to_bytes(4, "little")); e.write(ops + 0xc, (0 if nul[1] else sops).to_bytes(4, "little"))
            e.write(core + 0x18, (0 if nul[2] else CB).to_bytes(4, "little")); e.write(core + 0xc, (0 if nul[2] else CB + 0x10).to_bytes(4, "little"))
            e.write(sops + 0x8, (0 if nul[3] else CB + 0x20).to_bytes(4, "little"))
            r = e.call("subdev_sensor_ops_ioctl", vin, cmd, 0 if nullarg else out)
            mem = e.read(vin, VIN_SZ) + e.read(sen, SEN_SZ) + e.read(out, 0x40)
            res.append((r.v0, list(e.log), mem, r.stop))
        (v0a, la, ma, sa), (v0b, lb, mb, sb) = res
        key = "%#x:%s" % (cmd if cmd < 0x2000013 else 0, la[-1][0] if la else "-"); paths[key] = paths.get(key, 0) + 1
        if sa or sb or (v0a, la, ma) != (v0b, lb, mb):
            bad += 1
            if bad <= 5:
                print("case %d cmd=%#x act=%s nul=%s: vendor v0=%#x %s stop=%s / ours v0=%#x %s stop=%s mem %s" % (case, cmd, act, nul, v0a, la, sa, v0b, lb, sb, "same" if ma == mb else "DIFF"))
    print("oracle_t23_release_sensor --ioctl: %d cases, %d mismatches; %d paths" % (a.n, bad, len(paths)))
    sys.exit(1 if bad else 0)
rng = random.Random(a.seed); bad = 0; paths = {}
for case in range(a.n):
    n = rng.randrange(0, 5)
    names = [rng.choice(NAMES) for _ in range(n)]
    target = rng.choice(NAMES + names)
    act = rng.randrange(-1, n + 1)            # -1: random word, n: none
    devnode = rng.choice((0, 0, 0, 1))
    types = [rng.choice((1, 1, 2, 3, 0)) for _ in range(n)]
    adap = [rng.choice((0, 0x80a00000 + 0x40 * k)) for k in range(n)]
    res = []
    for e in (V, O):
        e.heap_reset(); del e.log[:]
        vin = e.alloc(VIN_SZ, bytes(VIN_SZ)); sens = [e.alloc(SEN_SZ, bytes(SEN_SZ)) for _ in range(n)]
        cli = [e.alloc(0x40, bytes(0x40)) for _ in range(n)]
        arg = e.alloc(16, target + b"\0")
        nodes = [vin + 0xdc] + [s + 0xe4 for s in sens]
        for k, nd in enumerate(nodes):     # circular doubly linked list
            e.write(nd, (nodes[(k + 1) % len(nodes)]).to_bytes(4, "little"))
            e.write(nd + 4, (nodes[k - 1]).to_bytes(4, "little"))
        for k, s in enumerate(sens):
            e.write(s + 0xec, names[k] + b"\0"); e.write(s + 0x110, types[k].to_bytes(4, "little"))
            e.write(s + 0xd4, cli[k].to_bytes(4, "little")); e.write(cli[k] + 0x18, adap[k].to_bytes(4, "little"))
        av = 0x12345678 if act < 0 else (sens[act] if act < n else 0)
        e.write(vin + 0xe4, av.to_bytes(4, "little")); e.write(vin + 0xf4, devnode.to_bytes(4, "little"))
        r = e.call("subdev_sensor_ops_ioctl", vin, 0x2000001, arg)
        mem = e.read(vin, VIN_SZ) + b"".join(e.read(s, SEN_SZ) for s in sens) + b"".join(e.read(c, 0x40) for c in cli)
        res.append((r.v0, list(e.log), mem, r.stop))
    (v0a, la, ma, sa), (v0b, lb, mb, sb) = res
    key = "%s/%s" % (v0a, la[-1][0] if la else "-"); paths[key] = paths.get(key, 0) + 1
    if sa or (v0a, la, ma) != (v0b, lb, mb) or sb:
        bad += 1
        if bad <= 5:
            print("case %d n=%d names=%s target=%s act=%d types=%s: vendor v0=%#x %s stop=%s / ours v0=%#x %s stop=%s mem %s"
                  % (case, n, names, target, act, types, v0a, la, sa, v0b, lb, sb, "same" if ma == mb else "DIFF"))
print("oracle_t23_release_sensor: %d cases, %d mismatches; vendor paths %s" % (a.n, bad, dict(sorted(paths.items()))))
sys.exit(1 if bad else 0)
