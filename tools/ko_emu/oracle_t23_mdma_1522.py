#!/usr/bin/env python3
"""oracle_t23_mdma_1522.py VENDOR_T23_KO OUR_T23_O [--n 3000] [--seed 1522]

openimp #1522: the vendor vic_mdma_irq_function (tx-isp-t23.ko) against ours (OUR_T23_O = tx_isp_t23_core.o built by
check-soc.sh) in Unicorn.  Raw-pipe path: the busy fifo (+0x208), done list (+0x200) and bank fifo (+0x1f8) are real
circular lists of 0x20-byte buffers (next, prev, addr +8, index +16); pop_buffer_fifo runs natively on each side, the
raw pipe callback, isp_printf and private_complete are logged stubs.  Channel path: the ch0/ch1 counters, the 5-slot
bank index and the bank registers.  Compared: the call log, every list (walked forward and checked backward), the
counter +0x21c, the register block, the buffer words and the four module globals.  Coverage: share of the vendor
instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, copy, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; CB = 0x71000000; FN = "vic_mdma_irq_function"
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])
GL = ("vic_mdma_ch0_sub_get_num", "vic_mdma_ch1_sub_get_num", "vic_mdma_ch0_set_buff_index", "vic_mdma_ch1_set_buff_index")

class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []
        e.uc.mem_map(CB, 0x1000)
        e.stubname[CB] = "raw_cb"; e.hle["raw_cb"] = self.h_raw
        for n, f in (("isp_printf", self.h_print), ("private_complete", self.h_complete), ("complete", self.h_complete)):
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        for g in GL + ("raw_pipe",):
            if g not in e.symaddr: sys.exit("%s: no symbol %s" % (path, g))
    def r(self, v): return (v & M, self.e.get_reg(UC_MIPS_REG_V1))
    def g(self, r): return self.e.get_reg(r)
    def cstr(self, a):
        d = self.e.read(a, 80); return d[:d.index(b"\0")] if b"\0" in d else d
    def h_print(self, _):
        sp = self.g(UC_MIPS_REG_SP); st = struct.unpack("<2I", self.e.read(sp + 16, 8))
        f = self.cstr(self.g(UC_MIPS_REG_A1)); a2 = self.g(UC_MIPS_REG_A2)
        if b"%s" in f: a2 = self.cstr(a2)
        n = f.count(b"%")
        self.log.append(("print", self.g(UC_MIPS_REG_A0), f, a2, self.g(UC_MIPS_REG_A3) if n > 1 else None, st[0] if n > 2 else None, st[1] if n > 3 else None))
        return self.r(0)
    def h_complete(self, _): self.log.append(("complete", self.g(UC_MIPS_REG_A0) - self.vic)); return self.r(0)
    def h_raw(self, _): self.log.append(("raw", self.g(UC_MIPS_REG_A0), self.bid(self.g(UC_MIPS_REG_A1)))); return self.r(0)
    def w(self, a, *ws): self.e.write(a, P(list(ws)))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))
    def bid(self, a): return ("buf", self.bufs.index(a)) if a in self.bufs else ("head", a - self.vic) if self.vic <= a < self.vic + 0x300 else a

    def walk(self, head):
        out = []; a = self.rd(head)[0]; prev = head
        for _ in range(20):
            if a == head: break
            try: self.rd(a + 4)
            except Exception: out.append(("unmapped", a)); break
            if self.rd(a + 4)[0] != prev: out.append(("badprev", self.bid(a), self.bid(self.rd(a + 4)[0])))
            out.append(self.bid(a)); prev = a; a = self.rd(a)[0]
        else: out.append("loop")
        if self.rd(head + 4)[0] != prev: out.append(("badtail", self.bid(self.rd(head + 4)[0])))
        return tuple(out)

    def run(self, c):
        e = self.e; e.heap_reset(); self.log = []
        vic = self.vic = e.alloc(0x300); regs = e.alloc(0x400); rp = e.alloc(0x20)
        e.write(vic, b"\0" * 0x300); e.write(regs, P(c["regs"]))
        self.bufs = [e.alloc(0x20) for _ in range(c["nbuf"])]
        for k, b in enumerate(self.bufs): self.w(b, 0, 0, c["addr"][k], 0x5a5a0000 + k, c["bidx"][k], 0, 0, 0)
        self.w(vic + 0x218, c["raw"]); self.w(vic + 0x214, c["en"]); self.w(vic + 0xb8, regs)
        self.w(vic + 0x21c, c["count"]); self.w(vic + 0xdc, c["wh"][0]); self.w(vic + 0xe0, c["wh"][1])
        self.w(regs + 0x380, c["cur"])
        k = 0
        for off, n in ((0x1f8, c["lists"][0]), (0x200, c["lists"][1]), (0x208, c["lists"][2])):
            head = vic + off; prev = head; self.w(head, head, head)
            for _ in range(n):
                b = self.bufs[k]; k += 1; self.w(b, head, prev); self.w(prev, b); self.w(head + 4, b); prev = b
        self.w(rp + 4, CB); self.w(rp + 0x14, 0xc0ffee)
        self.w(e.symaddr["raw_pipe"], rp)
        for gname, v in zip(GL, c["gl"]): self.w(e.symaddr[gname], v)
        r = e.call(FN, vic, c["ch"])
        return (r.stop, tuple(self.log), tuple(self.walk(vic + o) for o in (0x1f8, 0x200, 0x208)), self.rd(vic + 0x21c)[0],
                self.rd(regs, 256), tuple(self.rd(b, 8) for b in self.bufs), tuple(self.rd(e.symaddr[gname])[0] for gname in GL))

def gen(rnd):
    ch = rnd.choice; raw = rnd.random() < 0.6
    lists = [ch([0, 1, 1, 2, 3]), ch([0, 0, 1, 2]), ch([0, 1, 2, 3, 4])]; nbuf = sum(lists)
    av = [0x1000, 0x2000, 0x3000, 0x4000]
    return {"raw": ch([1, 2]) if raw else 0, "en": ch([1, 1, 1, 0]), "ch": ch([0, 1, 0, 1, 2]), "lists": lists, "nbuf": nbuf,
            "addr": [ch(av) for _ in range(nbuf)], "bidx": [rnd.randrange(8) for _ in range(nbuf)],
            "cur": ch(av + [0x9000]), "count": lists[2] + ch([0, 0, 1, 2]),   # >= the busy entries: fewer underflow +0x21c (2^32 drain rounds)
            "wh": (ch([1920, 1280, 640]), ch([1080, 720, 360])),
            "regs": [rnd.randrange(1 << 32) for _ in range(256)],
            "gl": [ch([0, 1, 2, 7, 8, 9]), ch([0, 0, 1, 3]), rnd.randrange(5), rnd.randrange(5)]}

def kind(c, rv):
    if not c["raw"]: return "ch%d" % min(c["ch"], 2)
    if not c["en"]: return "raw-off"
    return "raw-match" if any(x[0] == "raw" for x in rv[1]) and not any(x[0] == "print" and b"error" in x[2] for x in rv[1]) else "raw-other"

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1522)
    a = ap.parse_args()
    V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; cov = {}
    for n in range(a.n):
        c = gen(rnd); rv = V.run(copy.deepcopy(c)); ro = O.run(copy.deepcopy(c))
        k = kind(c, rv); cov[k] = cov.get(k, 0) + 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if rv != ro:
            bad += 1
            if bad <= 3:
                d = [i for i in range(len(rv)) if rv[i] != ro[i]]
                print("case %d raw=%s ch=%s lists=%s differs in %s:\n  vendor %s\n  ours   %s" % (n, c["raw"], c["ch"], c["lists"], d,
                      [str(rv[i])[:300] for i in d], [str(ro[i])[:300] for i in d]))
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t23_mdma_1522: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, bad, len(seen), size // 4,
          " ".join("+%x" % (x - VA) for x in miss[:12]) or "-", " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if bad else 0)

if __name__ == "__main__":
    main()
