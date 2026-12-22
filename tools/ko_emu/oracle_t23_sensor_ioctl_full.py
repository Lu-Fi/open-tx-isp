#!/usr/bin/env python3
"""oracle_t23_sensor_ioctl_full.py VENDOR_T23_KO OUR_T23_O [--show N]

openimp #539: the whole T23 subdev_sensor_ops_ioctl (vendor tx-isp-t23.ko 0x4a78-0x4fd4) against ours
(OUR_T23_O = tx_isp_t23_core.o built with -fno-inline) in Unicorn, three parts:
  dispatch: every command 0x1fffffe..0x2000015 + far ones, devnode closed, arg present / NULL, five sensor-ops layouts,
            handler results 0 / -515 / 7 (enum_input gives -22 for -515: its range is known to our compiler);
  register: devnode open, SBUS type 0/1/2/3, adapter found or not, new_subdev_board NULL / ERR / subdev, sensor =
            subdev or a separate block, ops layouts (ops NULL, core NULL, init NULL, init 0 / 5), client adapter or
            not, empty list or one sensor;
  release:  devnode open, 0..3 listed sensors, the name matches one / none / a prefix, the match is active or not,
            SBUS type 1/2/3, client adapter or not.
Stand-ins (logged with normalised pointers): isp_printf (format + its arguments), private_i2c_get_adapter / put_adapter /
unregister_device, isp_i2c_new_subdev_board (with the 40-byte board info), tx_isp_subdev_deinit, private_mutex_lock /
unlock, enum_input, set_input and the sensor handlers.  Compared: stop reason, call log, v0 and every object's bytes.
States where the stock faults (SBUS type 2 loads 216(NULL), register with NULL ops) are 'vendor-undefined': ours must
end cleanly there (-22).  Exit 1 on any mismatch or a vendor instruction of the function that never ran.
"""
import argparse, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0)
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--show", type=int, default=8)
ap.add_argument("--parts", default="dispatch,register,release", help="subset (an old lift that loops: register only)")
ap.add_argument("--max-insns", type=int, default=200000)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=a.max_insns); O = KoEmu(a.ours, max_insns=a.max_insns); PARTS = a.parts.split(",")
VADDR, VEND = 0x4a78, 0x4fd8
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr["subdev_sensor_ops_ioctl"]}
if V.symaddr.get("subdev_sensor_ops_ioctl") != FN[id(V)]: sys.exit("vendor subdev_sensor_ops_ioctl not at %#x" % VADDR)
LOG = {id(V): [], id(O): []}; OBJ = {id(V): {}, id(O): {}}; RV = {}
def norm(e, w):
    for n, (b, sz) in OBJ[id(e)].items():
        if b <= w < b + sz: return "%s+%x" % (n, w - b)
    return "%x" % w
def cstr(e, p, n=120):
    s = b""
    while len(s) < n:
        c = e.read(p + len(s), 1)
        if c == b"\0": break
        s += c
    return s.decode("latin1")
def regs(e): return [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
def ret_to_ra(e, v):
    e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
def hook(e, name_or_addr, fn, key=None):
    ad = e.symaddr[name_or_addr] if isinstance(name_or_addr, str) else name_or_addr
    def h(uc, addr, sz, ud):
        g = regs(e); LOG[id(e)].append(fn(e, g)); ret_to_ra(e, RV.get(key, 0) if key else 0)
    e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
def printf(e, g):
    f = cstr(e, g[1]); args = [g[2], g[3]] + [struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16 + 4 * i, 4))[0] for i in range(2)]
    out = []
    for k, c in enumerate(re.findall(r"%[-0-9.]*([a-z])", f)):
        out.append(cstr(e, args[k]) if c == "s" else "%d" % struct.unpack("<i", struct.pack("<I", args[k]))[0])
    return "printf(%d,%r,%s)" % (g[0], f, ",".join(out))
HND = {}
for e in (V, O):
    hook(e, "isp_printf", printf)
    hook(e, "subdev_sensor_ops_enum_input", lambda e, g: "enum_input(%s,%s)" % (norm(e, g[0]), norm(e, g[1])), "enum")
    hook(e, "subdev_sensor_ops_set_input", lambda e, g: "set_input(%s,%s)" % (norm(e, g[0]), norm(e, g[1])), "h")
    hook(e, "private_i2c_get_adapter", lambda e, g: "get_adapter(%d)" % g[0], "adap")
    hook(e, "private_i2c_put_adapter", lambda e, g: "put_adapter(%s)" % norm(e, g[0]))
    hook(e, "private_i2c_unregister_device", lambda e, g: "unregister(%s)" % norm(e, g[0]))
    hook(e, "isp_i2c_new_subdev_board", lambda e, g: "new_subdev_board(%s,%s,%d)" % (norm(e, g[0]), e.read(g[1], 40).hex(), g[2]), "board")
    hook(e, "tx_isp_subdev_deinit", lambda e, g: "deinit(%s)" % norm(e, g[0]))
    hook(e, "private_mutex_lock", lambda e, g: "lock(%s)" % norm(e, g[0]))
    hook(e, "private_mutex_unlock", lambda e, g: "unlock(%s)" % norm(e, g[0]))
    code = e.alloc(64, struct.pack("<16I", *([0x03e00008, 0] * 8))); HND[id(e)] = code     # jr ra; nop
    hook(e, code, lambda e, g: "g_register(%s,%s,%d)" % (norm(e, g[0]), norm(e, g[1]), g[2]), "h")
    hook(e, code + 8, lambda e, g: "g_chip_ident(%s,%s,%d)" % (norm(e, g[0]), norm(e, g[1]), g[2]), "h")
    hook(e, code + 16, lambda e, g: "sensor_ioctl(%s,%x,%s)" % (norm(e, g[0]), g[1], norm(e, g[2])), "h")
    hook(e, code + 24, lambda e, g: "core_init(%s,%s)" % (norm(e, g[0]), norm(e, g[1])), "init")
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VEND - VADDR - 1)
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
W32 = lambda e, p, v: e.write(p, struct.pack("<I", v & 0xffffffff))
R32 = lambda e, p: struct.unpack("<I", e.read(p, 4))[0]
def obj(e, name, n, data=None):
    p = e.alloc(n, data if data is not None else bytes(n)); OBJ[id(e)][name] = (p, n); return p
def sensor_ops(e, sd, layout):
    """layout 0: ops NULL, 1: core NULL, 2: init NULL, 3: full (core init / g_chip_ident / g_register, sensor ioctl), 4: tables, NULL handlers"""
    h = HND[id(e)]
    if layout == 0: return
    ops = obj(e, "ops", 0x40); core = obj(e, "core", 0x40); sops = obj(e, "sops", 0x40)
    W32(e, sd + 0xc4, ops); W32(e, ops + 12, sops)
    if layout >= 2: W32(e, ops, core)
    if layout == 3:
        W32(e, core, h + 24); W32(e, core + 0xc, h + 8); W32(e, core + 0x18, h); W32(e, sops + 8, h + 16)
def run(world):
    res = []
    for e in (V, O):
        e.heap_ptr = HEAP0[id(e)]; LOG[id(e)] = []; OBJ[id(e)] = {}
        vin = obj(e, "vin", 0x200); W32(e, vin + 0x78, 0x5a5a0078); W32(e, vin + 0xdc, vin + 0xdc); W32(e, vin + 0xe0, vin + 0xdc)
        cmd, arg = world(e, vin)
        r = e.call(FN[id(e)], vin, cmd, arg)
        if r.stop is None and r.insns >= a.max_insns: r = r._replace(stop="max_insns")   # count limit ends silently
        mem = {n: e.read(b, sz) for n, (b, sz) in OBJ[id(e)].items()}
        res.append((r.stop, list(LOG[id(e)]), r.v0, mem))
    return res
bad = n = undef = 0; part_n = {}
def check(tag, res, vendor_undefined=False):
    global bad, n, undef
    n += 1; part_n[tag.split()[0]] = part_n.get(tag.split()[0], 0) + 1
    if vendor_undefined:
        undef += 1
        ok = res[0][0] is not None and res[1][0] is None and res[1][2] == 0xffffffea
    else:
        ok = res[0][0] is None and res[1][0] is None and res[0] == res[1]
    if not ok:
        bad += 1
        if bad <= a.show:
            diff = [k for k in res[0][3] if res[0][3][k] != res[1][3].get(k)]
            print("%s: stop %s/%s v0 %x/%x\n  V %s\n  O %s%s" % (tag, res[0][0], res[1][0], res[0][2], res[1][2], res[0][1], res[1][1],
                  ("\n  objects differ: %s" % diff) if diff else ""))
# ---- dispatch (devnode closed) ----
CMDS = list(range(0x1fffffe, 0x2000016)) + [0, 0x2000100, 0x3000000, 0xffffffff, 0x805056c1]
for cmd in (CMDS if "dispatch" in PARTS else []):
    for sens in range(5):           # 0 no active sensor, 1 full ops, 2 core NULL, 3 sensor ops NULL, 4 NULL handlers
        for has_arg in (1, 0):
            for ret in (0, -515, 7):
                def world(e, vin, cmd=cmd, sens=sens, has_arg=has_arg):
                    W32(e, vin + 0xf4, 1); arg = obj(e, "arg", 0x80, bytes(range(0x80)))
                    if sens:
                        sd = obj(e, "sd", 0x200); W32(e, vin + 0xe4, sd); W32(e, sd + 0xdc, 0x1234)
                        sensor_ops(e, sd, {1: 3, 2: 1, 3: 3, 4: 4}[sens])
                        if sens == 3: W32(e, OBJ[id(e)]["ops"][0] + 12, 0)
                    return cmd, arg if has_arg else 0
                RV.update(h=ret, enum=-22 if ret == -515 else ret)
                check("dispatch cmd %#x sens %d arg %d ret %d" % (cmd, sens, has_arg, ret), run(world))
RV.update(h=0, enum=0)
# get_input with an ERR active pointer, NULL arg / NULL vin handled above by the dispatch part
def world(e, vin): W32(e, vin + 0xe4, 0xfffffff4); return 0x2000003, obj(e, "arg", 0x10)
if "dispatch" in PARTS: check("dispatch get_input ERR sensor", run(world))
# ---- register ----
for sbus in ((0, 1, 2, 3) if "register" in PARTS else ()):
    for adap in (0, 1):
        for board in (0, 1, 2):                 # NULL, ERR_PTR(-12), subdev
            for sep in (0, 1):                  # sensor = the subdev / a separate block
                for layout in (0, 1, 2, 3):
                    for init in (0, 5):
                        for cladap in (0, 1):
                            for listed in (0, 1):
                                if sbus != 1 and (adap or board or sep or cladap): continue
                                if sbus == 1 and (not adap) and (board or sep or layout or init or cladap or listed): continue
                                if sbus == 1 and board < 2 and (sep or layout or init or cladap or listed): continue
                                if layout != 3 and init: continue
                                def world(e, vin, sbus=sbus, adap=adap, board=board, sep=sep, layout=layout, cladap=cladap, listed=listed):
                                    info = bytearray(0x54); info[:6] = b"sensA\0"; info[0x24:0x28] = struct.pack("<i", sbus)
                                    info[0x28:0x2f] = b"sc2336\0"; info[0x3c:0x40] = struct.pack("<I", 0xbeef0030); info[0x40:0x44] = struct.pack("<i", 3)
                                    info[0x44:0x54] = bytes(range(0x44, 0x54))
                                    arg = obj(e, "info", 0x60, bytes(info))
                                    ad = obj(e, "adap", 0x40); cla = obj(e, "cladap", 0x40)
                                    sd = obj(e, "sd", 0x200); obj(e, "sdname", 16, b"sc2336-sd\0")
                                    W32(e, sd + 8, OBJ[id(e)]["sdname"][0]); W32(e, sd + 0x78, 0x11111111)
                                    sen = obj(e, "sensor", 0x200) if sep else sd
                                    W32(e, sd + 0xd8, sen)
                                    cl = obj(e, "client", 0x40); W32(e, sd + 0xd4, cl); W32(e, cl + 24, cla if cladap else 0)
                                    sensor_ops(e, sd, layout)
                                    if listed:
                                        old = obj(e, "old", 0x200); W32(e, vin + 0xdc, old + 0xe4); W32(e, vin + 0xe0, old + 0xe4)
                                        W32(e, old + 0xe4, vin + 0xdc); W32(e, old + 0xe8, vin + 0xdc)
                                    RV.update(adap=ad if adap else 0, board={0: 0, 1: -12, 2: sd}[board])
                                    return 0x2000000, arg
                                RV["init"] = init
                                undef_v = sbus == 2 or (sbus == 1 and adap and board == 2 and layout == 0)
                                check("register sbus %d adap %d board %d sep %d layout %d init %d cladap %d listed %d" % (
                                      sbus, adap, board, sep, layout, init, cladap, listed), run(world), undef_v)
# register / release with the devnode closed or a NULL arg
for cmd in ((0x2000000, 0x2000001) if "register" in PARTS else ()):
    def world(e, vin, cmd=cmd): W32(e, vin + 0xf4, 1); return cmd, obj(e, "arg", 0x60)
    check("register/release closed %#x" % cmd, run(world))
    def world(e, vin, cmd=cmd): return cmd, 0
    check("register/release NULL arg %#x" % cmd, run(world))
# ---- release ----
NAMES = [b"s0\0", b"s1\0", b"s2x\0"]
for nl in (range(4) if "release" in PARTS else ()):
    for want in (b"s0\0", b"s1\0", b"s2x\0", b"zz\0", b"s\0", b"s0x\0", b"\0"):
        for active in (0, 1, 2):            # none, the match, another one
            for typ in (1, 2, 3):
                for cladap in (0, 1):
                    def world(e, vin, nl=nl, want=want, active=active, typ=typ, cladap=cladap):
                        arg = obj(e, "name", 0x20, want.ljust(0x20, b"\xaa"))
                        cla = obj(e, "cladap", 0x40); nodes = []
                        prev = vin + 0xdc
                        for k in range(nl):
                            s = obj(e, "s%d" % k, 0x200); nodes.append(s)
                            e.write(s + 0xec, NAMES[k]); W32(e, s + 0x110, typ)
                            cl = obj(e, "client%d" % k, 0x40); W32(e, s + 0xd4, cl); W32(e, cl + 24, cla if cladap else 0)
                            W32(e, prev if prev == vin + 0xdc else prev, s + 0xe4); W32(e, s + 0xe8, prev); prev = s + 0xe4
                        W32(e, prev, vin + 0xdc); W32(e, vin + 0xe0, prev)
                        match = [s for k, s in enumerate(nodes) if NAMES[k] == want]
                        if active == 1 and match: W32(e, vin + 0xe4, match[0])
                        if active == 2 and nodes: W32(e, vin + 0xe4, nodes[-1] if not match or match[0] != nodes[-1] else nodes[0])
                        return 0x2000001, arg
                    check("release n %d want %s active %d type %d cladap %d" % (nl, want.rstrip(b"\0").decode(), active, typ, cladap), run(world))
# never run on purpose: the vin == NULL returns of register / release / get_input (the entry already loads 228(vin))
# and release's 'matched node is NULL' return (node address 0xe4)
UNREACHABLE = {0x4ae8, 0x4aec, 0x4b18, 0x4b1c, 0x4b28, 0x4b2c, 0x4f24, 0x4f28}
miss = sorted(x for x in set(range(FN[id(V)], FN[id(V)] + VEND - VADDR, 4)) - SEEN if x - FN[id(V)] + VADDR not in UNREACHABLE)
print("oracle_t23_sensor_ioctl_full: %d cases (%s), %d vendor-undefined, %d mismatches; vendor insns never run (besides %d unreachable): %s" % (
      n, " ".join("%s %d" % kv for kv in part_n.items()), undef, bad, len(UNREACHABLE), " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss) or "-"))
sys.exit(1 if bad or (miss and len(PARTS) == 3) else 0)
