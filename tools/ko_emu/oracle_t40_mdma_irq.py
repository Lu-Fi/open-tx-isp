#!/usr/bin/env python3
"""oracle_t40_mdma_irq.py VENDOR_T40_KO OUR_T40_O [--n 3000] [--seed 40] [--fn 0,1,2]

The vendor vic_mdma_irq_function0/1/2 (tx-isp-t40.ko) against ours (OUR_T40_O = tx_isp_t40_recovered.o built with
the Kbuild flags) in Unicorn.  Each call gets a fresh VIC object (0x8a4 bytes): the channel table (+812, 3 words per
link), per channel the free list (+1964), done list (+1972) and busy fifo (+1980) as real circular lists of 0x20-byte
buffers (next, prev, addr +8, addr2 +12, index +16), the stream flag (+1988), the busy count (+1992), the register
block (+232, only the MDMA window of the function's VIC block is random) and the five module globals of the bypass
path.  pop_buffer_fifo runs natively on each side; the channel callback, isp_printf and private_complete are logged
stubs.  Compared: stop reason, call log (printf format + arguments), all lists of the three channels (walked forward
and checked backward), busy counts, the register window, the buffer words and the globals.  Coverage: share of the
vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, copy, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; CB = 0x71000000; VICSZ = 0x8a4; WIN = 0x300; WINSZ = 0x100
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])
GL = ("vic_mdma_bypass_onoff", "vic_mdma_ch0_sub_get_num", "vic_mdma_ch1_sub_get_num", "vic_mdma_ch0_set_buff_index",
      "vic_mdma_ch1_set_buff_index")
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []
        e.uc.mem_map(CB, 0x1000)
        e.stubname[CB] = "chan_cb"; e.hle["chan_cb"] = self.h_cb
        for n, f in (("isp_printf", self.h_print), ("private_complete", self.h_complete), ("complete", self.h_complete)):
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        for g in GL:
            if g not in e.symaddr: sys.exit("%s: no symbol %s" % (path, g))
    def r(self, v): return (v & M, self.e.get_reg(UC_MIPS_REG_V1))
    def g(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        try: d = self.e.read(a, 80)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); f = self.cstr(self.g(UC_MIPS_REG_A1))
        raw = [self.g(UC_MIPS_REG_A2), self.g(UC_MIPS_REG_A3)] + list(struct.unpack("<6I", self.e.read(sp + 16, 24)))
        args = [self.cstr(v) if t == b"s" else self.bid(v) for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append(("print", self.g(UC_MIPS_REG_A0), f, tuple(args))); return self.r(0)
    def h_complete(self, _): self.log.append(("complete", self.g(UC_MIPS_REG_A0) - self.vic)); return self.r(0)
    def h_cb(self, _):
        self.log.append(("cb", self.g(UC_MIPS_REG_A0), self.g(UC_MIPS_REG_A1), self.bid(self.g(UC_MIPS_REG_A2)))); return self.r(0)
    def w(self, a, *ws): self.e.write(a, P(list(ws)))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))
    def bid(self, a):
        return ("buf", self.bufs.index(a)) if a in self.bufs else ("vic", a - self.vic) if self.vic <= a < self.vic + VICSZ else a

    def walk(self, head):
        out = []; a = self.rd(head)[0]; prev = head
        for _ in range(24):
            if a == head: break
            try: self.rd(a + 4)
            except Exception: out.append(("unmapped", a)); break
            if self.rd(a + 4)[0] != prev: out.append(("badprev", self.bid(a), self.bid(self.rd(a + 4)[0])))
            out.append(self.bid(a)); prev = a; a = self.rd(a)[0]
        else: out.append("loop")
        if self.rd(head + 4)[0] != prev: out.append(("badtail", self.bid(self.rd(head + 4)[0])))
        return tuple(out)

    def run(self, fn, c):
        e = self.e; e.heap_reset(); self.log = []; X = fn * 0x10000
        vic = self.vic = e.alloc(VICSZ); regs = e.alloc(X + 0x400)
        e.write(vic, b"\0" * VICSZ); e.write(regs, b"\0" * (X + 0x400)); e.write(regs + X + WIN, P(c["regs"]))
        self.bufs = []
        for k, ch in enumerate(c["chan"]):                       # the six table slots of the two links
            if ch is None: continue
            p = e.alloc(0x40); self.w(p, *([0x77000000 + k] * 16)); self.w(p + 4, CB); self.w(p + 20, 0xc0ff0000 + k)
            self.w(p + 32, ch[0]); self.w(p + 36, ch[1]); self.w(vic + 812 + 4 * k, p)
        for q, qc in enumerate(c["queue"]):                      # three channel queues
            base = vic + 1964 + 36 * q
            for li, n in enumerate(qc["lists"]):
                head = base + 8 * li; prev = head; self.w(head, head, head)
                for _ in range(n):
                    b = e.alloc(0x20); self.bufs.append(b); k = len(self.bufs) - 1
                    self.w(b, head, prev, c["addr"][k], 0x5a5a0000 + k, c["bidx"][k], 0, 0, 0)
                    self.w(prev, b); self.w(head + 4, b); prev = b
            self.w(base + 24, qc["on"]); self.w(base + 28, qc["count"])
        self.w(vic + 232, regs); self.w(regs + X + 0x380, c["cur"][0]); self.w(regs + X + 0x388, c["cur"][1])
        for l in (0, 1): self.w(vic + 96 * l + 276, c["wh"][l][0], c["wh"][l][1])
        for gname, v in zip(GL, c["gl"]): self.w(e.symaddr[gname], v)
        r = e.call("vic_mdma_irq_function%d" % fn, vic, c["link"], c["ch"])
        return (r.stop, tuple(self.log),
                tuple(self.walk(vic + 1964 + 36 * q + 8 * li) for q in range(3) for li in range(3)),
                tuple(self.rd(vic + 1964 + 36 * q + 24, 2) for q in range(3)),
                self.rd(regs + X + WIN, WINSZ // 4), tuple(self.rd(b, 8) for b in self.bufs),
                tuple(self.rd(e.symaddr[gname])[0] for gname in GL))


def gen(rnd):
    ch = rnd.choice; av = [0x1000, 0x2000, 0x3000, 0x4000]
    queue = []; nbuf = 0
    for _ in range(3):
        lists = [ch([0, 1, 1, 2]), ch([0, 0, 1, 2]), ch([0, 1, 2, 3, 4])]; nbuf += sum(lists)
        # count >= the busy entries: an underflowing count means 2^32 drain rounds
        queue.append({"lists": lists, "on": ch([1, 1, 1, 0]), "count": lists[2] + ch([0, 0, 1, 2])})
    bypass = rnd.random() < 0.35
    chan = [None if (bypass and rnd.random() < 0.8) or rnd.random() < 0.15 else (ch([0, 1, 0, 1, 2]), ch([0, 1, 2])) for _ in range(6)]
    return {"link": ch([0, 0, 1]), "ch": ch([0, 1, 0, 1, 2]), "chan": chan, "queue": queue, "nbuf": nbuf,
            "addr": [ch(av) for _ in range(nbuf)], "bidx": [rnd.randrange(5) for _ in range(nbuf)],
            "cur": (ch(av + [0x9000]), ch(av + [0x9000])),
            "wh": [(ch([1920, 1280, 640]), ch([1080, 720, 360])) for _ in (0, 1)],
            "regs": [rnd.randrange(1 << 32) for _ in range(WINSZ // 4)],
            "gl": [ch([1, 1, 1, 0]), ch([0, 1, 2, 7, 8, 9]), ch([0, 0, 1, 3]), rnd.randrange(5), rnd.randrange(5)]}


def kind(rv):
    log = rv[1]
    if any(x[0] == "complete" for x in log): return "bypass-done"
    if not log: return "quiet"
    if any(x[0] == "print" and b"error" in x[2] for x in log): return "addr-error"
    if any(x[0] == "print" and b"null" in x[2] for x in log): return "busy-empty"
    return "frame"


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=40)
    ap.add_argument("--fn", default="0,1,2")
    a = ap.parse_args()
    V = Side(a.vendor); O = Side(a.ours); total = 0; seen = set()
    lo = min(V.e.symaddr["vic_mdma_irq_function%d" % f] for f in (0, 1, 2)); hi = V.e.symaddr["vic_mdma_irq_function2"] + 0x800
    V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, lo, hi)     # one hook: hook_del crashes Unicorn
    for fn in [int(x) for x in a.fn.split(",")]:
        name = "vic_mdma_irq_function%d" % fn
        VA = V.e.symaddr[name]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == name][0]
        rnd = random.Random(a.seed + fn); bad = 0; cov = {}
        for n in range(a.n):
            c = gen(rnd); rv = V.run(fn, copy.deepcopy(c)); ro = O.run(fn, copy.deepcopy(c))
            k = kind(rv); cov[k] = cov.get(k, 0) + 1
            if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
            if rv != ro:
                bad += 1
                if bad <= 3:
                    d = [i for i in range(len(rv)) if rv[i] != ro[i]]
                    print("%s case %d link=%s ch=%s differs in %s:\n  vendor %s\n  ours   %s" % (name, n, c["link"], c["ch"], d,
                          [str(rv[i])[:300] for i in d], [str(ro[i])[:300] for i in d]))
        total += bad
        miss = sorted(set(range(VA, VA + size, 4)) - seen)
        print("oracle_t40_mdma_irq: %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (name, a.n, bad,
              len(seen & set(range(VA, VA + size, 4))), size // 4, " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if total else 0)


if __name__ == "__main__":
    main()
