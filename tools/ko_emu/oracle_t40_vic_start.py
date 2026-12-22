#!/usr/bin/env python3
"""oracle_t40_vic_start.py VENDOR_T40_KO OUR_T40_O [--n 3000] [--seed 40] [--types 2,3,4,5,0,6,7] [--links 0,0,1,2]

The vendor tx_isp_vic_start (tx-isp-t40.ko) against ours (OUR_T40_O = tx_isp_t40_recovered.o built with the Kbuild
flags and -fno-inline, tests/t40_recovered_o.sh --noinline: our helpers must stay real calls to be answered here) in Unicorn.  Each call gets a fresh VIC object (register pointer +232, the three "sensor present" words +564,
the two words +576 / +580, the sensor count +788, per link the sensor attribute pointer +328, width +276, height
+280, mbus code +284) and a random sensor attribute block per link (bus type +20 and every field the function
reads).  The register block (three 64 KiB banks) is plain memory.  Compared: return value, the ordered list of
register writes (offset, value), the isp_printf log (format + arguments) and the VIC / attribute bytes after the
call (tx_isp_vic_index_cal runs natively on both sides and stores the selector +588 and the mux word +624).
--types limits the bus types (+20); default = all but MIPI (1), which our driver serves from its own hand-written
start function (its flight-recorder mark and the two sensor helpers it calls before the bus-type check are
answered with 0 here, its kernel-pointer test with 1: the emulator heap is not in kseg0).
--mipi (#1701): bus type 1 only, the stock MIPI branch against regtrace_t40_vic_start_mipi.  Same compare; the clock
calls of the frame-sync step (private_devm_clk_get(device +4, "div_isp"), private_clk_get_rate) are answered on both
sides (random rate) and listed in the log.  Our start function keeps three things of its own, answered here: the
sensor stream call before the unlock (0), its register read-backs (reads of word 0 of a bank give 0 = unlocked) and
the zero fall-backs for width / height / total width (those three are never 0 in the cases).  Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, copy, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; FN = "tx_isp_vic_start"; VICSZ = 0x400; REGSZ = 0x30200; ATTRSZ = 0x180; NL = 3
OWN = {"regtrace_fr_mark": 0, "regtrace_sensor_call_core_init": 0, "regtrace_sync_sensor_video_to_vic": 0, "regtrace_is_kernel_ptr": 1,
       "regtrace_sensor_call_video_stream": 0, "t40_printk": 0}
MIPI = False; RATE = [0]
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")
MBUS = [0x5100, 0x5101, 0x5103, 0x5104, 0x50ff, 0x5200, 0x5203, 0x5204, 0x5207, 0x5208, 0x520b, 0x520c, 0x52ff, 0x5300, 0x530f,
        0x5310, 0x531f, 0x5320, 0x532f, 0x5330, 0x2006, 0]


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []; self.wr = []; self.regs = None
        e.hle["isp_printf"] = self.h_print
        if "isp_printf" in e.symaddr: e.stubname[e.symaddr["isp_printf"]] = "isp_printf"
        if "regtrace_fr_mark" in e.symaddr or any(k.startswith("regtrace_") for k in e.symaddr):
            miss = [n for n in OWN if n not in e.symaddr]     # ours: an inlined helper cannot be answered
            if miss: sys.exit("%s: %s inlined - build the object with tests/t40_recovered_o.sh --noinline" % (path, ", ".join(miss)))
        for name, rv in OWN.items():    # helpers of our MIPI bring-up entry, run before its bus-type check
            if name in e.symaddr: e.hle[name] = lambda _, rv=rv: (rv, self.g(UC_MIPS_REG_V1)); e.stubname[e.symaddr[name]] = name
        if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
        if MIPI:
            for name, h in (("private_devm_clk_get", self.h_clk_get), ("private_clk_get_rate", self.h_clk_rate)):
                if name not in e.symaddr: sys.exit("%s: no symbol %s" % (path, name))
                e.hle[name] = h; e.stubname[e.symaddr[name]] = name
    def h_clk_get(self, _):
        self.log.append(("clk_get", self.g(UC_MIPS_REG_A0), self.cstr(self.g(UC_MIPS_REG_A1)))); return (0x7c1c0000, self.g(UC_MIPS_REG_V1))
    def h_clk_rate(self, _):
        self.log.append(("clk_rate", self.g(UC_MIPS_REG_A0))); return (RATE[0], self.g(UC_MIPS_REG_V1))
    def on_read(self, uc, access, addr, size, value, ud):
        if (addr - self.regs) % 0x10000 == 0: uc.mem_write(addr, b"\0" * 4)     # word 0 of a bank reads 0: unlocked
    def g(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        try: d = self.e.read(a, 100)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); f = self.cstr(self.g(UC_MIPS_REG_A1))
        raw = [self.g(UC_MIPS_REG_A2), self.g(UC_MIPS_REG_A3)] + list(struct.unpack("<6I", self.e.read(sp + 16, 24)))
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append((self.g(UC_MIPS_REG_A0), f, tuple(args))); return (0, self.g(UC_MIPS_REG_V1))
    def on_write(self, uc, access, addr, size, value, ud): self.wr.append((addr - self.regs, size, value & M))

    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []; self.wr = []
        regs = e.alloc(REGSZ); vic = e.alloc(VICSZ); attrs = [e.alloc(ATTRSZ) for _ in range(NL)]
        if self.regs is None:
            self.regs = regs; e.uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write, None, regs, regs + REGSZ - 1)
            if MIPI: e.uc.hook_add(UC_HOOK_MEM_READ, self.on_read, None, regs, regs + REGSZ - 1)
        assert regs == self.regs
        e.write(regs, b"\0" * REGSZ); e.write(vic, c["vic"])
        e.write(vic + 232, struct.pack("<I", regs)); e.write(vic + 564, struct.pack("<5I", *c["flags"]))
        e.write(vic + 788, struct.pack("<I", c["num"]))
        for l in range(NL):
            e.write(attrs[l], c["attr"][l]); e.write(vic + 328 + 96 * l, struct.pack("<I", attrs[l]))
            e.write(vic + 276 + 96 * l, struct.pack("<3I", *c["whf"][l]))
        self.wr = []
        r = e.call(FN, vic, c["link"])
        after = bytearray(e.read(vic, VICSZ)); after[232:236] = b"\0" * 4
        for l in range(NL): after[328 + 96 * l:332 + 96 * l] = b"\0" * 4
        return (r.stop, self.g(UC_MIPS_REG_V0) if r.stop is None else None, tuple(self.wr), tuple(self.log),
                bytes(after), tuple(bytes(e.read(a, ATTRSZ)) for a in attrs) == tuple(c["attr"]))


def gen(rnd, types, links=(0, 0, 1, 2)):
    ch = rnd.choice; attr = []
    for _ in range(NL):
        a = bytearray(rnd.randbytes(ATTRSZ))
        def w(off, v): a[off:off + 4] = struct.pack("<I", v & M)
        w(20, ch(types + [1])); w(24, ch([0, 0, 1, 1, 2, 3, 4, 5])); w(28, ch([0, 1, 2, 2, 3]))
        a[32:34] = struct.pack("<H", ch([0, 0, 1, 0x234])); a[34:36] = struct.pack("<H", ch([0, 0, 2, 0x123]))
        a[36] = ch([0, 1, 2, 2, 3]); a[37] = ch([0, 1, 2, 2, 3]); w(40, ch([0, 1, 1, 2, 3, 0x101])); w(48, ch([0, 640, 1920, 2592, 33]))
        w(148, ch([0, 0, 1, 5])); w(316, ch([0, 0, 1, 2]))
        if MIPI:    # the MIPI words: SONY flag +24, total width +48 (never 0), settle / lane words, sensor fid / frame mode / mode, csi format
            w(48, ch([640, 1920, 2592, 33, 0x7ffffff, 3841])); w(24, ch([0, 1, 1, 2]))
            for off in (0x44, 0x48, 0x4c, 0x60): w(off, ch([0, 1, 1, 3]))
            for off in (0x64, 0x68): w(off, ch([0, 1, 2, 3, 7]))
            w(0x6c, ch([0, 1, 0x3f, 0x40])); w(0x70, ch([0, 1, 0xf, 0x10])); w(0x74, ch([0, 1, 2, 3, 4]))
            w(0x78, ch([0, 0, 1, 2, 3, 0x10])); w(0x7c, ch([0, 1, 2, 3, 4])); w(0x80, ch([0, 1, 1, 2, 7, 3, 6, 8]))
        attr.append(bytes(a))
    link = ch(links)
    a = bytearray(attr[link]); a[20:24] = struct.pack("<I", ch(types)); attr[link] = bytes(a)
    f = ch([0, 0, 0, 1, 2, rnd.randrange(1 << 32)]); g = ch([0, 0, f, f, 1, 7])
    return {"link": link, "vic": rnd.randbytes(VICSZ), "num": ch([1, 1, 2, 2, 3, 3, 0, 4]), "attr": attr,
            "flags": [ch([0, 1, 1, 2]) for _ in range(3)] + [f, g],
            "whf": [(ch([1920, 1280, 2592, 640]), ch([1080, 720, 1944, 480]), ch(MBUS + [0x5102, 0x51ff, 0x5000, 0x4fff, 0x5210, 0x5340])) for _ in range(NL)]}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=40)
    ap.add_argument("--types", default="2,3,4,5,0,6,7")
    ap.add_argument("--links", default="0,0,1,2"); ap.add_argument("--mipi", action="store_true")
    a = ap.parse_args(); types = [int(x) for x in a.types.split(",")]; links = [int(x) for x in a.links.split(",")]
    global MIPI
    if a.mipi: MIPI = True; types = [1]
    V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; cov = {}; badt = {}
    for n in range(a.n):
        c = gen(rnd, types, links); t = struct.unpack("<I", c["attr"][c["link"]][20:24])[0]
        RATE[0] = rnd.choice([24000000, 125000000, 0, 7999, 8000, 16000, 0x80000000, 0xffffc180, rnd.randrange(1 << 32)])
        rv = V.run(copy.deepcopy(c)); ro = O.run(copy.deepcopy(c)); cov[t] = cov.get(t, 0) + 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1; badt[t] = badt.get(t, 0) + 1
            if bad <= 4:
                d = [i for i in range(len(rv)) if rv[i] != ro[i]]; x = {}
                for i in d:
                    if isinstance(rv[i], tuple) and isinstance(ro[i], tuple):
                        k = next((k for k in range(min(len(rv[i]), len(ro[i]))) if rv[i][k] != ro[i][k]), min(len(rv[i]), len(ro[i])))
                        x[i] = "first diff at %d of %d/%d: vendor %s ours %s" % (k, len(rv[i]), len(ro[i]), str(rv[i][k:k + 2])[:200], str(ro[i][k:k + 2])[:200])
                    else: x[i] = "vendor %s ours %s" % (rv[i], ro[i])
                print("case %d type %d link %d differs: %s" % (n, t, c["link"], x))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t40_vic_start: %d cases, %d mismatches (by type %s); vendor insns run %d/%d; never run: %s; cases by type %s" % (a.n, bad,
          " ".join("%d:%d" % kv for kv in sorted(badt.items())) or "-", len(seen), size // 4,
          ("%d in +%x..+%x" % (len(miss), miss[0] - VA, miss[-1] - VA)) if miss else "-", " ".join("%d:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
