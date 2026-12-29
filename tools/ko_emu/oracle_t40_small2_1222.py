#!/usr/bin/env python3
"""oracle_t40_small2_1222.py VENDOR_T40_KO OUR_T40_O [--n 600] [--seed 40] [--only NAME]

Five small T40 functions, the vendor tx-isp-t40.ko against ours (OUR_T40_O from tests/t40_recovered_o.sh --noinline)
in Unicorn (openimp #539):
  tisp_lsc_get_wlut_times(sensor, out)       LSC table write counter, 0 while the port status bit 1 is set
  tx_isp_vin_init(vin, initarg)              sensor core init of the active sensor, VIN state 3 / 2
  tx_isp_sensor_release_sensor(dev, user)    sensor ioctl 0x2000001 on every subdev slot
  __frame_channel_vb2_streamoff(chan, type)  wait up to 21 x 100 ms for the frames in flight, cancel the queue
  tx_isp_switch_bin(vinum, core, user)       tuning file switch; stock uses the stored path as the sprintf format, ours
                                             copies it with a bound (#2610): same bytes without a "%", else see hand_bin()
Random object contents; every callee (also the ones behind function pointers) is answered here with a planned result
and logged with its arguments, printed lines are logged as rendered text.  Compared: return value, ordered callee
log, the objects after the call.  Coverage: vendor instructions run.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FP = 0x71000000     # FP: page of function-pointer targets (sensor ops)
FNS = {"wlut": ("tisp_lsc_get_wlut_times",), "vin": ("tx_isp_vin_init",), "rel": ("tx_isp_sensor_release_sensor",),
       "soff": ("__frame_channel_vb2_streamoff",), "bin": ("tx_isp_switch_bin.isra.22", "tx_isp_switch_bin_isra_22", "tx_isp_switch_bin")}
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.c = None; self.sizes = []
        e.uc.mem_map(FP, 0x1000)
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        put("system_reg_read", lambda _: self.ret("system_reg_read", 1, self.c["status"]))
        put("isp_printf", lambda _: self.h_print("isp_printf", 1)); put("printk", lambda _: self.h_print("printk", 0))
        if "t40_printk" in e.symaddr: e.stubname[e.symaddr["t40_printk"]] = "printk"    # our printk wrapper (drops KERN_INFO)
        put("private_copy_from_user", self.h_cfu); put("private_msleep", self.h_sleep); put("sprintf", self.h_sprintf)
        put("strlcpy", self.h_strlcpy)
        put("__vb2_queue_cancel", lambda _: self.ret("__vb2_queue_cancel", 1, 0x1234))
        put("tisp_switch_bin", self.h_tsb)
        for k in range(20): e.stubname[FP + 16 * k] = "fp%d" % k; e.hle["fp%d" % k] = lambda _, k=k: self.h_fp(k)
        self.fn = {}
        for key, names in FNS.items():
            hit = [n for n in names if n in e.symaddr]
            if not hit: sys.exit("%s: no symbol of %s" % (path, names))
            self.fn[key] = hit[0]
        self.times = e.symaddr["lsc_lut_write_times"]; self.hw = e.symaddr.get("regtrace_isr_oem_hw_refresh")
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[:n])
    def cstr(self, a): return self.e.read(a, 128).split(b"\0")[0].decode("latin1")
    def ret(self, name, na, rv):
        self.log.append((name,) + self.a(na)); return (rv, self.g(UC_MIPS_REG_V1))
    def h_print(self, name, first):         # the rendered line: what reaches the kernel log
        reg = list(self.a(4)) + list(struct.unpack("<8I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[first + 1:])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            return self.cstr(v) if t == "s" else str(v - (1 << 32) if t in "di" and v >> 31 else v)
        self.log.append((name,) + tuple(reg[:first]) + (SPEC.sub(conv, self.cstr(reg[first])),)); return (0x7777, self.g(UC_MIPS_REG_V1))
    def h_cfu(self, _):
        dst, src, n = self.a(3); self.e.write(dst, self.e.read(src, n)); self.log.append(("copy_from_user", src, n))
        return (self.c["cfu"], self.g(UC_MIPS_REG_V1))
    def h_sleep(self, _):                   # the frames in flight come back while the caller sleeps
        k = sum(1 for x in self.log if x[0] == "msleep"); self.log.append(("msleep", self.g(UC_MIPS_REG_A0))); ch = self.c["chan"]
        if k < len(self.c["back"]): self.e.write(ch + 564, u32(struct.unpack("<I", self.e.read(ch + 564, 4))[0] + self.c["back"][k]))
        return (0x5151, self.g(UC_MIPS_REG_V1))
    def h_sprintf(self, _):
        dst, fmt = self.a(2); s = self.cstr(fmt); self.e.write(dst, s.encode("latin1") + b"\0"); self.log.append(("sprintf", s))
        return (len(s), self.g(UC_MIPS_REG_V1))
    def h_strlcpy(self, _):                 # the bounded copy of ours, logged like the stock sprintf of the same text
        dst, src, n = self.a(3); s = self.cstr(src); self.sizes.append(n)
        self.e.write(dst, s.encode("latin1")[:n - 1] + b"\0"); self.log.append(("sprintf", s))
        return (len(s), self.g(UC_MIPS_REG_V1))
    def h_tsb(self, _):
        self.log.append(("tisp_switch_bin", self.g(UC_MIPS_REG_A0), self.e.read(self.g(UC_MIPS_REG_A1), 68)))
        return (self.c["tsb"], self.g(UC_MIPS_REG_V1))
    def h_fp(self, k):                      # sensor op k: a0 object, a1 command / init argument, a2 the 100-byte buffer
        a0, a1, a2 = self.a(3); buf = self.e.read(a2, 100) if self.c["f"] == "rel" else None
        self.log.append(("fp%d" % k, a0, a1, buf))
        if self.c["f"] == "vin" and self.c["poke"]: self.e.write(a1, u32(*self.c["poke"]))     # the sensor rewrites the init argument
        return (self.c["rv"][k], self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; f = c["f"]; objs = []
        def new(data): objs.append((e.alloc(len(data), data), len(data))); return objs[-1][0]
        if self.hw: e.write(self.hw, u32(0))
        if f == "wlut":
            e.write(self.times, c["times"]); out = new(c["blob"][:16]); args = (c["idx"], out)
        elif f == "vin":
            vin = new(c["blob"][:512]); arg = new(u32(c["enable"], c["idx"])); sd = 0
            if c["shape"] > 0:
                sd = new(c["blob"][512:1024]); ops = new(c["blob"][1024:1088]); e.write(sd + 252, u32(ops)); core = 0
                if c["shape"] > 1: core = new(c["blob"][1088:1152]); e.write(core + 4, u32(FP if c["shape"] > 2 else 0))
                e.write(ops, u32(core))
            e.write(vin + 284 + 4 * c["idx"], u32(sd)); args = (vin, arg)
        elif f == "rel":
            dev = new(c["blob"][:256]); user = new(c["blob"][256:384])
            for k, shape in enumerate(c["slots"]):
                sd = 0
                if shape > 0:
                    sd = new(bytes(256)); ops = new(bytes(32)); e.write(sd + 252, u32(ops)); sen = 0
                    if shape > 1: sen = new(bytes(32)); e.write(sen + 8, u32(FP + 16 * k if shape > 2 else 0))
                    e.write(ops + 12, u32(sen))
                e.write(dev + 60 + 4 * k, u32(sd))
            args = (dev, user)
        elif f == "soff":
            ch = new(c["blob"][:1024]); c["chan"] = ch; e.write(ch + 44, u32(c["qtype"])); e.write(ch + 580, bytes([c["flags"]]))
            e.write(ch + 536, u32(c["queued"])); e.write(ch + 564, u32(c["done"])); args = (ch, c["type"])
        else:
            dev = new(c["blob"][:2048]); core = new(c["blob"][2048:2560]); user = new(c["user"]); e.write(core + 268, u32(dev))
            for k in range(2): e.write(dev + 1364 + 68 * k, c["path"][k]); e.write(dev + 296 + 4 * k, u32(c["state"][k]))
            args = (c["idx"], core, user)
        r = e.call(self.fn[f], *args); v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        if f == "wlut" and c["status"] & 2: v0 = "unused"     # stock leaves %hi(.bss) there, the callers drop it
        return (r.stop, v0, tuple(self.log), tuple(e.read(a, n) for a, n in objs))


def gen(rnd, f):
    ch = rnd.choice; c = {"f": f, "blob": rnd.randbytes(2560), "status": ch([0, 2, rnd.randrange(1 << 32)]), "cfu": ch([0, 0, 0, 0, 1, 68, 100]),
         "idx": ch([0, 0, 1]), "times": rnd.randbytes(2), "rv": [ch([0, 0, 0, -515 & M, -515 & M, 5, M, rnd.randrange(1 << 32)]) for _ in range(20)]}
    if f == "vin": c["enable"] = ch([0, 1, 1, rnd.randrange(1 << 32)]); c["shape"] = ch([0, 1, 2, 3, 3, 3, 3]); c["poke"] = ch([None, None, (ch([0, 1, 7]), ch([0, 1]))])
    if f == "rel": p = ch([0.1, 0.5, 0.9, 1.0]); c["slots"] = [ch([0, 1, 2, 3, 3, 3]) if rnd.random() < p else 0 for _ in range(16)]
    if f == "soff":
        t = ch([1, 2, rnd.randrange(1 << 32)]); c["type"] = t; c["qtype"] = ch([t, t, t, t, t ^ 1]); c["flags"] = ch([1, 1, 1, 3, 0xff, 0, 0xfe])
        q = ch([0, 1, 3, 8, 30, rnd.randrange(1 << 32)]); c["queued"] = q; c["done"] = ch([q, q, (q - 1) & M, (q - 2) & M, (q - 25) & M, (q + 1) & M, 0])
        c["back"] = [ch([0, 0, 1, 1, 2]) for _ in range(rnd.randrange(30))]
    if f == "bin":
        name = lambda: bytes(rnd.choice(b"/abcdefgh_.0123456789") for _ in range(rnd.randrange(1, 60))) + b"\0"
        c["path"] = [name(), name()]; c["state"] = [ch([4, 4, 4, 3, 0, 5]) for _ in range(2)]; c["tsb"] = ch([0, 0, 0, M, 1, -22 & M])
        c["user"] = u32(ch([0, 0, 1, rnd.randrange(1 << 32)])) + name().ljust(64, b"\0")
    return c


def hand_bin(o, n, seed):
    """tx_isp_switch_bin of ours where it differs from stock on purpose (#2610): the name handed on is the stored path as it is, also
    with conversions in it, and a caller's name of 64 bytes without an end is cut at 63."""
    rnd = random.Random(seed); bad = 0; o.sizes = []; copied = 0
    for k in range(n):
        c = gen(rnd, "bin"); c["cfu"] = 0; c["state"] = [4, 4]
        text = (b"/x%200d", b"/%s%s%n", b"/etc/%08x.bin", bytes(rnd.choice(b"/%dsnx0189abc") for _ in range(63)))[k % 4]
        given = k & 4; copied += not given
        c["path"][c["idx"]] = text + b"\0"; c["user"] = u32(1 if given else 0) + rnd.choice((text.ljust(64, b"\0"), b"a" * 64))
        want = c["user"][4:][:63].split(b"\0")[0] if given else text
        stop, v0, log, _ = o.run(c); call = [x for x in log if x[0] == "tisp_switch_bin"]
        if stop is not None or v0 != c["tsb"] & M or len(call) != 1 or b"\0" not in call[0][2][4:68] or call[0][2][4:68].split(b"\0")[0] != want: bad += 1
    if o.sizes != [64] * copied: bad += 1
    print("oracle_t40_small2_1222 hand spec tx_isp_switch_bin (#2610): %d cases, %d wrong" % (n, bad))
    return bad


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=40); ap.add_argument("--only", default="")
    a = ap.parse_args(); V = Side(a.vendor); O = Side(a.ours); rc = 0
    for f in FNS:
        if a.only and a.only != f: continue
        fn = V.fn[f]; VA = V.e.symaddr[fn]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == fn][0]
        seen = set(); hk = V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
        rnd = random.Random(a.seed); bad = 0
        for k in range(a.n):
            c = gen(rnd, f); rv = V.run(c); ro = O.run(c)
            if rv[0] is not None: sys.exit("oracle: the vendor %s stopped in case %d: %s" % (fn, k, rv[0]))
            if rv != ro:
                bad += 1
                if bad <= 3:
                    i = next(i for i in range(4) if rv[i] != ro[i]); w = ("stop", "ret", "log", "objects")[i]
                    if i == 2:
                        j = next((j for j in range(min(len(rv[2]), len(ro[2]))) if rv[2][j] != ro[2][j]), min(len(rv[2]), len(ro[2])))
                        print("%s case %d differs in log entry %d: vendor %s ours %s" % (fn, k, j, str(rv[2][j:j + 1])[:300], str(ro[2][j:j + 1])[:300]))
                    else: print("%s case %d differs in %s: vendor %s ours %s" % (fn, k, w, str(rv[i])[:200] if i < 2 else "bytes", str(ro[i])[:200] if i < 2 else "bytes"))
        V.e.uc.hook_del(hk); miss = sorted(set(range(VA, VA + size, 4)) - seen)
        print("oracle_t40_small2_1222 %s: %d cases, %d mismatches; vendor insns run %d/%d%s" % (fn, a.n, bad, len(seen), size // 4,
              ("; never run %d in +%x..+%x" % (len(miss), miss[0] - VA, miss[-1] - VA)) if miss else ""))
        rc |= 1 if bad else 0
    if a.only in ("", "bin"): rc |= 1 if hand_bin(O, 400, a.seed) else 0
    sys.exit(rc)


if __name__ == "__main__":
    main()
