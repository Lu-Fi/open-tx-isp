#!/usr/bin/env python3
"""oracle_t40_ae_sensor_inform_539.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40] [--show]

T40 tisp_ae_sensor_inform(ch, ctx, ctrls, sensor_ctrl_main BY VALUE, tisp_par_info part BY VALUE): the vendor
tx-isp-t40.ko 0x21504 against ours (t40_ae_sensor_inform_unlocked in OUR_T40_O from tests/t40_recovered_o.sh
--noinline) in Unicorn (openimp #539).  The vendor gets the sensor block as its fourth argument plus 420 stack bytes;
ours reads sensor_ctrl_main in place, so the same random block is put into the argument area and into the object.
Random limit block (ctx word 0), ctrl block, sensor block, tisp_par_info, shift word, WDR flag, flicker block and
AE cache.  tisp_math_exp2 and fix_point_div_32 are answered here with a planned result per argument set and logged
(the vendor asks tisp_math_exp2 twice when it clamps, a repeated identical call counts once); isp_printf is logged
with its rendered text.  Compared: the limit block, the ctrl block, the flicker block (ctx word 316), the three AE cache words
+1280 / +1284 / +1288 of the channel, the rest of the cache block, the printed line, context / sensor block /
tisp_par_info unchanged.  Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.

Differences on purpose:
  - return value: the vendor leaves a scratch register (its callers drop it), ours returns 0 (checked);
  - ours rejects ch > 1 and a channel without an AE cache block (-EINVAL); only ch 0 / 1 run here and
    regtrace_is_kernel_ptr answers 1 (emulator addresses are not kernel addresses);
  - AE cache block: the vendor image takes it from its .rodata pointer table (stride 1300), ours from ae_cache[]
    (stride 1304, factory layout); the three words have the same offsets.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.log = []
        e.hle["isp_printf"] = self.h_print
        if "isp_printf" in e.symaddr: e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
        if ours:
            for name in ("printk", "t40_printk"):
                e.hle[name] = lambda _, name=name: self.h_other(name)
                if name in e.symaddr: e.stubname[e.symaddr[name]] = name
            for name in ("regtrace_is_kernel_ptr", "regtrace_is_kernel_ptr_any"):
                if name in e.symaddr: e.stubname[e.symaddr[name]] = name; e.hle[name] = lambda _: (1, self.g(UC_MIPS_REG_V1))
        for name in ("tisp_math_exp2", "fix_point_div_32"):
            e.stubname[e.symaddr[name]] = name; e.hle[name] = lambda _, name=name: self.h_math(name)
        self.fn = "t40_ae_sensor_inform_unlocked" if ours else "tisp_ae_sensor_inform"
        self.sctl = e.symaddr["sensor_ctrl_main_storage" if ours else "sensor_ctrl_main"]; self.par = e.symaddr["tisp_par_info"]
        self.cache0 = e.symaddr["ae_cache_init"]; self.stride = 1304 if ours else 1300
    def g(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        try: return self.e.read(a, 128).split(b"\0")[0].decode("latin1")
        except Exception: return "<bad address>"
    def h_other(self, name):
        self.log.append((name, self.cstr(self.g(UC_MIPS_REG_A0)))); return (0, self.g(UC_MIPS_REG_V1))
    def h_math(self, name):                   # planned result from the arguments; a repeated identical call is logged once
        a = tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); x = (name,) + a
        if not self.log or self.log[-1] != x: self.log.append(x)
        rv = random.Random(hash(a)).choice([0, 1, 1024, 0x4000, 0x100000, M, a[0] & 0xffff, (a[0] * 2654435761 + a[1]) & M])
        return (rv, self.g(UC_MIPS_REG_V1))
    def h_print(self, _):                     # the rendered line
        reg = [self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]; it = iter(reg[2:])
        s = SPEC.sub(lambda m: "%" if m.group(1) == "%" else str(next(it, "?")), self.cstr(reg[1]))
        self.log.append(("isp_printf", reg[0], s)); return (0x7777, self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []; ch = c["ch"]
        lim = e.alloc(64, c["lim"]); shift = e.alloc(8, c["shift"]); wdr = e.alloc(8, c["wdr"]); afl = e.alloc(24, c["afl"])
        ctx = bytearray(c["ctx"]); ctx[0:4] = u32(lim); ctx[4:8] = u32(shift); ctx[76:80] = u32(wdr); ctx[316:320] = u32(afl)
        ctxa = e.alloc(0x164, ctx); ctrls = e.alloc(164, c["ctrls"])
        e.write(self.par, c["par"]); e.write(self.sctl, c["sctl"]); cache = self.cache0 + ch * self.stride; e.write(self.cache0, bytes(2 * self.stride)); e.write(cache, c["cache"][:1300])
        if self.ours:
            e.write(e.symaddr["ae_cache"], u32(self.cache0, self.cache0 + self.stride))
            r = e.call(self.fn, ch, ctxa, ctrls)
        else:
            w = struct.unpack("<106I", c["sctl"]); p = struct.unpack("<38I", c["par"][ch * 152:ch * 152 + 152])
            r = e.call(self.fn, ch, ctxa, ctrls, w[0], stack_args=w[1:] + p)
        v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        blk = e.read(cache, 1300)
        res = (r.stop, tuple(self.log), e.read(lim, 64), e.read(ctrls, 164), e.read(afl, 24), blk[1280:1292], blk[:1280] + blk[1292:],
               e.read(ctxa, 0x164) == bytes(ctx), e.read(self.par, 480) == c["par"], e.read(self.sctl, 424) == c["sctl"])
        return res, v0


def gen(rnd):
    ch = rnd.choice; rb = rnd.randbytes; r32 = lambda: rnd.randrange(1 << 32)
    gain = lambda: ch([0, 0x10000, 0x48000, 0x80000, rnd.randrange(0x100000), rnd.randrange(0x200000), r32()])
    sctl = bytearray(rb(424)); k = ch([0, 1])
    for off in (52, 108):                     # log2 16.16 gain limits of the two frames, relative to the channel base - 12
        o = k * 108 + off - 12
        if o + 4 <= 424: sctl[o:o + 4] = u32(gain())
    lim = bytearray(rb(64))
    for i in (1, 9): lim[4 * i:4 * i + 4] = u32(ch([0, 1024, 0x4000, 0x100000, M, r32(), r32()]))
    par = bytearray(rb(480))
    if rnd.random() < 0.5:                    # plausible fps words: num << 16 | den
        for o in (44, 48, 52): par[k * 152 + o:k * 152 + o + 4] = u32(ch([25, 30, 15, 120, 1]) << 16 | ch([1, 1, 2, 0]))
    return {"ch": k, "ctx": rb(0x164), "ctrls": rb(164), "sctl": bytes(sctl), "par": bytes(par), "lim": bytes(lim), "afl": rb(24),
            "shift": struct.pack("<H", ch([0, 1, 8, 10, 16, 16, 31, 32, 40, rnd.randrange(1 << 16)])) + rb(6),
            "wdr": bytes([ch([0, 1, 1, 2, rnd.randrange(256)])]) + rb(7), "cache": rb(2608)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--show", action="store_true")
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1)
    VA = V.e.symaddr[V.fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == V.fn][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; names = ("stop", "log", "limit block", "ctrl block", "flicker block", "cache words", "cache rest", "ctx kept", "par kept", "sensor kept")
    for k in range(a.n):
        c = gen(rnd); rv, _ = V.run(c); ro, v0 = O.run(c)
        if a.show and k < 2: print("vendor log:", rv[1])
        if rv != ro or (ro[0] is None and v0 != 0):
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d ch=%d our v0=%s: %s" % (k, c["ch"], v0, ", ".join(n for n, x, y in zip(names, rv, ro) if x != y)))
                if rv[1] != ro[1]: print("  vendor log %s\n  our log    %s" % (rv[1], ro[1]))
                for i in (2, 3, 4, 5):
                    if rv[i] != ro[i]:
                        d = [j for j in range(0, len(rv[i]), 4) if rv[i][j:j + 4] != ro[i][j:j + 4]]
                        print("  %s: words %s vendor %s ours %s" % (names[i], [j // 4 for j in d[:6]], rv[i][d[0]:d[0] + 4].hex(), ro[i][d[0]:d[0] + 4].hex()))
    n = size // 4; cov = len(seen)
    print("tisp_ae_sensor_inform: %d cases, %d mismatches, vendor instructions run %d/%d" % (a.n, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
