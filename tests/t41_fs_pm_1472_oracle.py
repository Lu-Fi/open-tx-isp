#!/usr/bin/env python3
"""t41_fs_pm_1472_oracle.py <vendor tx-isp-t41.ko> <our tx_isp_t41_recovered.o>  (openimp #1472)
Unicorn: vendor vs our fs_resume_module / fs_suspend_module, return value (v0) for NULL, error pointers,
and a fake fs device (+0x114 channel table, +0x118 count, +0x11c state) with signed edge values
(state / count >= 0x80000000: vendor compares signed).  Exit 1 on any difference, 2 = SKIP."""
import os, struct, sys
try:
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
    from ko_emu import KoEmu
except Exception as ex:
    print("t41_fs_pm_1472_oracle: SKIP (%s)" % ex); sys.exit(2)
ven, ours = KoEmu(sys.argv[1]), KoEmu(sys.argv[2])
bad = 0
def mk(e, state, count, chstate):
    e.heap_reset()
    chan = e.alloc(820 * 2, b"\0" * 1640)
    for c in range(2):                                   # queue empty (list head +540 points to itself), state at +756
        base = chan + c * 820
        e.write(base + 540, struct.pack("<II", base + 540, base + 540)); e.write(base + 756, struct.pack("<I", chstate))
    fs = e.alloc(512, b"\0" * 512)
    e.write(fs + 276, struct.pack("<III", chan, count, state))
    return fs
cases = [("NULL", lambda e: 0), ("ERR_PTR(-22)", lambda e: 0xffffffea), ("ERR_PTR(-4095)", lambda e: 0xfffff001),
         ("ptr 0xfffff000", None)]
for fn in ("fs_resume_module", "fs_suspend_module"):
    for name, mkarg in cases[:3]:
        a, b = ven.call(fn, mkarg(ven)).v0, ours.call(fn, mkarg(ours)).v0
        print("%-17s %-15s vendor=%#x ours=%#x %s" % (fn, name, a, b, "ok" if a == b else "DIFF")); bad += a != b
    for state in (0, 1, 2, 3, 0x7fffffff, 0x80000000, 0xffffffff):
        for count in (0, 1, 2, 0x80000000, 0xffffffff):
            for chs in (0, 2, 0x80000000):
                a = ven.call(fn, mk(ven, state, count, chs)).v0; b = ours.call(fn, mk(ours, state, count, chs)).v0
                if a != b: bad += 1; print("%s state=%#x count=%#x chstate=%#x vendor=%#x ours=%#x DIFF" % (fn, state, count, chs, a, b))
print("t41_fs_pm_1472_oracle: %s" % ("FAIL (%d diffs)" % bad if bad else "ok")); sys.exit(1 if bad else 0)
