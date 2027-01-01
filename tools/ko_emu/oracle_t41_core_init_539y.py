#!/usr/bin/env python3
"""oracle_t41_core_init_539y.py VENDOR_T41_KO OUR_T41_O [--n 800] [--seed 41] [--show K] [--mutate K]

The vendor ispcore_core_ops_init (tx-isp-t41.ko 0x72f68, ISP core init / deinit per video input) against ours
(tx_isp_t41_recovered.o built with the Kbuild flags plus -fno-inline) in Unicorn (openimp #539).
State per case: sub-device, init block {enable, input 0..2}, the core (state words, counters, three video blocks
with size / sensor attribute / sensor info, output format index, channel array, firmware thread, WDR and mode
words), sensor attribute blocks with a sensor name, and the answers of the callees.
Trapped on both sides and logged with arguments: private_reset_tx_isp_module, isp_mbus_to_bayer, tisp_init (sensor
id, all 160 bytes of the config block, path block), tisp_process_init, tisp_stream_on (config block),
private_kthread_run (thread name), ispcore_video_s_stream, the firmware-thread stop, tisp_process_deinit,
tisp_disable_tuning, tisp_deinit.
Compared: return value, the ordered call log, every byte of the data region.
Known and intended differences, handled by the harness:
- firmware-thread stop: the vendor calls private_kthread_stop(thread) when the thread word is set and clears the
  word when it answers 0; ours calls its own t41_stop_isp_fw_thread(core) for that (trapped; the trap does what the
  vendor code does, so only the place and the use of the result are compared).
- notes (isp_printf, printk) and the vendor's lock around the state read are trapped, not compared; +608 holds the
  address of ispcore_frame_channel_qbuf (each side's own symbol).
- ours checks more pointers (init block, attribute blocks, channel array, input number >= 3) and copies the sensor
  name with a 19-byte bound; only valid pointers, inputs 0..2 and names up to 12 characters are generated.
- the two stores through mips_io_port_base (+0x1301206c, +0x13012028; openimp #1727) land in a page the harness
  maps; its content is compared.
- a failed firmware-thread start (openimp #2146): the vendor returns with tisp_init done; ours undoes it like the off
  path.  undone() adds exactly that to the vendor result: process_deinit, disable_tuning (+296 < 3), tisp_deinit, thread
  word 0, sensor block of the input cleared.
- the end of a running session (off, input 0, state 3 or 4; openimp #2691, docs/BEYOND_VENDOR.md): ours starts the next one in
  day mode.  session_end() adds exactly that to the vendor result: mode word +468 0 unless it is the StartNightMode request 10,
  running mode of the tuning block (+560 -> +24) 0.  Our two globals day_night / csc_switch must be 0 then, else untouched.
- ours holds t41_tuning_mutex around the teardown (plus t41_tuning_open_mutex around tisp_disable_tuning) and ends its own
  work first (openimp #2714).  The stop of the work and the locks are trapped and not in the call log; a teardown call
  without its lock, a lock taken twice or still held at the return is logged and so a mismatch.
Coverage: every vendor instruction of the function must have run.
--mutate K (1..7): OUR side gets one changed input the function must honour; every mutant must show mismatches
(a changed input byte that our side leaves untouched does not count).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

FN = "ispcore_core_ops_init"; KVA = 0x81000000; KSZ = 0x2000; M = 0xffffffff
SD, INIT, CORE, ATTR, SINFO, NAME, CHANS, TUN, THREAD = 0, 0x200, 0x400, 0xa00, 0x1000, 0x1100, 0x1200, 0x1e00, 0x1f00
TRAPS = {"private_reset_tx_isp_module": "reset", "isp_mbus_to_bayer.isra.1": "bayer", "isp_mbus_to_bayer_isra_1": "bayer", "tisp_init": "tisp_init",
         "tisp_process_init": "process_init", "tisp_stream_on": "stream_on", "private_kthread_run": "kthread_run", "ispcore_video_s_stream": "s_stream",
         "private_kthread_stop": "stop", "t41_stop_isp_fw_thread": "stop_own", "tisp_process_deinit": "process_deinit", "tisp_disable_tuning": "disable_tuning",
         "tisp_deinit": "tisp_deinit", "isp_printf": None, "printk": None, "__private_spin_lock_irqsave": None, "private_spin_unlock_irqrestore": None,
         "t41_note": None, "t41_log_ispcore_children": None, "mutex_lock": "lock", "mutex_unlock": "unlock", "t41_tmo_stream_stop": "work_stop", "strlcpy": "strlcpy"}
IO = 0x13012000


class Side:
    def __init__(self, path, vendor):
        self.e = e = KoEmu(path, max_insns=400_000); e._regions = lambda: []; self.vendor = vendor
        e.uc.mem_map(KVA & 0x1fffffff, KSZ); e.uc.mem_map(IO, 0x1000)
        if "mips_io_port_base" in e.stubs: e.uc.mem_write(e.stubs["mips_io_port_base"], bytes(4))    # base 0: the stores land in the IO page
        for n, tag in TRAPS.items():
            if n in e.symaddr: e.uc.hook_add(UC_HOOK_CODE, (lambda c: lambda uc, ad, sz, ud: self.ret(self.trap(c)))(tag), None, e.symaddr[n], e.symaddr[n])
            e.hle[n] = (lambda c: lambda e_: self.trap(c))(tag)
        for n in (FN, "ispcore_frame_channel_qbuf", "direct_mode", "tisp_init", "ispcore_video_s_stream"):
            if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
        self.va = e.symaddr[FN]; self.size = [s["st_size"] for s in e.elf.get_section_by_name(".symtab").iter_symbols() if s.name == FN][0]
        self.seen = set(); e.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: self.seen.add(ad), None, self.va, self.va + self.size - 1)
    def ret(self, v):
        e = self.e; e.set_reg(UC_MIPS_REG_V0, (v or 0) & M); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    def cstr(self, p): return self.e.read(p, 32).split(b"\0")[0]
    def trap(self, tag):
        e = self.e; a = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)]; c = self.c; L = self.log
        if tag is None: return 0
        if tag in ("lock", "unlock"):
            if (a[0] in self.held) == (tag == "lock"): L.append(("lock error", tag))
            self.held ^= {a[0]}; return 0
        if tag == "work_stop":                      # it waits for work that takes the tuning lock
            if self.held: L.append(("lock error", tag))
            return 0
        if not self.vendor and tag in ("process_deinit", "disable_tuning", "tisp_deinit"):
            need = {e.symaddr["t41_tuning_mutex"]} | ({e.symaddr["t41_tuning_open_mutex"]} if tag == "disable_tuning" else set())
            if self.held != need: L.append(("lock error", tag))
        if tag == "strlcpy":
            s = self.cstr(a[1]); e.write(a[0], s[:a[2] - 1] + b"\0"); return len(s)
        if tag == "reset": L.append((tag, a[0])); return c["reset"]
        if tag == "bayer": L.append((tag, a[0])); return c["bayer"]
        if tag == "tisp_init": L.append((tag, a[0], e.read(a[1], 160), a[2])); return c["tret"]
        if tag == "stream_on": L.append((tag, e.read(a[0], 160))); return 0
        if tag == "kthread_run": L.append((tag, self.cstr(a[2]), a[1])); return c["kret"]
        if tag == "s_stream": L.append((tag, a[0], a[1])); return 0
        if tag == "stop": L.append(("stop", a[0])); return c["sret"]
        if tag == "stop_own":
            th = struct.unpack("<I", e.read(a[0] + 556, 4))[0]
            if not th: return 0
            L.append(("stop", th))
            if not c["sret"]: e.write(a[0] + 556, bytes(4))
            return c["sret"]
        L.append((tag, a[0]) if tag in ("process_deinit", "tisp_deinit") else (tag,)); return 0
    def run(self, c, mem=None):
        e = self.e; self.c = c; self.log = []; self.held = set()
        e.write(KVA, mem or c["mem"]); e.write(e.symaddr["direct_mode"], struct.pack("<I", c["dm"]))
        glob = [] if self.vendor else [(e.symaddr[n], sz) for n, sz in (("day_night_storage", 4), ("csc_switch", 4))]
        for g, sz in glob: e.write(g, b"\x01" + bytes(sz - 1))
        e.uc.mem_write(IO, b"\x5a" * 0x100)
        r = e.call(FN, c["sd"], KVA + INIT); out = bytearray(e.read(KVA, KSZ))
        if struct.unpack("<I", out[CORE + 608:CORE + 612])[0] == e.symaddr["ispcore_frame_channel_qbuf"]: out[CORE + 608:CORE + 612] = b"QBUF"
        if self.held: self.log.append(("lock error", "return"))
        if glob and [e.read(g, sz)[0] for g, sz in glob] != [0 if ended(c) else 1] * 2: self.log.append(("day_night / csc_switch wrong",))
        return (r.stop, e.get_reg(UC_MIPS_REG_V0), tuple(self.log), bytes(out), bytes(e.uc.mem_read(IO, 0x100)))


def gen(rnd):
    ch = rnd.choice; mem = bytearray(rnd.randbytes(KSZ)); w = lambda off, v: mem.__setitem__(slice(off, off + 4), struct.pack("<I", v & M))
    v = rnd.randrange(3); en = ch([1, 1, 1, 0, 0]); w(SD + 268, ch([KVA + CORE] * 30 + [0, 0xfffff005])); w(INIT, en); w(INIT + 4, v)
    for k in range(3):
        w(CORE + 296 + 4 * k, rnd.randrange(5)); vid = CORE + 308 + 96 * k
        w(vid, ch([1920, 2560, 4096, 4097, 640, rnd.getrandbits(32)])); w(vid + 4, ch([1080, 1440, 4096, 4097, 360, rnd.getrandbits(32)]))
        w(vid + 52, KVA + ATTR + 0x200 * k); w(vid + 56, KVA + SINFO); w(ATTR + 0x200 * k, KVA + NAME)
        w(CORE + 468 + 4 * k, ch([0, 1, 10, 10])); w(CORE + 472 + 4 * k, ch([0, 0, 1, 7]))
    w(CORE + 296 + 4 * v, ch([2, 2, 2, 2, 2, 1, 3, 3, 4, 4, 0]) if en else ch([3, 3, 4, 4, 2, 1, 0]))
    name = bytes(rnd.choice(b"abcdefghijklmnopqrstuvwxyz0123456789") for _ in range(rnd.randrange(3, 13))); mem[NAME:NAME + len(name) + 1] = name + b"\0"
    w(CORE + 424, rnd.randrange(9)); w(CORE + 428, KVA + CHANS); w(CORE + 432, rnd.randrange(4))
    for k in range(3): w(CHANS + 232 * k + 128, ch([0, 1, 1, 5]))
    w(CORE + 556, ch([0, 0, KVA + THREAD, KVA + THREAD, -12 & M])); mem[CORE + 868] = ch([0, 0, 1, 9]); mem[CORE + 876] = ch([0, 1, 3])
    w(CORE + 560, ch([KVA + TUN, KVA + TUN, KVA + TUN, 0, 0xfffff001])); w(TUN + 24, ch([0, 1, 1]))    # tuning block, its running mode
    if v == 2: w(CORE + 556, KVA + SINFO)        # the third video block ends on the thread word: its sensor info pointer
    return {"mem": bytes(mem), "sd": ch([KVA + SD] * 40 + [0, 0xfffff001]), "v": v, "en": en, "dm": ch([0, 1]), "reset": ch([0] * 12 + [1]),
            "bayer": ch([0, 1, 2, 3, 3, -1 & M]), "tret": ch([0] * 8 + [-1 & M, 5]), "kret": ch([KVA + THREAD] * 4 + [0, -12 & M]), "sret": ch([0, 0, 0, -4 & M])}


def mutated(c, k):
    """mem for our side with one input changed; None when the case does not reach it."""
    m = bytearray(c["mem"]); rd = lambda off: struct.unpack("<I", m[off:off + 4])[0]; v = c["v"]; st = rd(CORE + 296 + 4 * v)
    ok = c["sd"] == KVA + SD and rd(SD + 268) == KVA + CORE; on = ok and c["en"] and st == 2 and not c["reset"]; off = ok and not c["en"] and st != 1
    wr = lambda o, x: m.__setitem__(slice(o, o + 4), struct.pack("<I", x & M))
    if k == 1 and on: m[CORE + 868] = 0 if m[CORE + 868] else 1                       # WDR byte -> config +120
    elif k == 2 and on: m[ATTR + 0x200 * v + 152] ^= 0x5a                              # attribute word -> config +32
    elif k == 3 and on: wr(CORE + 468 + 4 * v, 3 if rd(CORE + 468 + 4 * v) == 10 else 10)   # mode word -> config +124
    elif k == 4 and on and rd(CORE + 432) and rd(CHANS + 128) and rd(CORE + 308 + 96 * v) <= 4096 and rd(CORE + 312 + 96 * v) <= 4096:
        wr(CORE + 424, (rd(CORE + 424) + 1) % 9)                                       # output format -> channel format / stride
    elif k == 5 and off and st == 3: wr(CORE + 296 + 4 * v, 2)                         # deinit from state 3: counters
    elif k == 6 and on: m[SINFO + 84] ^= 1                                             # sensor id
    elif k == 7 and off and v != 2: m[CORE + 876] = 0 if m[CORE + 876] else 1          # deinit: qbuf handler restore
    else: return None
    return bytes(m)


def unmutate(mem0, mem1, outv, outo):
    """Mutant runs: a changed input byte our side left as it was counts as equal (only what the function did with it may differ)."""
    o = bytearray(outo)
    for i in range(len(mem0)):
        if mem0[i] != mem1[i] and o[i] == mem1[i]: o[i] = outv[i]
    return bytes(o)


def undone(rv, c):
    """vendor result plus the undo of a failed firmware-thread start (openimp #2146)"""
    if not rv[2] or rv[2][-1][0] != "kthread_run" or 0 < c["kret"] < 0xfffff001: return rv
    m = bytearray(rv[3]); v = c["v"]; m[CORE + 556:CORE + 560] = bytes(4); m[CORE + 736 + v * 132:CORE + 868 + v * 132] = bytes(132)
    tail = [("process_deinit", v)] + ([("disable_tuning",)] if struct.unpack_from("<I", m, CORE + 296)[0] < 3 else []) + [("tisp_deinit", v)]
    return rv[:2] + (rv[2] + tuple(tail), bytes(m)) + rv[4:]


def ended(c):
    """the off path of a running session on input 0"""
    rd = lambda off: struct.unpack_from("<I", c["mem"], off)[0]
    return c["sd"] == KVA + SD and rd(SD + 268) == KVA + CORE and not c["en"] and c["v"] == 0 and rd(CORE + 296) >= 3


def session_end(rv, c):
    """vendor result plus the day mode for the next session (openimp #2691)"""
    if not ended(c): return rv
    m = bytearray(rv[3]); tun = struct.unpack_from("<I", m, CORE + 560)[0]
    if struct.unpack_from("<I", m, CORE + 468)[0] != 10: m[CORE + 468:CORE + 472] = bytes(4)
    if tun == KVA + TUN: m[TUN + 24:TUN + 28] = bytes(4)
    return rv[:3] + (bytes(m),) + rv[4:]


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=800); ap.add_argument("--seed", type=int, default=41); ap.add_argument("--show", type=int, default=4)
    ap.add_argument("--mutate", type=int, default=0)
    a = ap.parse_args(); rnd = random.Random(a.seed); V = Side(a.vendor, True); O = Side(a.ours, False); bad = 0; kinds = {}; ran = 0
    for n in range(a.n):
        c = gen(rnd); mem = None
        if a.mutate:
            mem = mutated(c, a.mutate)
            if mem is None: continue
        rv = session_end(undone(V.run(c), c), c); ro = O.run(c, mem); ran += 1
        if rv[0] is not None: sys.exit("oracle: the vendor function stopped in case %d: %s" % (n, rv[0]))
        if a.mutate: ro = ro[:3] + (unmutate(c["mem"], mem, rv[3], ro[3]), ro[4])
        if rv != ro:
            bad += 1; d = []
            if ro[0] is not None: d.append("ours stopped: %s" % ro[0])
            if rv[1] != ro[1]: d.append("return vendor %#x ours %#x" % (rv[1], ro[1])); kinds["ret"] = kinds.get("ret", 0) + 1
            if rv[2] != ro[2]:
                k = next((k for k in range(min(len(rv[2]), len(ro[2]))) if rv[2][k] != ro[2][k]), min(len(rv[2]), len(ro[2])))
                x, y = rv[2][k:k + 1], ro[2][k:k + 1]; kinds["calls"] = kinds.get("calls", 0) + 1
                if x and y and x[0][0] == y[0][0] == "tisp_init" and x[0][2] != y[0][2]:
                    d.append("tisp_init config bytes differ at %s" % [i for i in range(160) if x[0][2][i] != y[0][2][i]][:12])
                else: d.append("call %d of %d/%d: vendor %s ours %s" % (k, len(rv[2]), len(ro[2]), [t[:2] for t in x], [t[:2] for t in y]))
            if rv[3] != ro[3]:
                offs = sorted({i & ~3 for i in range(KSZ) if rv[3][i] != ro[3][i]}); kinds["mem"] = kinds.get("mem", 0) + 1
                d.append("%d words differ, first +%#x (core +%d): vendor %#x ours %#x" % (len(offs), offs[0], offs[0] - CORE, struct.unpack("<I", rv[3][offs[0]:offs[0] + 4])[0], struct.unpack("<I", ro[3][offs[0]:offs[0] + 4])[0]))
            if rv[4] != ro[4]: d.append("IO page differs (+0x28 vendor %#x ours %#x)" % (struct.unpack("<I", rv[4][0x28:0x2c])[0], struct.unpack("<I", ro[4][0x28:0x2c])[0])); kinds["io"] = kinds.get("io", 0) + 1
            if bad <= a.show and not a.mutate: print("case %d en %d input %d: %s" % (n, c["en"], c["v"], "; ".join(d)[:500]))
    if a.mutate:
        print("oracle_t41_core_init_539y: mutant %d: %d of %d cases differ (%s)" % (a.mutate, bad, ran, "dies" if bad else "SURVIVES")); sys.exit(0 if bad else 1)
    left = sorted(x - V.va for x in set(range(V.va, V.va + V.size, 4)) - V.seen)
    print("oracle_t41_core_init_539y: %d cases, %d mismatches (%s); vendor insns run %d/%d; never run: %s" % (a.n, bad,
          " ".join("%s:%d" % kv for kv in sorted(kinds.items())) or "-", len(V.seen), V.size // 4, " ".join("+%x" % x for x in left[:24]) or "-"))
    sys.exit(1 if bad or left else 0)


if __name__ == "__main__":
    main()
