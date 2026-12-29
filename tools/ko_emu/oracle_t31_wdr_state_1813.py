#!/usr/bin/env python3
"""oracle_t31_wdr_state_1813.py VENDOR_T31_KO [--n 300] [--seed 1813]

openimp #1813: runs the two stock T31 functions the host test tests/check_t31_wdr_state_1813.sh holds ours to, so its
expected values come from the stock code and not from reading it:
 - ispcore_core_ops_init (0x68a1c): the word at +0x5c (0x17) of the sensor information handed to tisp_init is
   core+0x17c (the state the WDR ioctls set), whatever the sensor attribute's wdr_cache holds (every word of the
   attribute and of the core differs from it).
 - ispcore_frame_channel_streamoff (0x66cf4): a running channel (both states 4) is stopped and clears attribute
   +156 / +172 and core+0x17c after tisp_channel_stop; every other state clears nothing.
Prints one 'stock: ...' line per rule; exit 1 on the first case that breaks one.  Nothing of the module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V1

M = 0xffffffff
CORE = 0x800; ATTR = 0x200


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("--n", type=int, default=300)
    ap.add_argument("--seed", type=int, default=1813); a = ap.parse_args()
    e = KoEmu(a.vendor, max_insns=500_000); rnd = random.Random(a.seed); st = {}
    ret = lambda v: (v & M, e.get_reg(UC_MIPS_REG_V1))

    def tisp_init(_):
        st["blob"] = struct.unpack("<24I", e.read(e.get_reg(UC_MIPS_REG_A0), 96)); return ret(0)

    def stop(_):
        st["stop"] = st.get("stop", 0) + 1; st["at_stop"] = e.read(st["core"] + 0x17c, 4); return ret(0)
    for n, f in (("tisp_init", tisp_init), ("tisp_channel_stop", stop), ("isp_printf", lambda _: ret(0)),
                 ("private_reset_tx_isp_module", lambda _: ret(0)), ("__private_spin_lock_irqsave", lambda _: ret(0)),
                 ("private_spin_unlock_irqrestore", lambda _: ret(0)), ("private_kthread_run", lambda _: ret(0x1000))):
        if n not in e.symaddr: sys.exit("oracle_t31_wdr_state_1813: no stock symbol " + n)
        e.hle[n] = f; e.stubname[e.symaddr[n]] = n
    W = lambda ad, *v: e.write(ad, struct.pack("<%dI" % len(v), *[x & M for x in v]))
    R = lambda ad: struct.unpack("<I", e.read(ad, 4))[0]

    def setup():
        e.heap_reset(); st.clear()
        core, attr, sd, name = e.alloc(CORE), e.alloc(ATTR), e.alloc(0x200), e.alloc(16)
        # small distinct words: no other field may look like the WDR state
        W(core, *[0x100000 + i for i in range(CORE // 4)]); W(attr, *[0x200000 + (i << 17 | i) for i in range(ATTR // 4)])
        W(sd, *[0] * 128); W(sd + 212, core); e.write(name, b"sens\0"); W(attr, name); W(core + 288, attr)
        st["core"] = core
        return core, attr, sd
    for k in range(a.n):                                    # tisp_init
        core, attr, sd = setup(); wdr = rnd.choice([0, 1, 1, 2, rnd.randrange(1 << 32)])
        W(core + 232, 2); W(core + 236, 1920, 1080, 0x3001 + rnd.randrange(4)); W(core + 292, 1920, 1080, (25 << 16) | 1)
        W(core + 332, 0); W(core + 340, 0); W(core + 0x17c, wdr)
        r = e.call("ispcore_core_ops_init", sd, 1)
        if r.stop is not None or "blob" not in st: sys.exit("oracle_t31_wdr_state_1813: stock core init stopped (%s)" % r.stop)
        if st["blob"][0x17] != wdr: sys.exit("case %d: word 0x17 = %#x, core+0x17c = %#x" % (k, st["blob"][0x17], wdr))
        if wdr > 2 and st["blob"].count(wdr) != 1: sys.exit("case %d: the state is in more than one word" % k)
    print("stock: tisp_init sensor info word 0x17 = core+0x17c (%d cases)" % a.n)
    seen = {"stop": 0, "keep": 0}
    for k in range(a.n):                                    # streamoff
        core, attr, sd = setup(); ch = e.alloc(0x100); disp = e.alloc(0x40); W(ch, *[0x300000 + i for i in range(64)])
        cs, ds = rnd.choice([4, 4, 0, 1, 2, 3, 5]), rnd.choice([4, 4, 0, 1, 2, 3, 5])
        W(core + 348, rnd.choice([0, 2])); W(core + 0x17c, 1); W(disp, sd); e.write(disp + 4, bytes([1, 0, 0, ds])); W(disp + 32, ch); W(ch + 116, cs)
        a0, c0 = e.read(attr, ATTR), e.read(core, CORE)
        r = e.call("ispcore_frame_channel_streamoff", disp, 0)
        if r.stop is not None: sys.exit("oracle_t31_wdr_state_1813: stock streamoff stopped (%s)" % r.stop)
        run = cs == 4 and ds == 4; xa, xc = bytearray(a0), bytearray(c0)
        if run: xa[156:160] = xa[172:176] = xc[0x17c:0x180] = b"\0" * 4
        ok = bytes(xa) == e.read(attr, ATTR) and bytes(xc) == e.read(core, CORE) and st.get("stop", 0) == int(run)
        ok = ok and (not run or (st["at_stop"] == b"\1\0\0\0" and e.read(disp + 7, 1) == b"\3" and R(ch + 116) == 3))
        if not ok: sys.exit("streamoff case %d (states %d / %d): stock differs from the expected state" % (k, cs, ds))
        seen["stop" if run else "keep"] += 1
    if min(seen.values()) < 10: sys.exit("oracle_t31_wdr_state_1813: too few cases %s" % seen)
    print("stock: streamoff of a running channel clears attribute +156 / +172 and core+0x17c, others nothing (%(stop)d / %(keep)d cases)" % seen)


if __name__ == "__main__":
    main()
