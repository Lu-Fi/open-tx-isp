#!/bin/sh
# check_t32_tmo_ev_1332.sh [driver/t32]   (Lu-Fi/openimp#1332, #1321)
# tisp_long_ev_update must reach tisp_tmo_ev_update like the vendor (tx-isp-t32.ko 71bfc866: 0x21ca4 calls
# 0x9a4a0): ev_block routes T32_LEV_TMO to t32_tmo_ev, which runs t32_tmob_ev_update. Without it the TMO EV
# point stayed 0 and the EV-indexed detail strengths kept their EV-0 values.
d=${1:-$(dirname "$0")/../driver/t32}
c=$d/tx_isp_t32_ctup.c; t=$d/tx_isp_t32_tmo.c
[ -f "$c" ] && [ -f "$t" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
awk '/^static void ev_block/,/^}/' "$c" | grep -q 'case T32_LEV_TMO:' || { echo "t32_tmo_ev_1332_check: FAIL (T32_LEV_TMO not routed)"; exit 1; }
awk '/^static void ev_block/,/^}/' "$c" | grep -q 't32_tmo_ev(' || { echo "t32_tmo_ev_1332_check: FAIL (ev_block does not call t32_tmo_ev)"; exit 1; }
awk '/^void t32_tmo_ev\(/,/^}/' "$t" | grep -q 't32_tmob_ev_update(' || { echo "t32_tmo_ev_1332_check: FAIL (t32_tmo_ev does not run t32_tmob_ev_update)"; exit 1; }
echo "t32_tmo_ev_1332_check: PASS"
