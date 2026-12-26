#!/usr/bin/env python3
"""model_t41_error_paths_2146.py OUR_T41_NOINL_O [--n 300] [--seed 2146]

Error paths of the T41 driver that left half a state behind (openimp #2146, #2147), our object in Unicorn:
 streamon  t41_frame_channel_streamon_clean with 1..5 queued buffers and __enqueue_in_driver failing at buffer k (or
           not at all) or STREAM_ON refused: after an error exactly one __vb2_queue_cancel, not streaming, state 3
 aisp      isp_core_create_aisp with misc_register ok / failing, then isp_core_delete_aisp: misc_deregister only after
           a successful registration, the work buffer is freed in both cases
 graph     tx_isp_create_graph_and_nodes with misc_register failing for node k: nodes 0..k-1 deregistered once, no
           subdev keeps its node fops (+0x34), so tx_isp_subdev_deinit deregisters nothing a second time
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x8000


class Side:
    def __init__(self, path):
        z = lambda e: 0
        hle = {n: z for n in ("t41_note", "printk", "isp_printf", "private_kfree", "private_proc_create_data", "t41_setup_video_link_graph")}
        hle.update({"private_copy_from_user": self.cfu, "__enqueue_in_driver": self.enq, "__vb2_queue_cancel": self.log1("cancel"),
                    "tx_isp_send_event_to_remote": self.event, "private_misc_register": self.reg, "private_misc_deregister": self.log1("dereg"),
                    "misc_deregister": self.log1("dereg"), "private_platform_get_drvdata": lambda e: struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_A0), 4))[0]})
        hle["private_kfree"] = self.log1("kfree")
        self.e = e = KoEmu(path, hle=hle, max_insns=300_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.log = []; self.fail = -1; self.n = 0; self.evret = 0
    def log1(self, name): return lambda e: self.log.append((name, e.get_reg(UC_MIPS_REG_A0) - KVA)) or 0
    def cfu(self, e):
        d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)); e.write(d, e.read(s, n)); return 0
    def cnt(self, name, a):
        k = self.n; self.n += 1; self.log.append((name, a)); return -12 & M if k == self.fail else 0
    def enq(self, e): return self.cnt("enq", e.get_reg(UC_MIPS_REG_A0) - KVA)
    def reg(self, e): return self.cnt("reg", e.get_reg(UC_MIPS_REG_A0) - KVA)
    def event(self, e): self.log.append(("ev", e.get_reg(UC_MIPS_REG_A1))); return self.evret
    def call(self, mem, fail, evret, fn, *a):
        if mem is not None: self.e.write(KVA, bytes(mem))
        self.log = []; self.n = 0; self.fail = fail; self.evret = evret & M
        r = self.e.call(fn, *a); return r.stop, r.v0 & M


def w(mem, off, v): struct.pack_into("<I", mem, off, v & M)
def rd(e, off): return struct.unpack("<I", e.read(KVA + off, 4))[0]


def streamon(S, rnd):
    mem = bytearray(KSZ); CH = 0x100; n = rnd.randint(1, 5); fail = rnd.randrange(-1, n); evret = rnd.choice([0, 0, -5, -515]) if fail < 0 else 0
    w(mem, CH + 0x2c, 1); w(mem, CH + 0x218, n); w(mem, CH + 0x224, n); w(mem, CH + 0x2d8, KVA + 0x4000); w(mem, CH + 0x2dc, rnd.randrange(4)); w(mem, CH + 0x2f4, 3)
    w(mem, 0x40, 1); nodes = [CH + 0x21c] + [0x1000 + 0x100 * i + 0x58 for i in range(n)] + [CH + 0x21c]
    for a, b in zip(nodes, nodes[1:]): w(mem, a, KVA + b); w(mem, b + 4, KVA + a)
    stop, v0 = S.call(mem, fail, evret, "t41_frame_channel_streamon_clean", KVA + CH, KVA + 0x40)
    bad = fail >= 0 or evret == -5; can = [x for x in S.log if x[0] == "cancel"]; enq = [x[1] for x in S.log if x[0] == "enq"]
    return (stop is None and v0 == ((-12 if fail >= 0 else -5) & M if bad else 0) and len(can) == bad and (not can or can[0][1] == CH + 0x2c)
            and enq == [0x1000 + 0x100 * i for i in range(fail + 1 if fail >= 0 else n)] and S.e.read(KVA + CH + 0x250, 1)[0] == (not bad)
            and rd(S.e, CH + 0x2f4) == (3 if bad else 4))


def aisp(S, rnd):
    mem = bytearray(KSZ); fail = rnd.choice([-1, 0])
    st, v0 = S.call(mem, fail, 0, "isp_core_create_aisp", KVA + 0x100)
    if st is not None or v0 != (0 if fail else -12 & M): return False
    m = S.log[0][1]; buf = m + 0x28; S.e.write(KVA + buf, struct.pack("<I", KVA + 0x6000))
    st, _ = S.call(None, -1, 0, "isp_core_delete_aisp", KVA + 0x100)
    return st is None and [x for x in S.log if x[0] == "dereg"] == ([("dereg", m)] if fail else []) and ("kfree", 0x6000) in S.log


def graph(S, rnd):
    mem = bytearray(KSZ); D = 0x100; n = rnd.randint(2, 6); has = [rnd.random() < 0.8 for _ in range(n)]; fail = rnd.randrange(-1, sum(has))
    w(mem, D + 0x84, n)
    for i in range(n):
        P, SD = 0x800 + 16 * i, 0x1000 + 0x200 * i; w(mem, D + 0x88 + 8 * i, KVA + P); w(mem, P, KVA + SD); mem[SD] = 1; mem[SD + 3] = i
        w(mem, SD + 8, KVA + 0x7000); w(mem, SD + 0x34, KVA + 0x7100 if has[i] else 0)
    st, v0 = S.call(mem, fail, 0, "tx_isp_create_graph_and_nodes", KVA + D)
    regs = [0x1000 + 0x200 * i + 0xc for i in range(n) if has[i]]; left = [rd(S.e, 0x1000 + 0x200 * i + 0x34) for i in range(n)]
    der = [x[1] for x in S.log if x[0] == "dereg"]
    if fail < 0: return st is None and v0 == 0 and not der and [bool(x) for x in left] == has
    return st is None and v0 == -2 & M and der == regs[:fail] and not any(left)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours"); ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=2146)
    a = ap.parse_args(); rnd = random.Random(a.seed); S = Side(a.ours); bad = {}
    for f in (streamon, aisp, graph):
        bad[f.__name__] = 0
        for _ in range(a.n):
            if not f(S, rnd): bad[f.__name__] += 1; S = Side(a.ours) if bad[f.__name__] < 3 else S
    print("model_t41_error_paths_2146: %d cases each, %d mismatches %s" % (a.n, sum(bad.values()), " ".join("%s:%d" % x for x in bad.items())))
    sys.exit(1 if sum(bad.values()) else 0)


if __name__ == "__main__":
    main()
