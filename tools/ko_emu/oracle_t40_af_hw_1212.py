#!/usr/bin/env python3
"""oracle_t40_af_hw_1212.py STOCK_T40_KO AF_HW_CLI [--n 2000] [--seed 1] [--freeze]

openimp #1212: the stock T40 AF set-up (tx-isp-t40.ko b311092b: tisp_af_main_init 0x2e0ec, tisp_af_dn_params_refresh
0x2f058, tisp_af_set_attr 0x2f254, tisp_af_set_weight 0x2f2f0, tisp_af_set_hardware_param 0x2d730 and their callees
tisp_af_params_transmit / tisp_af_params_refresh / tisp_af_set_attr_refresh / system_reg_write_af) in Unicorn against
driver/t40/tx_isp_t40_af_hw.h (AF_HW_CLI = tests/t40/af_hw_host built, "cli" mode).  system_reg_write is trapped and
logged (register, value); system_irq_func_set / tisp_event_set_cb return 0; private_vmalloc returns a zeroed block.
Per case: op (i = main init, d = day/night refresh, a = SetAfAttr, w = SetAfWeight, h = hardware write on sensor 1),
the first 16 inter bytes (width/height, flags, parameter set), the 76-byte attribute, the AF bank section (0x54c bytes,
window counts 1..600) and the previous outer block.  Compared: the write log, outer, inter +0..15.  Coverage: every
instruction of the functions above.  --freeze prints the stock hashes of the host test's frozen cases.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("cli")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--freeze", action="store_true")
a = ap.parse_args()

OUTER, INTER, BANK, AFOFF = 0x54c, 5420, 0x18ff4, 0x18674
COVER = ("tisp_af_main_init", "tisp_af_dn_params_refresh", "tisp_af_set_attr", "tisp_af_set_weight", "tisp_af_set_hardware_param",
         "tisp_af_params_transmit", "tisp_af_params_refresh", "tisp_af_set_attr_refresh", "system_reg_write_af")
SKIPFN = ("system_irq_func_set", "tisp_event_set_cb")

e = KoEmu(a.stock, hle={"vmalloc": lambda e: e.alloc(e.get_reg(UC_MIPS_REG_A0), b"\0" * e.get_reg(UC_MIPS_REG_A0))},
          max_insns=400000)
for n in COVER + SKIPFN + ("system_reg_write", "pstMainAfOri", "stMainAfInterOri", "stMainAfOuter", "af_main_attr", "tparamsN",
                           "tparams_day", "tparams_night", "pstSecAfOri", "stSecAfInterOri", "stSecAfOuter", "af_sec_attr"):
    if n not in e.symaddr: sys.exit("%s: no symbol %s" % (a.stock, n))
e.log = []
def trap(fn):
    def h(uc, addr, size, ud):
        v = fn(); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return h
e.uc.hook_add(UC_HOOK_CODE, trap(lambda: (e.log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))), 0)[1]),
              begin=e.addr("system_reg_write"), end=e.addr("system_reg_write"))
for n in SKIPFN:
    e.uc.hook_add(UC_HOOK_CODE, trap(lambda: 0), begin=e.addr(n), end=e.addr(n))
covered = set(); rng = []
for n in COVER:
    sym = e.elf.get_section_by_name(".symtab").get_symbol_by_name(n)[0]
    b = e.addr(n); rng.append((n, b, sym["st_size"]))
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=b, end=b + sym["st_size"] - 1)

banks = [[e.alloc(BANK) for _ in range(3)] for _ in range(2)]   # [sensor][N, day, night]
for nm, k in (("tparamsN", 0), ("tparams_day", 1), ("tparams_night", 2)):
    e.write(e.addr(nm), struct.pack("<II", banks[0][k], banks[1][k]))
outer0 = e.alloc(OUTER)
heap_mark = e.heap_ptr
wbuf = e.alloc(256)
SYM = ((e.addr("pstMainAfOri"), e.addr("stMainAfInterOri"), e.addr("af_main_attr"), e.addr("stMainAfOuter")),
       (e.addr("pstSecAfOri"), e.addr("stSecAfInterOri"), e.addr("af_sec_attr"), e.addr("stSecAfOuter")))


def stock(op, ch, inter, attr, bank, outer):
    e.heap_ptr = heap_mark + 256; e.log = []
    ORI, INT, ATTR, OUT = SYM[1 if ch and op != "h" else 0]
    e.write(INT, inter); e.write(ATTR, attr); e.write(banks[ch if op != "h" else 0][0] + AFOFF, bank)
    out = outer0
    if op == "i":
        r = e.call("tisp_af_main_init", struct.unpack_from("<H", inter, 0)[0], struct.unpack_from("<H", inter, 2)[0])
        out = struct.unpack("<I", e.read(OUT, 4))[0]
    else:
        e.write(OUT, struct.pack("<I", outer0)); e.write(outer0, outer)
        e.call("tisp_af_params_transmit", ORI, outer0, INT)      # the table the earlier init / switch left
        e.log = []
        if op == "d": r = e.call("tisp_af_dn_params_refresh", ch)
        elif op == "a": r = e.call("tisp_af_set_attr", ch, ATTR + 0)  # attr already in place: memcpy onto itself
        elif op == "w":
            e.write(wbuf, bytes(attr[i % 76] for i in range(0xe1))); r = e.call("tisp_af_set_weight", ch, wbuf)
        else: r = e.call("tisp_af_set_hardware_param", ORI, ch)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped)
    return (list(e.log), e.read(out, OUTER), e.read(INT, 16))


def ours(lines):
    p = subprocess.run([a.cli, "cli"], input="\n".join(lines) + "\n", capture_output=True, text=True)
    o = p.stdout.split("\n"); res = []
    for k in range(0, len(o) - 2, 3):
        w = [tuple(int(x, 16) for x in t.split("=")) for t in o[k].split()[1:]]
        res.append((w, bytes.fromhex(o[k + 1][2:]), bytes.fromhex(o[k + 2][2:])))
    return res


def line(op, ch, inter, attr, bank, outer):
    return "%s %d %s %s %s %s" % (op, ch, inter.hex(), attr.hex(), bank.hex(), outer.hex())


def fnv(h, v):
    for i in range(4):
        h ^= (v >> (8 * i)) & 0xff; h = (h * 16777619) & 0xffffffff
    return h


if a.freeze:   # the host test's deterministic cases (same xorshift), stock hashes
    def xs_gen(s):
        while True:
            s ^= (s << 13) & 0xffffffff; s ^= s >> 17; s ^= (s << 5) & 0xffffffff; yield s
    out = []
    for i in range(10):
        op, ch, seed = "idawh"[i % 5], i // 5, 0x1212 + 977 * i
        g = xs_gen(seed); R = lambda: next(g)
        inter = bytearray(R() & 255 for _ in range(16)); inter[0:4] = b"\x80\x07\x38\x04"; inter[4] = inter[7] = 0
        inter[5] = R() & 1; inter[0xe] = R() & 1
        attr = bytes(R() & 255 for _ in range(76)); bank = bytearray(R() & 255 for _ in range(OUTER))
        bank[0:8] = bytes([3, 0, 15, 0, 1, 0, 15, 0])
        if ch == 1 and op != "h":   # stock sensor-1 tables are not set up here: sensor 1 only for the hardware write
            ch = 0
        rs = stock(op, ch, bytes(inter), attr, bytes(bank), b"\0" * OUTER)
        if rs[0] == "STOP": sys.exit("freeze: stock stopped %s" % (rs,))
        h = 2166136261
        for rg, v in rs[0]: h = fnv(fnv(h, rg), v)
        for x in rs[1]: h = fnv(h, x)
        for x in rs[2]: h = fnv(h, x)
        h = fnv(h, len(rs[0]))
        out.append("\t{ '%s', %d, %du, 0x%08xu }," % (op, ch, seed, h))
    print("\n".join(out)); sys.exit(0)

rnd = random.Random(a.seed)
R8 = lambda: rnd.getrandbits(8)
cases = []
for k in range(a.n):
    op = rnd.choice("iddddaawwh")
    ch = 1 if op != "i" and rnd.random() < 0.3 else 0
    inter = bytearray(R8() for _ in range(16))
    struct.pack_into("<HH", inter, 0, rnd.choice([1920, 2560, 3840, 640, rnd.getrandbits(16)]), rnd.choice([1080, 1440, 2160, 360, rnd.getrandbits(16)]))
    for i in (4, 5, 6, 7, 0xe): inter[i] = rnd.choice([0, 0, 1, R8()])
    attr = bytes(R8() for _ in range(76))
    bank = bytearray(R8() for _ in range(OUTER))
    for off in (2, 6):   # counts 1..600 (0 = stock divide by zero, > ~650 = stock writes past outer: not compared)
        struct.pack_into("<H", bank, off, rnd.choice([15, 15, 1, 2, 7, rnd.randint(1, 600)]))
    for off in (0, 4): struct.pack_into("<H", bank, off, rnd.choice([0, 1, 3, rnd.getrandbits(16)]))
    outer = bytes(R8() for _ in range(OUTER))
    cases.append((op, ch, bytes(inter), attr, bytes(bank), outer))

mine = ours([line(*c) for c in cases])
if len(mine) != len(cases): sys.exit("cli returned %d of %d cases" % (len(mine), len(cases)))
bad = 0
for k, c in enumerate(cases):
    rs = stock(*c)
    if rs != mine[k]:
        bad += 1
        if bad <= 5:
            if rs[0] == "STOP": print("case %d %s: stock stopped %s" % (k, c[0], rs)); continue
            d = []
            if rs[0] != mine[k][0]:
                i = next((i for i in range(min(len(rs[0]), len(mine[k][0]))) if rs[0][i] != mine[k][0][i]), None)
                d.append("writes %d/%d first diff %s: %s / %s" % (len(rs[0]), len(mine[k][0]), i,
                         rs[0][i] if i is not None else "-", mine[k][0][i] if i is not None else "-"))
            for nm, j in (("outer", 1), ("inter", 2)):
                if rs[j] != mine[k][j]:
                    d.append(nm + " " + ",".join("%#x:%02x/%02x" % (o, rs[j][o], mine[k][j][o]) for o in range(len(rs[j])) if rs[j][o] != mine[k][j][o])[:160])
            print("MISMATCH case %d op %s ch %d: %s" % (k, c[0], c[1], "; ".join(d)))
miss = []
for n, b, sz in rng:
    m = [ad for ad in range(b, b + sz, 4) if ad not in covered]
    if m: miss.append("%s %d" % (n, len(m)))
print("oracle_t40_af_hw_1212: %d cases, %d mismatches, stock coverage %s" % (a.n, bad, "full" if not miss else "missing " + ", ".join(miss)))
sys.exit(1 if bad or miss else 0)
