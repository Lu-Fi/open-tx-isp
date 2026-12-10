#!/bin/sh
# check_t32_csc_api_1321.sh [driver/t32]   (Lu-Fi/openimp#1331, #1321)
# T32: BCSH and CLM take the CSC matrices from tisp_csc_api_get, i.e. the CSC module's API image, which
# tisp_csc_init fills from its .data default (tx-isp-t32.ko 71bfc866 .data 0x93e8: mode 0, BT.601 full
# range) and never refreshes from the bin's colour space mode (the bin's mode only programs the CSC
# block itself). Using the bin's mode (BT.709 on gc4653-PRJ007) gave different BCSH hue matrix and CLM
# CSC parameters than the vendor.
d=${1:-$(dirname "$0")/../driver/t32}
b=$d/tx_isp_t32_bcsh.h; h=$d/tx_isp_t32_hw.c
[ -f "$b" ] && [ -f "$h" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
grep -q '#define T32_CSC_API_DEFAULT_MODE[[:space:]]*0' "$b" || { echo "t32_csc_api_1321_check: FAIL (no API default mode 0)"; exit 1; }
grep -q 't32_bcsh_csc_apply(st->cs, T32_CSC_API_DEFAULT_MODE);' "$b" || { echo "t32_csc_api_1321_check: FAIL (BCSH uses the bin mode)"; exit 1; }
grep -q 'mode = T32_CSC_API_DEFAULT_MODE;' "$h" || { echo "t32_csc_api_1321_check: FAIL (CLM uses the bin mode)"; exit 1; }
echo "t32_csc_api_1321_check: PASS"
