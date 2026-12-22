#!/usr/bin/env python3
"""oracle_t40_ae_algo_open_539.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 40]

T40 tx_isp_set_ae_algo_open (the custom AE library registers itself): the vendor tx-isp-t40.ko 0x12118
(tx_isp_set_ae_algo_open.isra.28) against ours (OUR_T40_O from tests/t40_recovered_o.sh --noinline) in Unicorn
(openimp #539).  Random 136-byte user block (version word right or wrong), random ISP core object and sensor
attribute block, WDR flag on / off, planned copy_from_user / copy_to_user failures and register values.
Compared: return value and the ordered log of copy_from_user (length), tisp_ae_algo_init (channel, 1, the 136
bytes), tisp_math_exp2 (arguments), system_reg_read (address), copy_to_user (the 136 bytes, length), isp_printf
(rendered line); ae_info_mine[channel] is set after a successful open on both sides.
Coverage: every vendor instruction runs.  Nothing of the vendor module is stored here.

Differences on purpose (ours, review H1 of 2026-11-03):
  - a channel word >= 2 is refused with -1 before anything is touched ("refused" cases, ours only; the stock
    function indexes unchecked);
  - the info block and the completion are set up under t40_algo_mutex before tisp_ae_algo_init, the stock function
    allocates and initialises its wait queue afterwards; allocation and locking calls are not compared;
  - the core object comes from g_ispcore[0] when that holds a kernel pointer (0 here, so dev + 268 is used as in the
    stock function); regtrace_is_kernel_ptr answers 1 for every non-NULL address here (the emulator heap is not in
    kernel space).
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff; USER = 0x12340000; MAGIC = 0x336ac
u32 = lambda *v: struct.pack("<%dI" % len(v), *[x & M for x in v])
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcsp%])")
VFN = "tx_isp_set_ae_algo_open.isra.28"; OFN = "tx_isp_set_ae_algo_open_isra_28"


class Side:
    def __init__(self, path, ours):
        self.e = e = KoEmu(path, max_insns=400_000); self.ours = ours; self.log = []
        def put(name, h):
            e.hle[name] = h
            if name in e.symaddr: e.stubname[e.symaddr[name]] = name
        v1 = lambda: e.get_reg(UC_MIPS_REG_V1); a = self.a
        def cfu(_):
            self.log.append(("copy_from_user", a(1), a(2)))
            if self.c["from_fail"]: return (self.c["from_fail"], v1())
            e.write(a(0), self.c["user"][:a(2)]); return (0, v1())
        def ctu(_): self.log.append(("copy_to_user", a(0), e.read(a(1), min(a(2), 256)), a(2))); return (self.c["to_fail"], v1())
        def init(_): self.log.append(("tisp_ae_algo_init", a(0), a(1), e.read(a(2), 136))); return (0x5151, v1())
        def exp2(_): self.log.append(("tisp_math_exp2", a(0), a(1), a(2))); return ((a(0) * 2654435761 + 12345) & M, v1())
        def rd(_): self.log.append(("system_reg_read", a(0))); return (self.vals.pop(0), v1())
        def alloc(_): return (e.alloc(2048), v1())
        put("private_copy_from_user", cfu); put("private_copy_to_user", ctu); put("tisp_ae_algo_init", init)
        put("tisp_math_exp2", exp2); put("system_reg_read", rd); put("isp_printf", self.h_print)
        for name in ("kmem_cache_alloc", "kmem_cache_alloc_trace", "__kmalloc", "private_kmalloc"): put(name, alloc)
        for name in ("__init_waitqueue_head", "mutex_lock", "mutex_unlock", "private_mutex_lock", "private_mutex_unlock",
                     "t40_algo_comp_arm_locked", "printk", "t40_printk"): put(name, lambda _: (0, v1()))
        if ours: put("regtrace_is_kernel_ptr", lambda _: (1 if a(0) else 0, v1()))
    def a(self, n): return self.e.get_reg((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)[n])
    def cstr(self, a):
        try: return self.e.read(a, 160).split(b"\0")[0].decode("latin1")
        except Exception: return "<bad address %#x>" % a
    def h_print(self, _):                     # the rendered line: what reaches the kernel log
        e = self.e; reg = [self.a(k) for k in range(4)] + list(struct.unpack("<8I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 32))); it = iter(reg[2:])
        def conv(m):
            t = m.group(1)
            if t == "%": return "%"
            v = next(it)
            return self.cstr(v) if t == "s" else str(v)
        self.log.append(("isp_printf", reg[0], SPEC.sub(conv, self.cstr(reg[1])))); return (0x7777, e.get_reg(UC_MIPS_REG_V1))
    def run(self, c):
        e = self.e; e.heap_reset(); self.c = c; self.log = []; self.vals = list(c["vals"])
        core = e.alloc(1024, c["core"]); attrs = [e.alloc(512, b) for b in c["attr"]]
        for k in range(2): e.write(core + 368 + 96 * k, u32(attrs[k]))
        for k in range(2): e.write(core + (k + 182) * 4 + 4, u32(c["wdr"][k]))
        dev = e.alloc(512, c["dev"]); e.write(dev + 268, u32(core))
        e.write(e.symaddr["ae_info_mine"], u32(0, 0))
        if self.ours: e.write(e.symaddr["g_ispcore"], u32(0))
        r = e.call(OFN if self.ours else VFN, dev, USER)
        v0 = e.get_reg(UC_MIPS_REG_V0) if r.stop is None else None
        info = struct.unpack("<2I", e.read(e.symaddr["ae_info_mine"], 8))
        return (r.stop, v0, tuple(self.log), tuple(bool(x) for x in info))


def gen(rnd):
    ch = rnd.choice; user = bytearray(rnd.randbytes(136)); chan = ch([0, 1])
    user[0:4] = u32(ch([MAGIC] * 8 + [MAGIC + 1, rnd.randrange(1 << 32)])); user[4:8] = u32(chan); refused = 0
    if ch([0] * 11 + [1]): user[0:4] = u32(MAGIC); user[4:8] = u32(ch([2, 3, 255, M, rnd.randrange(2, 1 << 32)])); refused = 1
    return {"user": bytes(user), "core": rnd.randbytes(1024), "attr": [rnd.randbytes(512), rnd.randbytes(512)], "dev": rnd.randbytes(512),
            "wdr": [ch([0, 1, rnd.randrange(1 << 32)]) for _ in range(2)], "vals": [rnd.randrange(1 << 32) for _ in range(4)],
            "from_fail": ch([0] * 9 + [136]), "to_fail": ch([0] * 9 + [ch([1, 136])]), "refused": refused}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=40)
    a = ap.parse_args(); V = Side(a.vendor, 0); O = Side(a.ours, 1)
    VA = V.e.symaddr[VFN]; size = [s["st_size"] for s in V.e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == VFN][0]
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad), None, VA, VA + size - 1)
    rnd = random.Random(a.seed); bad = 0; refused = 0; names = ("stop", "return value", "log", "ae_info_mine")
    for k in range(a.n):
        c = gen(rnd)
        if c["refused"] and not c["from_fail"]:
            refused += 1; ro = O.run(c)
            if ro[:2] != (None, M) or [x[0] for x in ro[2]] != ["copy_from_user"] or ro[3] != (False, False):
                bad += 1; print("MISMATCH case %d: refused channel gave %s %s %s" % (k, ro[0], ro[1], [x[0] for x in ro[2]]))
            continue
        rv = V.run(c); ro = O.run(c)
        if rv != ro:
            bad += 1
            if bad <= 3:
                print("MISMATCH case %d: %s" % (k, ", ".join(n for n, x, y in zip(names, rv, ro) if x != y)))
                print("  stop/return/info vendor %s %s %s ours %s %s %s" % (rv[0], rv[1], rv[3], ro[0], ro[1], ro[3]))
                for j in range(max(len(rv[2]), len(ro[2]))):
                    p = rv[2][j] if j < len(rv[2]) else None; q = ro[2][j] if j < len(ro[2]) else None
                    if p != q:
                        print("  log[%d] vendor %s\n         ours   %s" % (j, str(p)[:300], str(q)[:300]))
                        if p and q and p[0] == q[0] == "copy_to_user": print("  bytes differ at %s" % [i for i in range(136) if p[2][i] != q[2][i]])
                        break
    n = size // 4; cov = len(seen)
    if cov != n: print("vendor instructions not run: %s" % " ".join("%#x" % (x - VA) for x in range(VA, VA + size, 4) if x not in seen))
    print("tx_isp_set_ae_algo_open: %d cases (%d refused), %d mismatches, vendor instructions run %d/%d" % (a.n, refused, bad, cov, n))
    ok = bad == 0 and cov == n and a.n >= 300
    print("RESULT: %s" % ("PASS" if ok else "FAIL")); sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
