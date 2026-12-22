#!/usr/bin/env python3
"""oracle_t41_small_539ae.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

Three small T41 subdev operations of the vendor tx-isp-t41.ko against ours (tx_isp_t41_recovered.o built with the
Kbuild flags plus -fno-inline) in Unicorn (openimp #539, #1757):
  tx_isp_vic_activate_subdev (0x2c8c), vic_sensor_ops_sync_sensor_attr (0x2ecc), csi_sensor_ops_sync_sensor_attr (0x7584).
State per case: a subdev whose +0x10c holds the VIC device (valid, NULL or an error pointer), the VIC state word
+0x184 (0..3 or random), a video/sensor attribute block of 96 bytes with its info pointer at +56 and the sensor
id 0..2 at info+84, random content everywhere else.  The subdev argument is also NULL or an error pointer, the
attribute argument also NULL (the sync functions then clear slot 0).
private_mutex_lock / private_mutex_unlock (logged with their argument and the state word at that moment) and
isp_printf (level logged) are trapped; memcpy / memset run as Python helpers on both sides.
Compared: the return value, the trap log and every byte of the data region after the call.
Ours on purpose, not generated: a NULL / error info pointer and a sensor id above 2 (ours -EINVAL, the vendor
dereferences / writes behind the three slots).  Our t41_note trace lines are not compared.
Coverage: every vendor instruction of the three functions must run.
--mutate K (1..6): OUR side gets a changed input; every mutant must show mismatches.  A mutant is judged by what
the function did (return, log, bytes it changed), not by its changed input.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_V1

FNS = ("tx_isp_vic_activate_subdev", "vic_sensor_ops_sync_sensor_attr", "csi_sensor_ops_sync_sensor_attr")
KVA = 0x81000000; KSZ = 0x2000; M = 0xffffffff
SD, VIC, VIDEO, INFO = 0, 0x400, 0x1000, 0x1400      # the CSI device is the subdev argument itself
SD_PRIV, VIC_STATE, VIC_LOCK, SLOTS, SLOT_BYTES, SLOT_SET, V_INFO, INFO_ID = 0x10c, 0x184, 0x194, 276, 96, 372, 56, 84
LOGGED = ("private_mutex_lock", "private_mutex_unlock", "isp_printf")
QUIET = ("t41_note", "printk")
ERRP = 0xfffff001


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=200_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        hl = {n: (lambda c: lambda e_: (self.trap(c), e_.get_reg(UC_MIPS_REG_V1)))(n) for n in LOGGED + QUIET}
        hl["memcpy"] = lambda e_: (self.copy(), e_.get_reg(UC_MIPS_REG_V1)); hl["memset"] = lambda e_: (self.fill(), e_.get_reg(UC_MIPS_REG_V1))
        for n, h in hl.items():
            e.hle[n] = h
            for k, ad in e.symaddr.items():
                if k == n or k.startswith(n + "@"): e.stubname[ad] = n
        self.span = {}; self.seen = set(); sym = {s.name: s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name in FNS}
        for f in FNS:
            va = e.symaddr[f]; self.span[f] = (va, sym[f]); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, va, va + sym[f] - 1)
    def copy(self):
        e = self.e; d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return d
    def fill(self):
        e = self.e; d, c, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, bytes([c & 255]) * n); return d
    def trap(self, name):
        e = self.e
        if name in QUIET: return 0
        self.log.append((name, e.get_reg(UC_MIPS_REG_A0), e.read(KVA + VIC + VIC_STATE, 4))); return 0
    def run(self, c, mem=None):
        e = self.e; self.log = []; m = mem or c["mem"]; e.write(KVA, m)
        r = e.call(c["fn"], *c["args"])
        return (r.stop, e.get_reg(UC_MIPS_REG_V0) if r.stop is None else 0, tuple(self.log), e.read(KVA, KSZ)), m


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    fn = FNS[n % 3]; sd = ch([KVA + SD] * 12 + [0, ERRP]); priv = ch([KVA + VIC] * 8 + [0, ERRP]); w(SD + SD_PRIV, priv)
    w(VIC + VIC_STATE, ch([1, 1, 1, 0, 2, 3, rnd.getrandbits(32)]))
    w(VIDEO + V_INFO, KVA + INFO); mem[INFO + INFO_ID:INFO + INFO_ID + 2] = struct.pack("<H", rnd.randrange(3))
    video = ch([KVA + VIDEO] * 4 + [0])
    return {"mem": bytes(mem), "fn": fn, "args": (sd,) if fn == FNS[0] else (sd, video), "sd": sd, "priv": priv, "video": video}


def mutated(c, k):
    m = bytearray(c["mem"]); u = lambda off: struct.unpack("<I", m[off:off + 4])[0]; w = lambda off, v: m.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    f = FNS.index(c["fn"]); ok = c["sd"] == KVA + SD; vic = ok and c["priv"] == KVA + VIC
    if k == 1 and f == 0 and vic and u(VIC + VIC_STATE) == 1: w(VIC + VIC_STATE, 3); return bytes(m)
    if k == 2 and f == 0 and vic and u(VIC + VIC_STATE) != 1: w(VIC + VIC_STATE, 1); return bytes(m)
    if k == 3 and f == 0 and vic: w(SD + SD_PRIV, 0); return bytes(m)
    if k == 4 and f == 1 and vic and c["video"]: m[INFO + INFO_ID] = (m[INFO + INFO_ID] + 1) % 3; return bytes(m)
    if k == 5 and f == 1 and vic: w(SD + SD_PRIV, ERRP); return bytes(m)
    if k == 6 and f == 2 and ok and c["video"]: m[INFO + INFO_ID] = (m[INFO + INFO_ID] + 1) % 3; return bytes(m)
    return None


def delta(before, after):
    return tuple((i, after[i]) for i in range(len(after)) if after[i] != before[i])


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = ran = 0; per = {f: 0 for f in FNS}
    for n in range(a.n):
        c = gen(rnd, n); mem = None
        if a.mutate:
            mem = mutated(c, a.mutate)
            if mem is None: continue
        (rv, bv), (ro, bo) = V.run(c), O.run(c, mem); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d (%s): %s" % (n, c["fn"], rv[0]))
        if a.mutate: rv = rv[:-1] + (delta(bv, rv[-1]),); ro = ro[:-1] + (delta(bo, ro[-1]),)
        if rv != ro:
            bad += 1; per[c["fn"]] += 1
            if bad <= a.show and not a.mutate:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]})
                print("case %d %s sd %#x priv %#x video %#x: stop %s return vendor %#x ours %#x; traps %d/%d; %d words differ%s" % (
                      n, c["fn"], c["sd"], c["priv"], c["video"], ro[0], rv[1], ro[1], len(rv[2]), len(ro[2]), len(offs),
                      (": " + " ".join("+%#x" % x for x in offs[:6])) if offs else ""))
    if a.mutate:
        print("oracle_t41_small_539ae: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = []; total = 0
    for f in FNS:
        va, size = V.span[f]; total += size // 4; miss += ["%s+%x" % (f[:12], x - va) for x in range(va, va + size, 4) if x not in V.seen]
    print("oracle_t41_small_539ae: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%d" % per[f] for f in FNS), total - len(miss), total, " ".join(miss[:24]) or "-"))
    sys.exit(1 if bad or miss else 0)


if __name__ == "__main__":
    main()
