#!/usr/bin/env python3
"""oracle_t41_ivdc_pad_event.py VENDOR_T41_KO OUR_T41_O [--n 3000] [--seed 41] [--mutate K]

The vendor ivdc_pad_event_handle (tx-isp-t41.ko 0xf25c) against ours (OUR_T41_O = tx_isp_t41_recovered.o built with
the Kbuild flags) in Unicorn.  A case is: the pad (type byte, owner subdev, private IVDC device), the subdev (device,
both remotes, private), the IVDC device (format, line buffer words), its register window, the event data, the DMA
ops of the device and of the kernel (mips_dma_map_ops), and the module parameters direct_mode, ivdc_mem_line,
ivdc_threshold_line and the reserved ivdc_mem_paddr.  Trapped on both sides and answered from the case:
tx_isp_send_event_to_remote, ivdc_enable_irq, ivdc_disable_irq, isp_printf, private_dma_free_coherent,
dma_alloc_from_coherent, the dma_map_ops alloc hook; ours also t41_note (our own log line).
Compared: return value, the ordered callee list with arguments (prints by format text and decoded arguments), pad,
subdev, both IVDC devices, register window, event data, device, DMA ops and the four globals.
Not compared: the address of the DMA handle given to the allocators (the vendor passes the device word, ours a local
that it copies back; the stored word is compared).  The cases keep the pointers valid that the vendor dereferences
without a check (pad, owner, private devices, register window) and a width of at least 1.
--mutate K: K single-instruction mutants of OUR function (immediate +1 or a flipped branch) must each give a
mismatch.  Coverage: share of the vendor instructions executed.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ
from mutate_insn import mutate_run, report
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP

M = 0xffffffff; FN = "ivdc_pad_event_handle"; OPS_ALLOC = HEAP + HEAP_SZ - 0x100
TRAPS = ("tx_isp_send_event_to_remote", "ivdc_enable_irq", "ivdc_disable_irq", "isp_printf", "private_dma_free_coherent")
GLOBALS = ("ivdc_threshold_line", "ivdc_mem_line", "direct_mode", "ivdc_mem_paddr")
CONV = re.compile(rb"%[-0-9.l]*([a-zA-Z])")
BUF_VADDR, BUF_PADDR, BUF_SIZE = 496, 500, 504
SZ = {"pad": 36, "sd": 0x120, "ivdc": 0x200, "ivdc2": 0x200, "regs": 0x200, "data": 0x80, "dev": 0x130, "ops": 16, "kops": 16}


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []
        for n in TRAPS + GLOBALS + (FN,):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        for n in TRAPS: e.stubname[e.symaddr[n]] = n; e.hle[n] = getattr(self, "h_" + n)
        if "t41_note" in e.symaddr: e.stubname[e.symaddr["t41_note"]] = "t41_note"; e.hle["t41_note"] = lambda e: 0
        e.hle["printk"] = lambda e: 0
        e.hle["dma_alloc_from_coherent"] = self.h_dma_alloc_from_coherent
        e.stubname[OPS_ALLOC] = "ops_alloc"; e.hle["ops_alloc"] = self.h_ops_alloc
        self.kops_slot = e.stubs.get("mips_dma_map_ops")
        if self.kops_slot is None: sys.exit("%s: mips_dma_map_ops is not referenced" % path)
    def a(self, i): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[i])
    def stk(self, i): return struct.unpack("<I", self.e.read(self.e.get_reg(UC_MIPS_REG_SP) + 16 + 4 * i, 4))[0]
    def cstr(self, a):
        try: d = self.e.read(a, 120)
        except Exception: return ("badstr", a)
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_tx_isp_send_event_to_remote(self, e): self.log.append(("send", self.a(0), self.a(1), self.a(2))); return self.c["sendret"]
    def h_ivdc_enable_irq(self, e): self.log.append(("enable_irq", self.a(0))); return self.c["junk"]
    def h_ivdc_disable_irq(self, e): self.log.append(("disable_irq", self.a(0))); return self.c["junk"]
    def h_private_dma_free_coherent(self, e): self.log.append(("dma_free", self.a(0), self.a(1), self.a(2), self.a(3))); return self.c["junk"]
    def h_isp_printf(self, e):
        f = self.cstr(self.a(1)); raw = [self.a(2), self.a(3)] + [self.stk(i) for i in range(4)]
        args = [self.cstr(v) if t == b"s" else v for t, v in zip(CONV.findall(f if isinstance(f, bytes) else b""), raw)]
        self.log.append(("isp_printf", self.a(0), f, tuple(args))); return self.c["junk"]
    def h_dma_alloc_from_coherent(self, e):
        self.log.append(("from_coherent", self.a(0), self.a(1)))
        if self.c["fromcoh"] is None: return 0
        e.write(self.a(3), struct.pack("<I", self.c["fromcoh"])); e.write(self.a(2), struct.pack("<I", self.c["handle"])); return 1
    def h_ops_alloc(self, e):
        self.log.append(("ops_alloc", self.a(0), self.a(1), self.a(3), self.stk(0)))
        if self.c["allocret"]: e.write(self.a(2), struct.pack("<I", self.c["handle"] ^ 0x5a5a))
        return self.c["allocret"]

    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []
        b = self.b = {k: e.alloc(n) for k, n in SZ.items()}
        for k in SZ: e.write(b[k], c[k])
        w = lambda blk, off, v: e.write(b[blk] + off, struct.pack("<I", v & M))
        w("pad", 0, b["sd"]); w("pad", 32, b["ivdc2"] if c["split"] else b["ivdc"])
        w("sd", 4, b["dev"]); w("sd", 268, b["ivdc"])
        w("ivdc", 272, b["regs"]); w("ivdc2", 272, b["regs"])
        w("dev", 292, b["ops"] if c["devops"] else 0)
        w("ops", 0, OPS_ALLOC if c["devalloc"] else 0); w("kops", 0, OPS_ALLOC if c["kalloc"] else 0)
        e.write(self.kops_slot, struct.pack("<I", b["kops"]))
        for n in GLOBALS: e.write(e.symaddr[n], struct.pack("<I", c[n]))
        self.before = {k: e.read(b[k], n) for k, n in SZ.items()}
        r = e.call(FN, b["pad"], c["event"], b["data"])
        return (r.stop, None if r.stop else e.get_reg(UC_MIPS_REG_V0), tuple(self.log)) + tuple(e.read(b[k], n) for k, n in SZ.items()) + \
               tuple(struct.unpack("<I", e.read(e.symaddr[n], 4))[0] for n in GLOBALS) + (e.get_reg(UC_MIPS_REG_SP),)


NAMES = ("stop", "ret", "calls") + tuple(SZ) + GLOBALS + ("sp",)


def gen(rnd):
    ch = rnd.choice; r32 = lambda: rnd.getrandbits(32)
    c = {k: bytearray(rnd.randbytes(n)) for k, n in SZ.items()}
    dim = lambda: ch([1, 16, 255, 256, 257, 640, 1280, 1920, 2304, 2560, 3072, 3073, 3840, 4095, 4096, 5000, rnd.randrange(1, 0x10000), r32() | 1])
    struct.pack_into("<II", c["data"], 4, dim(), dim())
    for k in ("ivdc", "ivdc2"):
        struct.pack_into("<II", c[k], 320, ch([1, 255, 256, 640, 1920, 2560, 3072, 3073, 3840, rnd.randrange(1, 8192), rnd.randrange(1, 0x20000)]), ch([0, 1, 4, 360, 1080, 2160, rnd.randrange(0x10000), r32()]))
        struct.pack_into("<I", c[k], 496, ch([0, 0, 0x81234000, r32()]))
    c["pad"][5] = ch([0, 1, 1, 2, 2, 2, rnd.randrange(256)])
    struct.pack_into("<I", c["regs"], 0x24, ch([r32(), r32() & ~0x700, 0, 0x700, 0x100]))
    c = {k: bytes(v) for k, v in c.items()}
    ev = ch([0x3000001, 0x3000002, 0x3000002, 0x3000003, 0x3000004, 0x3000005, 0x3000006, 0x3000007, 0x3000007, 0x3000007, 0x3000007, 0x3000008, 0x3000008,
             ch([0x3000000, 0x3000009, 0x300000a, 0, 0x2000003, 0x4000003, 0xffffffff, r32()])])
    c.update(event=ev, split=ch([0, 0, 1]), sendret=ch([0, 0, 0, M - 514, M - 21, 1, M, M - 515, M - 513, r32()]), junk=r32(),
             devops=ch([0, 1]), devalloc=ch([0, 1, 1, 1]), kalloc=ch([0, 1, 1, 1]),
             fromcoh=ch([None, None, None, 0, 0x80a00000, r32()]), handle=r32(), allocret=ch([0, 0x80b00000, 0x80b00000, r32() | 1]),
             ivdc_threshold_line=ch([0, 0, 1, 540, r32()]), ivdc_mem_line=ch([0, 0, 1, 2, 3, 270, 1080, 3839, 3840, 3841, 7680, 7681, 7682, 8000, 0x7fffffff, 0x80000000, M, r32()]),
             direct_mode=ch([0, 1, 1, 2, 2, 3, 3, 4, 4, 5, M, 0x80000001, r32()]), ivdc_mem_paddr=ch([0, 0, 0, 0x06000000, r32() | 1]))
    return c


def compare(V, O, c):
    rv = V.run(c); ro = O.run(c)
    if c["event"] == 0x3000007 and c["pad"][5]:
        # beyond vendor (openimp #2160): a wrong direct_mode is refused before the buffer is taken, a buffer of an
        # earlier REQBUFS is freed first
        blk = "ivdc2" if c["split"] else "ivdc"; iv = c[blk]; sm = c["direct_mode"]
        width, = struct.unpack_from("<I", iv, 320); va, = struct.unpack_from("<I", iv, BUF_VADDR)
        if width <= 3072 and not 1 <= sm <= 4:
            same = all(ro[NAMES.index(k)] == O.before[k] for k in SZ)
            ok = ro[0] is None and ro[1] == M - 21 and same and [x[0] for x in ro[2]] == ["isp_printf"] and rv[1] in (M - 21, M - 11)
            return ([] if ok else ["ret"]), rv, ro
        if va and not c["ivdc_mem_paddr"]:
            pre = ("dma_free", O.b["dev"], struct.unpack_from("<I", iv, BUF_SIZE)[0], va, struct.unpack_from("<I", iv, BUF_PADDR)[0])
            if not ro[2] or ro[2][0] != pre: return ["calls"], rv, ro
            ro = ro[:2] + (ro[2][1:],) + ro[3:]
    if rv[0] is not None: sys.exit("oracle: the vendor function stopped: %s (event %#x)" % (rv[0], c["event"]))
    return [NAMES[i] for i in range(len(rv)) if rv[i] != ro[i]], rv, ro


def show(n, c, d, rv, ro):
    x = {}
    for name in d:
        i = NAMES.index(name); p, q = rv[i], ro[i]
        if isinstance(p, bytes):
            k = next(k for k in range(0, len(p), 4) if p[k:k + 4] != q[k:k + 4]); x[name] = "+%#x vendor %s ours %s" % (k, p[k:k + 4][::-1].hex(), q[k:k + 4][::-1].hex())
        elif isinstance(p, tuple) and isinstance(q, tuple):
            k = next((k for k in range(min(len(p), len(q))) if p[k] != q[k]), min(len(p), len(q))); x[name] = "call %d of %d/%d: vendor %s ours %s" % (k, len(p), len(q), str(p[k:k + 1])[:200], str(q[k:k + 1])[:200])
        else: x[name] = "vendor %s ours %s" % (p, q)
    print("case %d event=%#x type=%d mode=%#x differs: %s" % (n, c["event"], c["pad"][5], c["direct_mode"], x))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor); O = Side(a.ours)
    VA = V.e.symaddr[FN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    cases = [gen(rnd) for _ in range(a.n)]; bad = 0; byev = {}
    for n, c in enumerate(cases):
        d, rv, ro = compare(V, O, c)
        if d:
            bad += 1; byev[c["event"]] = byev.get(c["event"], 0) + 1
            if bad <= 6: show(n, c, d, rv, ro)
    miss = sorted(set(range(VA, VA + size, 4)) - seen)
    print("oracle_t41_ivdc_pad_event: %d cases, %d mismatches (by event %s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%#x:%d" % kv for kv in sorted(byev.items())) or "-", len(seen), size // 4, " ".join("+%x" % (x - VA) for x in miss[:16]) or "-"))
    if bad: sys.exit(1)
    if a.mutate:
        def differs():
            return any(V.run(c) != O.run(c) for c in cases[:1200])
        if not report(FN, mutate_run(O.e, FN, a.mutate, rnd, differs)): sys.exit(2)
    sys.exit(0)


if __name__ == "__main__":
    main()
