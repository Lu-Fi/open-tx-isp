#!/usr/bin/env python3
"""oracle_t40_mod_einval_1682.py <vendor tx-isp-t40.ko> <our tx_isp_t40_recovered.o>  (openimp #1682)
Unicorn: vendor vs our ispcore_activate_module (stock 0x7953c) / ispcore_slake_module (0x7ab34) return value for
NULL and error pointers.  Stock: beqz a0 / sltiu+beqz to a bare `jr ra` with v0 = -22 set in the first delay slot,
so every such argument returns -EINVAL (the lift returned 0).  Exit 1 on any difference or a vendor value other
than -22, 2 = SKIP."""
import os, sys
try:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from ko_emu import KoEmu
except Exception as ex:
    print("oracle_t40_mod_einval_1682: SKIP (%s)" % ex); sys.exit(2)
ven, ours = KoEmu(sys.argv[1]), KoEmu(sys.argv[2])
EINVAL = 0xffffffea
bad = n = 0
for fn in ("ispcore_activate_module", "ispcore_slake_module"):
    for arg in (0, 0xfffff001, 0xfffff800, 0xffffffea, 0xfffffff4, 0xfffffffe, 0xffffffff):
        a, b = ven.call(fn, arg).v0 & 0xffffffff, ours.call(fn, arg).v0 & 0xffffffff
        n += 1
        ok = a == b == EINVAL
        print("%-24s a0=%#010x vendor=%#x ours=%#x %s" % (fn, arg, a, b, "ok" if ok else "DIFF"))
        bad += not ok
print("oracle_t40_mod_einval_1682: %d cases, %d mismatches" % (n, bad)); sys.exit(1 if bad else 0)
