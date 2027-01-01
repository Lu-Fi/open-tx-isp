#!/usr/bin/env python3
"""oracle_t31_tool_wdr_lists.py STOCK_T31_KO OUR_T31_TUNING_O    (openimp #2726, #2727)

Both modules in the emulator, the same bank, kernel calls answered with 0:
  tisp_ccm_param_array_set / _get: 20 words of id 0xa9 written are the ones read back
  tisp_adr_wdr_en on, off, on: the eight ADR map lists after each switch and how often the strength step ran (neutral
  strength 128: never)
"""
import random, struct, sys
from ko_emu import KoEmu
BANK = 0x13890; TOOL = 0x118c4; LISTS = ["adr_mapb%d_list%s" % (i, w) for w in ("", "_wdr") for i in (1, 2, 3, 4)]


def load(path, stock):
    e = KoEmu(path, max_insns=20_000_000)
    for n in e.stubs: e.hle.setdefault(n, lambda _: 0)
    for n in ("system_reg_write", "system_reg_read", "jz_isp_ccm"):      # functions of the modules: no registers here
        e.hle[n] = lambda _: 0
        if n in e.symaddr: e.stubname[e.symaddr[n]] = n
    e.steps = 0

    def step(_): e.steps += 1; return 0
    # the step itself, or its scaling part where the compiler has put the step into the caller
    for n in ("tisp_s_adr_str_internal", "tx_isp_t31_adr_scale_mapb"):
        if n in e.symaddr: e.hle[n] = step; e.stubname[e.symaddr[n]] = n
    r = random.Random(2727); bank = bytearray(struct.pack("<%dI" % (BANK // 4), *(r.randrange(1, 1000) for _ in range(BANK // 4))))
    struct.pack_into("<I", bank, TOOL, 1)
    e.buf = e.alloc(64); e.size = e.alloc(4)
    if stock: e.write(e.symaddr["tparams"] + 0x111c0, bank)     # the active bank of the stock module
    else: e.write(e.symaddr["tparams_active"], struct.pack("<I", e.alloc(BANK, bytes(bank))))
    return e


def call(e, f, *a):
    r = e.call(f, *a)
    if r.stop or r.insns >= e.max_insns: sys.exit("oracle_t31_tool_wdr_lists: %s stops: %s" % (f, r.stop))


def run(e):
    out = []; want = tuple(range(3, 8))
    e.write(e.buf, struct.pack("<5I", *want)); call(e, "tisp_ccm_param_array_set", 0xa9, e.buf, e.size)
    e.write(e.buf, bytes(64)); call(e, "tisp_ccm_param_array_get", 0xa9, e.buf, e.size)
    out.append(("ccm 0xa9", struct.unpack("<6I", e.read(e.buf, 24)))); out.append(("ccm size", struct.unpack("<I", e.read(e.size, 4))))
    for en in (1, 0, 1):
        call(e, "tisp_adr_wdr_en", en)
        out += [("wdr %d %s" % (en, n), struct.unpack("<9I", e.read(e.symaddr[n], 36))) for n in LISTS] + [("wdr %d strength steps" % en, e.steps)]
    return out


a, b = run(load(sys.argv[1], True)), run(load(sys.argv[2], False)); bad = 0
for (n, x), (_, y) in zip(a, b):
    if x != y: bad += 1; print("%s: stock %s ours %s" % (n, x, y))
print("oracle_t31_tool_wdr_lists: %d mismatches in %d values" % (bad, len(a))); sys.exit(1 if bad else 0)
