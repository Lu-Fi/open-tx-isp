#!/usr/bin/env python3
"""oracle_t41_gpio_1717.py VENDOR_T41_KO OUR_T41_O [--n 2000] [--seed 1717]

openimp #1717: frame-synchronous GPIO switching of the T41 ISP module, the vendor (tx-isp-t41.ko a7149dfe) against
ours (OUR_T41_O = tx_isp_t41_recovered.o, tests/t41_recovered_o.sh) in Unicorn, KSEG0 pointers.
  ISR:   isp_vic_interrupt_service_routine(sd, irq) with VIC status bits 0..3 only (frame done, counters) and the
         frame-done GPIO step (vendor 0x4cd4..0x4d54): table u16 vic + 0x3d4 [0..9] GPIO (0xff ends), [10..19] level,
         armed by vic + 0x400.  Compared: return value, call log (GPIO, level, printf), sd / vic / register blocks.
         Beyond vendor (openimp #2747, docs/BEYOND_VENDOR.md): no unmasked status bit at all: stock returns 1, ours must
         return 0; only the return value of that case, counted.
  ioctl: tx_isp_unlocked_ioctl(file, 0xc004548e / 0xc004548f, arg) (vendor 0x147f8 / 0x16128): 42 bytes copied
         from user space, sd = *(*(file + 136) + 48), sd->notify (+128)(sd, 0x100000c / 0x100000d, buf).  Compared:
         return value ($v0), call log (copy, notify with the 42 bytes, printf with the strings).
private_gpio_direction_output / private_copy_from_user / isp_printf / private_complete and the notify target are
logged stubs.  Coverage: share of the vendor instructions run in the two GPIO ranges.  Nothing of the vendor module
is stored here.
"""
import argparse, copy, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V1, UC_MIPS_REG_SP

M = 0xffffffff
LOW, KS0, WIN = 0x01000000, 0x81000000, 0x20000
ISR, IOC = "isp_vic_interrupt_service_routine", "tx_isp_unlocked_ioctl"
RANGES = ((0x4cd4, 0x4d58), (0x147f8, 0x14838), (0x160f8, 0x16188))   # vendor GPIO code (a7149dfe)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & M for w in ws])


class Side:
    def __init__(self, path):
        self.e = e = KoEmu(path, max_insns=400_000); self.log = []
        e.uc.mem_map(LOW, WIN)
        for n, f in (("isp_printf", self.h_print), ("private_gpio_direction_output", self.h_gpio),
                     ("private_copy_from_user", self.h_copy), ("private_complete", self.h_complete),
                     ("tx_isp_notify", self.h_notify), ("printk", self.h_nop)):
            e.hle[n] = f
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        for g in (ISR, IOC, "tx_isp_notify", "globe_wait_attr"):
            if g not in e.symaddr: sys.exit("%s: no symbol %s" % (path, g))
        self.gwa = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == "globe_wait_attr"][0]

    def g(self, r): return self.e.get_reg(r)
    def r(self, v): return (v & M, self.g(UC_MIPS_REG_V1))
    def cstr(self, a):
        try: d = self.e.read(a, 80)
        except Exception: return a
        return d[:d.index(b"\0")] if b"\0" in d else d
    def h_nop(self, _): return self.r(0)
    def h_print(self, _):
        st = struct.unpack("<3I", self.e.read(self.g(UC_MIPS_REG_SP) + 16, 12)); f = self.cstr(self.g(UC_MIPS_REG_A1))
        a2 = self.cstr(self.g(UC_MIPS_REG_A2)) if b"%s" in f else self.g(UC_MIPS_REG_A2)
        if f.count(b"%s") > 1: st = (self.cstr(st[0]),) + st[1:2]      # "[%s %d] [%s][%d]": 2nd string on the stack
        self.log.append(("print", self.g(UC_MIPS_REG_A0), f, a2, self.g(UC_MIPS_REG_A3), st))
        return self.r(0)
    def h_gpio(self, _):
        gp, lv = self.g(UC_MIPS_REG_A0), self.g(UC_MIPS_REG_A1); self.log.append(("gpio", gp, lv))
        return self.r(self.c["fail"].get(gp, 0))
    def h_complete(self, _): self.log.append(("complete",)); return self.r(0)
    def h_copy(self, _):
        to, frm, n = self.g(UC_MIPS_REG_A0), self.g(UC_MIPS_REG_A1), self.g(UC_MIPS_REG_A2)
        self.log.append(("copy", frm, n))
        if self.c["cfail"]: return self.r(n)
        self.e.write(to, self.e.read(frm, n)); return self.r(0)
    def h_notify(self, _):
        a0, a1, a2 = self.g(UC_MIPS_REG_A0), self.g(UC_MIPS_REG_A1), self.g(UC_MIPS_REG_A2)
        self.log.append(("notify", a0, a1, self.e.read(a2, 42)))
        return self.r(self.c["nret"])
    def w(self, a, *ws): self.e.write(a, P(list(ws)))
    def rd(self, a, n=1): return struct.unpack("<%dI" % n, self.e.read(a, 4 * n))

    def setup(self, c):
        e = self.e; e.heap_reset(); self.log = []; self.c = c
        e.write(KS0, b"\0" * WIN); e.write(e.symaddr["globe_wait_attr"], b"\0" * self.gwa)

    def run_isr(self, c):
        self.setup(c); e = self.e
        sd, vic, regs = KS0 + 0x1000, KS0 + 0x2000, KS0 + 0x4000
        e.write(sd, P(c["sd"])); self.w(sd + 0x90, c["irqno"]); self.w(sd + 0xe8, regs); self.w(sd + 0x10c, vic)
        e.write(vic, P(c["vic"])); self.w(vic + 0x400, c["sw"]); e.write(vic + 0x3d4, struct.pack("<21H", *c["gi"]))
        e.write(regs, P(c["regs"]))
        r = e.call(ISR, sd, c["irq"])
        return (r.stop, r.v0 & M if hasattr(r, "v0") else None, tuple(self.log), e.read(sd, 0x200), e.read(vic, 0x500),
                e.read(regs, 0x400))

    def run_ioctl(self, c):
        self.setup(c); e = self.e
        f, priv, sd, user = KS0 + 0x1000, KS0 + 0x2000, KS0 + 0x3000, KS0 + 0x5000
        self.w(f + 136, priv); self.w(priv + 48, sd if c["sd_ok"] else 0)
        self.w(sd + 128, e.symaddr["tx_isp_notify"] if c["notify"] else 0)
        e.write(user, bytes(c["ubuf"]))
        r = e.call(IOC, f, c["cmd"], user)
        return (r.stop, r.v0 & M if hasattr(r, "v0") else None, tuple(self.log), e.read(user, 64))


def gen_isr(rnd):
    ch = rnd.choice
    gp = [rnd.randrange(160) for _ in range(10)]
    if rnd.random() < 0.6: gp[rnd.randrange(10)] = 0xff
    lv = [ch([0, 1, 1, 0, 2, 0xffff]) for _ in range(10)]
    fail = {x: ch([-1, -22, -16]) for x in gp if x != 0xff and rnd.random() < 0.08}
    regs = [rnd.randrange(1 << 32) for _ in range(256)]
    regs[0x1e0 // 4] = rnd.randrange(16)
    regs[0x1e8 // 4] = ch([0, 0, 0, rnd.randrange(16)]) | 0xfffffff0
    regs[0x1ec // 4] = M
    irq = rnd.randrange(16, 64)
    return {"irq": irq, "irqno": irq if rnd.random() < 0.93 else irq + 1, "sd": [rnd.randrange(1 << 32) for _ in range(128)],
            "vic": [rnd.randrange(1 << 32) for _ in range(320)], "regs": regs, "sw": ch([0, 1, 1, 1, 2, M]),
            "gi": gp + lv + [rnd.randrange(1 << 16)], "fail": fail}


def gen_ioctl(rnd):
    ch = rnd.choice
    return {"cmd": ch([0xc004548e, 0xc004548f]), "cfail": rnd.random() < 0.1, "sd_ok": rnd.random() < 0.92,
            "notify": rnd.random() < 0.92, "nret": ch([0, 0, 0, -515, -22, 1, -1]), "fail": {},
            "ubuf": [rnd.randrange(256) for _ in range(64)]}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1717)
    a = ap.parse_args()
    V = Side(a.vendor); O = Side(a.ours)
    tb = V.e.symaddr[ISR] - 0x4bd4                                       # .text load address of the vendor module
    if V.e.symaddr[IOC] - tb != 0x144b4: sys.exit("oracle: not the a7149dfe vendor module (%s at %#x)" % (IOC, V.e.symaddr[IOC] - tb))
    seen = set(); V.e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: seen.add(ad - tb), None, tb + RANGES[0][0], tb + RANGES[-1][1])
    rnd = random.Random(a.seed); bad = 0; nosrc = 0; cov = {}
    for n in range(a.n):
        isr = n % 3 != 2
        c = gen_isr(rnd) if isr else gen_ioctl(rnd)
        run = (lambda s, cc: s.run_isr(cc)) if isr else (lambda s, cc: s.run_ioctl(cc))
        rv = run(V, copy.deepcopy(c)); ro = run(O, copy.deepcopy(c))
        if rv[0] is not None: sys.exit("oracle: the vendor code stopped in case %d: %s" % (n, rv[0]))
        k = ("isr" if isr else "ioctl") + ("+err" if any(x[0] == "print" for x in rv[2]) else
                                            "+gpio" if any(x[0] in ("gpio", "notify") for x in rv[2]) else "")
        cov[k] = cov.get(k, 0) + 1
        if isr and c["irq"] == c["irqno"] and not (c["regs"][0x1e0 // 4] & ~c["regs"][0x1e8 // 4] | c["regs"][0x1e4 // 4] & ~c["regs"][0x1ec // 4]) and rv[1] == 1:
            nosrc += 1; rv = (rv[0], 0) + rv[2:]                                # no source: IRQ_NONE on purpose
        if rv != ro:
            bad += 1
            if bad <= 3:
                d = [i for i in range(len(rv)) if rv[i] != ro[i]]
                print("case %d %s differs in %s:\n  vendor %s\n  ours   %s" % (n, "isr" if isr else "ioctl", d,
                      [str(rv[i])[:300] for i in d], [str(ro[i])[:300] for i in d]))
    want = set(ad for lo, hi in RANGES for ad in range(lo, hi, 4))
    miss = sorted(want - seen)
    print("oracle_t41_gpio_1717: %d cases, %d mismatches; without a source (ours 0, stock 1) %d; vendor GPIO insns run %d/%d; never run: %s; coverage %s" % (
        a.n, bad, nosrc, len(want & seen), len(want), " ".join("%x" % x for x in miss[:12]) or "-",
        " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
    sys.exit(1 if bad or not nosrc else 0)


if __name__ == "__main__":
    main()
