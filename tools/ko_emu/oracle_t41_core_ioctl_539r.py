#!/usr/bin/env python3
"""oracle_t41_core_ioctl_539r.py VENDOR_T41_KO OUR_T41_O [--n 600] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_core_ops_ioctl (tx-isp-t41.ko, the ISP core's handler for the 0x010000xx events and their fan-out
to the 16 child widgets) against ours (tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in
Unicorn (openimp #539).
State per case: a subdev with its ops tables, the core with channel array, input slots and tuning table, an event
argument, and 16 child slots (empty, or a child whose ops tables and callbacks are partly missing), commands
0x01000000..0x0100000c and a few others.  Callbacks (core init, sensor sync, child init / sync / ioctl) and the
callees (ispcore_frame_channel_s_fmt, tisp_sync_ivdc_state, ispcore_s_wdr_en, tisp_ae_get_fps,
tx_isp_send_event_to_remote) are trapped on both sides, logged with their arguments and answered with the same
values (0, -515, other errors).
Compared: the return value, the ordered call log, and every byte of the data region after the call.
Known and intended differences, handled by the harness:
- event 0x01000003: the vendor's argument is {pointer to the channel index, pointer to the format}, ours (and its
  only sender, the VIC raw path) {index, format}; each side gets its layout, the format block is compared.
- event 0x0100000a stores the address of ispcore_frame_channel1_debug_qbuf: each side's own symbol address.
- event 0x0100000b: only words 2, 3, 6, 7 of the frame event are compared (the vendor leaves the others unset);
  ours also wakes the frame-done waiters (isp_frame_done_wakeup, not in the vendor at this place) and counts in its
  own counter.
- a NULL / error-pointer subdev (the vendor dereferences it or returns -19), core or child pointers outside kernel
  memory (ours skips them with a note).
Coverage: all vendor instructions of the function must have run except the ones only a NULL subdev reaches (SKIP).
--mutate K (1..6): OUR side gets a changed input or callee answer the function must honour; every mutant must show
mismatches.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0

FN = "ispcore_core_ops_ioctl"; KVA = 0x81000000; KSZ = 0x6000; CBVA = 0x82000000; M = 0xffffffff
SD, OPS, COPS, SOPS, CORE, CH, DBG, TUN, ARG, CHILD = 0, 0x400, 0x500, 0x580, 0x800, 0x1000, 0x2000, 0x2400, 0x3000, 0x3400
CALLEES = (("ispcore_frame_channel_s_fmt.isra.2", "ispcore_frame_channel_s_fmt_isra_2"), ("tisp_sync_ivdc_state",) * 2, ("ispcore_s_wdr_en",) * 2,
           ("tisp_ae_get_fps",) * 2, ("tx_isp_send_event_to_remote",) * 2)
CBS = ("core_init", "core_sync", "child_init", "child_sync", "child_ioctl")
ENOIOCTLCMD = -515 & M


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(CBVA & 0x1fffffff, 0x1000)
        for k, n in enumerate(CBS): e.stubname[CBVA + 0x10 * k] = n; e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        for pair in CALLEES:
            n = pair[0 if vendor else 1]
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
            e.stubname[e.symaddr[n]] = n; e.hle[n] = (lambda c: lambda e_: self.trap(c))(pair[1])
        for n in ("isp_printf", "printk", "isp_frame_done_wakeup"):
            e.hle[n] = lambda e_: 0
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.dbg = e.symaddr["ispcore_frame_channel1_debug_qbuf"]
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def trap(self, name):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]; k = len(self.log)
        if name == "tisp_ae_get_fps":
            e.write(a[1], struct.pack("<2I", 0x11110000 + k, 0x22220000 + k)); self.log.append((name, a[0])); return 0
        if name == "tx_isp_send_event_to_remote":
            w = struct.unpack("<10I", e.read(a[2], 40)); self.log.append((name, a[0], a[1], w[2], w[3], w[6], w[7]))
        elif name == "ispcore_frame_channel_s_fmt_isra_2": self.log.append((name, a[0], self.fmt_rel(a[1])))
        elif name in ("core_init", "core_sync", "child_init", "child_sync"): self.log.append((name, a[0], a[1]))
        elif name == "child_ioctl": self.log.append((name, a[0], a[1], a[2]))
        else: self.log.append((name, a[0], a[1]))
        r = self.c["rets"]; return r[k % len(r)]
    def fmt_rel(self, a): return a - (KVA + ARG + (0x90 if self.vendor else 4))
    def run(self, c, mem=None, rets=None):
        e = self.e; self.c = dict(c, rets=rets or c["rets"]); self.log = []; m = bytearray(mem or c["mem"])
        if c["cmd"] == 0x01000003:                   # each side's argument layout; the format block is random either way
            fmt = bytes(m[ARG + 0x90:ARG + 0x90 + 116]); idx = m[ARG + 0x80:ARG + 0x84]
            if self.vendor: m[ARG:ARG + 8] = struct.pack("<2I", KVA + ARG + 0x80, KVA + ARG + 0x90)
            else: m[ARG:ARG + 4] = idx; m[ARG + 4:ARG + 120] = fmt
        e.write(KVA, bytes(m))
        r = e.call(FN, KVA + SD, c["cmd"], KVA + ARG); out = bytearray(e.read(KVA, KSZ))
        fmt = bytes(out[ARG + 0x90:ARG + 0x90 + 116]) if self.vendor or c["cmd"] != 0x01000003 else bytes(out[ARG + 4:ARG + 120])
        out[ARG:ARG + 0x200] = bytes(0x200)
        w = struct.unpack("<I", out[DBG + 16:DBG + 20])[0]
        if w == self.dbg: out[DBG + 16:DBG + 20] = b"DBGQ"
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), fmt, bytes(out))


def gen(rnd, n):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    cb = lambda k: CBVA + 0x10 * k
    cmd = 0x01000000 + n % 13 if rnd.random() < 0.92 else ch([0x02000000, 0x0100000d, 0x00ffffff, 0x01000100])
    w(SD + 0xfc, KVA + OPS); w(SD + 0x10c, KVA + CORE)
    w(OPS, ch([KVA + COPS] * 5 + [0])); w(OPS + 0xc, ch([KVA + SOPS] * 5 + [0]))
    w(COPS + 4, ch([cb(0)] * 5 + [0])); w(SOPS + 4, ch([cb(1)] * 5 + [0]))
    w(CORE + 0x1ac, KVA + CH); w(CORE + 0x230, KVA + TUN); w(CH + 0x1bc, KVA + DBG); w(CH + 0x16c, KVA + CH + 0x300)
    for k in range(16):
        c0 = CHILD + k * 0x200; kind = ch([0, 0, 1, 1, 1, 2, 3, 4, 5, 6])
        w(SD + 0x3c + 4 * k, KVA + c0 if kind else 0)
        w(c0 + 0xfc, KVA + c0 + 0x100)
        w(c0 + 0x100, 0 if kind == 2 else KVA + c0 + 0x140); w(c0 + 0x10c, 0 if kind == 3 else KVA + c0 + 0x180)
        w(c0 + 0x144, 0 if kind == 4 else cb(2)); w(c0 + 0x160, 0 if kind == 5 else cb(4)); w(c0 + 0x184, 0 if kind == 6 else cb(3))
    if cmd == 0x01000003: w(ARG + 0x80, rnd.randrange(3))
    elif cmd == 0x01000005:
        for i in range(3): w(ARG + 16 * i, ch([0, 1, 2, 3, 4, 5, 6]))
    elif cmd == 0x01000007: w(ARG, ch([0, 0, 1, rnd.getrandbits(32)])); w(ARG + 4, KVA + ARG + 0x40)
    elif cmd == 0x01000009: w(ARG, rnd.randrange(4))
    elif cmd == 0x0100000b: w(ARG, ch([0, 1, rnd.getrandbits(32), rnd.getrandbits(32)]))
    bad = ch([-22 & M, -1 & M, -19 & M, 5]); rets = ch([[0], [0], [0], [0, 0, ENOIOCTLCMD], [ENOIOCTLCMD], [0, 0, 0, bad], [bad], [0, ENOIOCTLCMD, 0, 0, 0, 0, 0, bad]])
    return {"cmd": cmd, "mem": bytes(mem), "rets": rets}


def mutated(c, k):
    """(mem, rets) for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); cmd = c["cmd"]; r = c["rets"]
    if k == 1 and cmd == 0x01000009: m[ARG + 8] ^= 0x5a
    elif k == 2 and cmd == 0x01000005: m[ARG:ARG + 4] = struct.pack("<I", 7 if m[ARG] < 3 else 1)
    elif k == 3 and cmd == 0x0100000b and struct.unpack("<I", m[ARG:ARG + 4])[0]: m[ARG + 4] ^= 0x5a
    elif k == 4 and cmd == 0x01000003: m[CH + 4] ^= 0x5a; m[CH + 232 + 4] ^= 0x5a; m[CH + 464 + 4] ^= 0x5a
    elif k == 5 and cmd == 0x01000000 and r == [0]: r = [-22 & M]
    elif k == 6 and cmd == 0x01000007 and not struct.unpack("<I", m[ARG:ARG + 4])[0]: m[ARG + 0x40] ^= 0x5a
    else: return None
    return bytes(m), r


# vendor instructions only a NULL subdev reaches: its entry with the second jump table (+0x49c..) and that table's targets
SKIP = set(range(0x49c, 0x4c8, 4)) | {0x120, 0x124, 0x1a4, 0x1a8, 0x1ac, 0x270, 0x294, 0x2b4, 0x2b8, 0x2bc, 0x358, 0x35c, 0x360,
                                      0x398, 0x39c, 0x3a0, 0x418, 0x41c, 0x420, 0x424}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd, n); mem = rets = None
        if a.mutate:
            mu = mutated(c, a.mutate)
            if mu is None: continue
            mem, rets = mu
        rv = V.run(c); ro = O.run(c, mem, rets); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d (cmd %#x): %s" % (n, c["cmd"], rv[0]))
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), rv[2][k:k + 1], ro[2][k:k + 1])); kinds["calls"] = kinds.get("calls", 0) + 1
            if rv[3] != ro[3]: d.append("format block differs"); kinds["fmt"] = kinds.get("fmt", 0) + 1
            if rv[4] != ro[4]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[4][i] != ro[4][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x: vendor %#x ours %#x" % (len(offs), offs[0], struct.unpack("<I", rv[4][offs[0]:offs[0] + 4])[0], struct.unpack("<I", ro[4][offs[0]:offs[0] + 4])[0]))
            if bad <= a.show and not a.mutate: print("case %d cmd %#x rets %s: %s" % (n, c["cmd"], [hex(x) for x in c["rets"]], "; ".join(d)[:420]))
    if a.mutate:
        print("oracle_t41_core_ioctl_539r: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    miss = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen); left = [x for x in miss if x not in SKIP]
    print("oracle_t41_core_ioctl_539r: %d cases, %d mismatches (%s); vendor insns run %d/%d, %d NULL-subdev only; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, len(miss) - len(left), " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
