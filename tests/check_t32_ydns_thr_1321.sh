#!/bin/sh
# check_t32_ydns_thr_1321.sh [driver/t32]   (Lu-Fi/openimp#1321)
# The per-frame YDNS context must start with the vendor refresh hysteresis: tisp_ydns_init stores
# ctx +8 = -1 (gain) and ctx +12 = 256 (threshold) (tx-isp-t32.ko 71bfc866 0x71084..0x71090).
# A threshold of -1 never lets tisp_ydns_par_refresh accept a new gain: the luma denoise stayed at
# the first frame's gain (open about 10 % noisier than the vendor at gain 8..32).
d=${1:-$(dirname "$0")/../driver/t32}
f=$d/tx_isp_t32_tisp.c
[ -f "$f" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
grep -q 'pf\.ydns\.threshold = 256;' "$f" || { echo "t32_ydns_thr_1321_check: FAIL (pf.ydns.threshold is not 256)"; exit 1; }
grep -q 'pf\.ydns\.gain = (u32)-1;' "$f" || { echo "t32_ydns_thr_1321_check: FAIL (pf.ydns.gain is not -1)"; exit 1; }
echo "t32_ydns_thr_1321_check: PASS"
