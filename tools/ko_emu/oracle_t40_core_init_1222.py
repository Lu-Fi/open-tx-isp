#!/usr/bin/env python3
"""oracle_t40_core_init_1222.py VENDOR_T40_KO OUR_T40_O [--n 800] [--seed 40] [--strict-print]

T40 ispcore_core_ops_init(sd, { enable, input }), the vendor tx-isp-t40.ko against ours (OUR_T40_O from
tests/t40_recovered_o.sh --noinline) in Unicorn (openimp #539; bus words: cross-SoC check of #1727).
Random core device: input states, sensor size and attributes, frame channels, output format index, WDR switches,
firmware threads.  Every callee is answered here with a planned result and logged with its arguments (the 152-byte
tisp init block by content, thread functions by symbol name, printed lines as rendered text).  The write of the two
bus words (io base + 0x1301206c / + 0x13012020, sensors of 3000 columns and more) is compared through a mapped page.
The unlock callee can move the input state to 4, as a racing stream start would.
Compared: return value, ordered callee log, device / channel / sensor objects and the bus page after the call.
Coverage: vendor instructions run.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; IO = 0x40000000; BUS = (IO + 0x13012000) & M; WQ = 0x61f00000; FN = "ispcore_core_ops_init"
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
ALIAS = {"isp_mbus_to_bayer.isra.0": "isp_mbus_to_bayer", "isp_mbus_to_bayer_isra_0": "isp_mbus_to_bayer"}
PLAIN = {"tisp_process_init": 0, "tisp_process_deinit": 1, "tisp_disable_tuning": 0, "tisp_deinit": 1, "isp_core_tuning_clear": 2,
         "system_reg_write": 2, "cancel_work_sync": 1, "flush_workqueue": 1, "ispcore_video_s_stream": 2}


class Side:
    def __init__(self, path, strict_print):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.c = None; self.strict = strict_print
        e.uc.mem_map(BUS, 0x1000)
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        for name, na in PLAIN.items(): put(name, lambda _, name=name, na=na: self.h(name, na, 0x4321))
        for name, short in ALIAS.items():
            if name in e.symaddr: e.stubname[e.symaddr[name]] = short
        e.hle["isp_mbus_to_bayer"] = lambda _: self.h("isp_mbus_to_bayer", 1, self.c["bayer"])
        put("isp_printf", self.h_print); put("__private_spin_lock_irqsave", self.h_lock); put("private_spin_unlock_irqrestore", self.h_unlock)
        put("tisp_main_init", lambda _: self.h_tinit("tisp_main_init")); put("tisp_sec_init", lambda _: self.h_tinit("tisp_sec_init"))
        put("tisp_stream_on", self.h_son); put("private_kthread_run", self.h_krun); put("private_kthread_stop", self.h_kstop)
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        self.name = {a: n for n, a in e.symaddr.items() if n.startswith("isp_fw_process")}
        self.pre = e.symaddr["isp_ch0_pre_dequeue_time"]; self.work = e.symaddr["pre_frame_dequeue"]
        e.write(e.stubs["mips_io_port_base"], u32(IO)); e.write(e.stubs["system_wq"], u32(WQ))
    def g(self, r): return self.e.get_reg(r)
    def a(self, n): return tuple(self.g(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[:n])
    def cstr(self, a): return self.e.read(a, 128).split(b"\0")[0].decode("latin1")
    def rel(self, v): return "work" if v == self.work else v
    def h(self, name, na, rv):
        self.log.append((name,) + tuple(self.rel(v) for v in self.a(na))); return (rv, self.g(UC_MIPS_REG_V1))
    def h_print(self, _):
        reg = list(self.a(4)) + list(struct.unpack("<8I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[2:]); fmt = self.cstr(reg[1])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            if fmt.startswith("sensor type is BT1120") and not self.strict: return "*"     # stock prints the CP0 status word (see #1737)
            return self.cstr(v) if t == "s" else str(v - (1 << 32) if t in "di" and v >> 31 else v)
        self.log.append(("isp_printf", reg[0], SPEC.sub(conv, fmt))); return (0x7777, self.g(UC_MIPS_REG_V1))
    def h_lock(self, _):
        a0, a1 = self.a(2); self.e.write(a1, u32(0x1f1a55)); self.log.append(("lock", a0)); return (0, self.g(UC_MIPS_REG_V1))
    def h_unlock(self, _):
        self.log.append(("unlock",) + self.a(2)); c = self.c
        if c["race"] is not None: self.e.write(c["dev"] + 296 + 4 * (c["idx"] % 3), u32(c["race"]))
        return (0, self.g(UC_MIPS_REG_V1))
    def h_tinit(self, name):
        a0, a1 = self.a(2); self.log.append((name, self.e.read(a0, 152), a1)); return (self.c["tinit"], self.g(UC_MIPS_REG_V1))
    def h_son(self, _):
        self.log.append(("tisp_stream_on", self.e.read(self.g(UC_MIPS_REG_A0), 152))); return (0x99, self.g(UC_MIPS_REG_V1))
    def h_krun(self, _):
        fn, data, name = self.a(3); self.log.append(("kthread_run", str(self.name.get(fn, fn)).split("@")[0], data, self.cstr(name))); return (self.c["krun"], self.g(UC_MIPS_REG_V1))
    def h_kstop(self, _):
        k = sum(1 for x in self.log if x[0] == "kthread_stop"); self.log.append(("kthread_stop", self.g(UC_MIPS_REG_A0)))
        return (self.c["kstop"][k], self.g(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; objs = []
        def new(data): objs.append((e.alloc(len(data), data), len(data))); return objs[-1][0]
        b = c["blob"]; sd = new(b[:512]); dev = new(b[512:2560]); arg = new(u32(c["enable"], c["idx"])); chans = new(b[2560:2560 + 6 * 216]); c["dev"] = dev
        e.write(sd + 268, u32(dev if c["devp"] is None else c["devp"])); e.write(self.pre, u32(c["pre"])); e.write(BUS, c["bus"])
        for i in range(3):
            p = new(b[4096 + 128 * i:4224 + 128 * i]); q = new(b[4480 + 512 * i:4992 + 512 * i]); nm = new(c["name"][i])
            e.write(p + 84, struct.pack("<H", c["mode"][i])); e.write(q, u32(nm)); e.write(dev + 368 + 96 * i, u32(q, p))
            e.write(dev + 316 + 96 * i, u32(*c["size"][i])); e.write(dev + 296 + 4 * i, u32(c["state"][i]))
            e.write(dev + 1564 + i, bytes([c["wdr_open"][i]])); e.write(dev + 732 + 4 * i, u32(c["wdr"][i])); e.write(dev + 720 + 4 * i, u32(c["s720"][i]))
            e.write(dev + 644 + 4 * i, u32(c["hold"][i]))
        for i in range(6): e.write(chans + 216 * i + 124, u32(c["chan_on"][i]))
        e.write(dev + 624, u32(c["fmt"], chans, c["nchan"])); e.write(dev + 308, u32(*c["count"])); e.write(dev + 984, u32(*c["thread"]))
        a0 = sd if c["sdp"] is None else c["sdp"]
        r = e.call(FN, a0, arg); v0 = self.g(UC_MIPS_REG_V0) if r.stop is None else None
        return (r.stop, v0, tuple(self.log), tuple(e.read(a, n) for a, n in objs), e.read(BUS, 0x100))


def gen(rnd):
    ch = rnd.choice; r32 = lambda: rnd.randrange(1 << 32); en = ch([1, 1, 1, 0, 0, r32()]); idx = ch([0, 0, 0, 1, 1, 2])
    st = lambda: ch([2, 2, 2, 3, 3, 4, 1, 0, 5, r32()]) if en else ch([3, 3, 4, 4, 2, 2, 1, 0, 5, r32()])
    side = lambda: ch([1920, 1080, 2560, 2999, 3000, 3840, 2160, 4096, 4097, rnd.randrange(1 << 16), r32()])
    thr = lambda: ch([0, 0, 0x61000100, 0x61000200, -12 & M, -4095 & M])
    name = lambda: bytes(rnd.choice(b"abcdefgh0123456789") for _ in range(rnd.randrange(1, 16))) + b"\0"
    return {"enable": en, "idx": idx, "blob": rnd.randbytes(6144), "devp": ch([None] * 30 + [0, -22 & M]), "sdp": ch([None] * 30 + [0, -12 & M]),
            "pre": ch([0, 0, 1, 40, M, 0x80000000]), "bus": rnd.randbytes(0x100), "mode": [ch([0, 0, 0, 0, 1, 1, 2, 3, 0xffff]) for _ in range(3)],
            "name": [name() for _ in range(3)], "size": [(side(), side()) for _ in range(3)], "state": [st() for _ in range(3)],
            "wdr_open": [ch([0, 1, 0xff]) for _ in range(3)], "wdr": [ch([0, 0, 1, r32()]) for _ in range(3)], "s720": [ch([10, 10, 0, 9, r32()]) for _ in range(3)],
            "hold": [ch([0, 0, 0, 1, r32()]) for _ in range(3)], "chan_on": [ch([0, 1, 1, r32()]) for _ in range(6)], "fmt": ch([0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8]),
            "nchan": ch([0, 1, 2, 3, 3, 4, 6, 6, 6]), "count": (rnd.randrange(8), rnd.randrange(8)), "thread": (thr(), thr()),
            "race": ch([None] * 6 + [4, 4, 3]), "bayer": ch([0, 1, 3, 3, -22 & M, 0x80000000]), "tinit": ch([0, 0, 0, 0, M, 1]),
            "krun": ch([0x61000300, 0x61000300, 0x61000300, 0, -12 & M]), "kstop": [ch([0, 0, 0, -4 & M, 1]) for _ in range(4)]}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("--strict-print", action="store_true")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, a.strict_print); O = Side(a.ours, a.strict_print)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; bus = 0
    for k in range(a.n):
        c = gen(rnd); rv = V.run(c); ro = O.run(c)
        if rv[0] is not None: sys.exit("oracle: the vendor %s stopped in case %d: %s (%s)" % (FN, k, rv[0], rv[2][-2:]))
        bus += rv[4] != c["bus"]
        if rv != ro:
            bad += 1
            if bad <= 4:
                i = next(i for i in range(5) if rv[i] != ro[i]); w = ("stop", "ret", "log", "objects", "bus words")[i]
                if i == 2:
                    j = next((j for j in range(min(len(rv[2]), len(ro[2]))) if rv[2][j] != ro[2][j]), min(len(rv[2]), len(ro[2])))
                    print("case %d (enable %x input %d) differs in log entry %d: vendor %s ours %s" % (k, c["enable"], c["idx"], j, str(rv[2][j:j + 1])[:260], str(ro[2][j:j + 1])[:260]))
                else: print("case %d (enable %x input %d) differs in %s: vendor %s ours %s" % (k, c["enable"], c["idx"], w, str(rv[i])[:120] if i < 2 else "bytes", str(ro[i])[:120] if i < 2 else "bytes"))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t40_core_init_1222 %s: %d cases, %d mismatches; bus words written in %d cases; vendor insns run %d/%d%s" % (FN, a.n, bad, bus, len(seen), size // 4,
          ("; never run %d: %s" % (len(miss), " ".join("+%x" % (m - VA) for m in miss[:12]))) if miss else ""))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
