#!/usr/bin/env python3
"""model_t41_tisp_init_busy_2158.py OUR_T41_NOINL_O [--n 300] [--seed 2158]

tisp_init refuses a second init with -EBUSY before it touches the live state (openimp #2158 B2-11): our object in
Unicorn, channel 0/1, tsbin / tparamsP slot of that channel set or clear, mscaler and tisp_par_info pre-filled.
The other channel's tparamsP set is busy too (B2-04: one tuning file buffer for both).
Busy: -EBUSY (-16), mscaler and the channel's par block unchanged.  Free: the run reaches the first allocation
(private_vmalloc, stubbed: stops) with mscaler cleared and par = the 160-byte config (stock order of 0x305b0).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

M = 0xffffffff; KVA = 0x81000000; KSZ = 0x1000


class Side:
    def __init__(self, path):
        hle = {n: lambda e: 0 for n in ("t41_note", "printk", "isp_printf", "__private_spin_lock_irqsave", "private_spin_unlock_irqrestore")}
        self.e = e = KoEmu(path, hle=hle, max_insns=200_000); e._regions = lambda: []
        e.uc.mem_map(KVA & 0x1fffffff, KSZ)
        for n in hle:
            if n in e.symaddr: e.stubname[e.symaddr[n]] = n
        self.ms = e.symaddr["mscaler_storage"]; self.par = e.symaddr["tisp_par_info_storage"]
        self.ts = e.symaddr["tsbin_storage"]; self.tp = e.symaddr["tparamsP_storage"]
    def run(self, c):
        e = self.e; e.write(KVA, c["cfg"]); e.write(self.ms, c["ms"]); e.write(self.par, c["par"])
        e.write(self.ts, struct.pack("<II", *c["ts"])); e.write(self.tp, struct.pack("<II", *c["tp"]))
        r = e.call("tisp_init", c["ch"], KVA, 0)
        return r.stop, r.v0, e.read(self.ms, len(c["ms"])), e.read(self.par, 320)


def gen(rnd, mslen):
    ch = rnd.choice([0, 1]); busy = rnd.random() < 0.5
    ts = [rnd.choice([0, KVA + 0x800]) for _ in range(2)]; tp = [rnd.choice([0, KVA + 0x900]) for _ in range(2)]
    if busy and not (ts[ch] or tp[ch]): ts[ch] = KVA + 0x800
    if not busy: ts[ch] = tp[ch] = 0
    busy = busy or bool(tp[ch ^ 1])
    cfg = bytearray(rnd.randbytes(KSZ)); cfg[13:45] = b"sensorx\0".ljust(32, b"\0")
    return {"ch": ch, "busy": busy, "ts": ts, "tp": tp, "cfg": bytes(cfg), "ms": rnd.randbytes(mslen) , "par": rnd.randbytes(320)}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=2158); ap.add_argument("--show", type=int, default=4)
    a = ap.parse_args(); rnd = random.Random(a.seed); O = Side(a.ours); bad = nb = 0
    mslen = min(O.e.elf.get_section_by_name(".symtab").get_symbol_by_name("mscaler_storage")[0]["st_size"] or 64, 0x400)
    for n in range(a.n):
        c = gen(rnd, mslen); r = O.run(c); nb += c["busy"]; d = ""
        if r[0] is not None and r[0].startswith("unmapped"): O = Side(a.ours)
        par = c["par"][160 * c["ch"]:160 * c["ch"] + 160]; got = r[3][160 * c["ch"]:160 * c["ch"] + 160]
        if c["busy"]:
            if r[0] is not None or r[1] != (-16 & M): d = "ret %#x stop %s (want -EBUSY)" % (r[1], r[0])
            elif r[2] != c["ms"] or got != par: d = "live state changed before -EBUSY"
        else:
            if r[0] not in ("private_vmalloc", "vmalloc"): d = "stop %s (want the first private_vmalloc)" % r[0]
            elif r[2] != bytes(mslen) or got != c["cfg"][:160]: d = "mscaler / par not set before the allocation"
        if d:
            bad += 1
            if bad <= a.show: print("case %d ch %d busy %s: %s" % (n, c["ch"], c["busy"], d))
    print("model_t41_tisp_init_busy_2158: %d cases (%d busy), %d mismatches" % (a.n, nb, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
