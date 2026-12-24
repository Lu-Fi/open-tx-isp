#!/usr/bin/env python3
"""oracle_t41_reqbufs_2143.py VENDOR_T41_KO OUR_T41_NOINL_O [--n 400] [--seed 2143] [--show K]

The REQBUFS branch (cmd 0xc0145453) of the vendor frame_channel_unlocked_ioctl (tx-isp-t41.ko 0x11320, branch
0x114f4..0x118f0) against our frame_channel_unlocked_ioctl -> t41_frame_channel_reqbufs_clean in Unicorn
(openimp #2143).  Each case is a SEQUENCE of 1..4 REQBUFS calls on one channel, so a REQBUFS(n) after an earlier
REQBUFS(m) without REQBUFS(0) is covered: stock frees the old buffers and indexes the new ones from the re-read
count +0x218 (0x116ec / 0x11744), it stores count = allocated (0x117d4).
State: channel (buffer size +0x40, memory +0x48, busy flag +0x250, pending word/block +0x254/+0x258, remote +0x2d8,
channel id +0x2dc), file->private_data (+0x88), the 20-byte user request, direct_mode.
Trapped on both sides: private_kmalloc (same bump heap on both sides), private_kfree, tx_isp_send_event_to_remote
(event code + the word it points to; return value chosen per call), copy_from/to_user (copy, 0), prints.
Compared after every call: return value, the ordered kmalloc / kfree / event log, the channel bytes, the user
request, the heap bytes, g_banks_sum.
A NULL user pointer is generated (both -EINVAL); a user pointer >= 0xfffff001 is not (stock -EINVAL, ours lets
copy_from_user fail with -EFAULT).  Not generated (known, intended differences): failing copy_from/to_user (stock -ENOMEM, ours -EFAULT) and a failing
kmalloc (stock 0x117a4 calls __vb2_queue_free(queue, allocated) on count 0 and leaves count = -allocated; ours frees
the new buffers and keeps count 0).  REQBUFS(0) copies the request back on our side only; the request word is 0
already, so the user bytes are equal (compared).
Coverage: every vendor instruction of the branch except the error prints of those failure paths.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x2000; CH, FILE, UREQ = 0, 0x1000, 0x1800
KH = 0x82000000; KHSZ = 0x80000; CMD = 0xc0145453
LOGGED = ("private_kmalloc", "private_kfree", "tx_isp_send_event_to_remote")
QUIET = ("private_copy_from_user", "private_copy_to_user", "isp_printf", "printk", "t41_note", "__private_spin_lock_irqsave",
         "private_spin_unlock_irqrestore", "t41_heapwatch_mark", "t41_fr")
NULLREQ = bytes(20)        # marker: call with a NULL user pointer
BR = (0x114f4, 0x118f4)   # vendor REQBUFS branch (with the common exit 0x114b8..0x114e8)


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=2_000_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(KH & 0x1fffffff, KHSZ)
        for n in LOGGED + QUIET:
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(n), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(n)
        self.fn = "frame_channel_unlocked_ioctl"; self.seen = set()
        self.va = e.symaddr[self.fn] - 0x11320                                  # vendor: nm address -> emulator address
        if vendor: e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad - self.va), None, self.va + BR[0], self.va + BR[1] - 1)
        self.gb = e.symaddr.get("g_banks_sum")
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def trap(self, name):
        e = self.e; a0, a1, a2 = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
        if name == "private_kmalloc":
            p = self.hp; self.hp += (a0 + 15) & ~15; self.log.append(("kmalloc", a0, a1, p)); return p
        if name == "private_kfree": self.log.append(("kfree", a0)); return 0
        if name == "tx_isp_send_event_to_remote":
            v = struct.unpack("<I", e.read(a2, 4))[0] if a2 else None
            self.log.append(("event", a0, a1, v)); r = self.evret.pop(0) if self.evret and a1 in (0x3000009, 0x3000007) else 0
            return r
        if name in ("private_copy_from_user", "private_copy_to_user"):
            e.write(a0, e.read(a1, a2)); return 0
        return 0
    def run(self, c):
        e = self.e; self.hp = KH; out = []
        e.write(KVA, c["mem"]); e.write(KH, bytes(KHSZ)); e.write(e.symaddr["direct_mode"], struct.pack("<I", c["dm"]))
        if self.gb is not None: e.write(self.gb, struct.pack("<I", 0x5a5a5a5a))
        for req, ev in c["calls"]:
            self.log = []; self.evret = list(ev)
            e.write(KVA + UREQ, req)
            r = e.call(self.fn, KVA + FILE, CMD, 0 if req == NULLREQ else KVA + UREQ)
            gb = struct.unpack("<I", e.read(self.gb, 4))[0] if self.gb is not None else None
            out.append((r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), e.read(KVA, 0x300), e.read(KVA + UREQ, 20),
                        e.read(KH, self.hp - KH), gb))
        return out


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    for off in range(0x118, 0x21c, 4): w(CH + off, 0)                       # no buffers yet, count 0
    w(CH + 0x40, ch([0x4c, 0x50, 0x60, 0x80])); memory = ch([1, 2, 4]); w(CH + 0x48, memory)
    mem[CH + 0x250] = ch([0, 0, 0, 0, 0, 1, 3, 2]); w(CH + 0x2dc, ch([0, 0, 1, 2])); w(FILE + 0x88, KVA + CH)
    calls = []
    for _ in range(ch([1, 2, 2, 3, 3, 4])):
        n = ch([0, 1, 2, 3, 4, 5, 8, 16, 63, 64, 65, 200, 0xffffffff])
        mm = memory if rnd.random() < 0.85 else ch([0, 1, 2, 3, 4, 7])
        req = struct.pack("<5I", n, rnd.getrandbits(32), mm, rnd.getrandbits(32), rnd.getrandbits(32))
        ev = (ch([0, 0, 0, 0, -515 & M, -22 & M]), ch([0, 0, 0, 0, -515 & M, -5 & M]))
        calls.append((NULLREQ if rnd.random() < 0.04 else req, ev))
    return {"mem": bytes(mem), "dm": ch([0, 1, 1]), "calls": calls}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=2143); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; calls = 0
    for n in range(a.n):
        c = gen(rnd); rv, ro = V.run(c), O.run(c); calls += len(rv)
        if any(y[0] is not None for y in ro): O = Side(a.ours, False)          # ko_emu keeps CPU state after a fault (#1825)
        for k, (x, y) in enumerate(zip(rv, ro)):
            if x[0] is not None: sys.exit("oracle: the vendor function stopped in case %d call %d: %s" % (n, k, x[0]))
            if x == y: continue
            bad += 1; d = []
            names = ("stop", "ret", "log", "channel", "user request", "heap", "g_banks_sum")
            for i, nm in enumerate(names):
                if x[i] != y[i]:
                    kinds[nm] = kinds.get(nm, 0) + 1
                    if nm == "channel":
                        offs = sorted({j & ~3 for j in range(len(x[3])) if x[3][j] != y[3][j]}); d.append("channel: %d words differ, first +%#x" % (len(offs), offs[0]))
                    elif nm in ("ret", "stop", "g_banks_sum"): d.append("%s vendor %s ours %s" % (nm, x[i], y[i]))
                    elif nm == "log":
                        j = next((j for j in range(min(len(x[2]), len(y[2]))) if x[2][j] != y[2][j]), min(len(x[2]), len(y[2])))
                        d.append("log entry %d of %d/%d: vendor %s ours %s" % (j, len(x[2]), len(y[2]), x[2][j:j + 1], y[2][j:j + 1]))
                    else: d.append(nm + " differs")
            if bad <= a.show: print("case %d call %d: %s" % (n, k, "; ".join(d)[:500]))
            break
    left = sorted(x for x in set(range(BR[0], BR[1], 4)) - V.seen)
    # vendor error prints of the not generated failure paths (copy_from_user / kmalloc / copy_to_user, see above)
    allowed = set(range(0x1151c + 4, 0x1154c, 4)) | set(range(0x1166c, 0x11690, 4)) | set(range(0x116b0, 0x116d4, 4)) | \
              set(range(0x1171c, 0x11734, 4)) | set(range(0x11794, 0x117d4, 4)) | set(range(0x11884, 0x118b8, 4))
    left = [x for x in left if x not in allowed]
    print("oracle_t41_reqbufs_2143: %d cases (%d calls), %d mismatches (%s); vendor branch insns run %d; never run: %s" % (
        a.n, calls, bad, " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), " ".join("%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
