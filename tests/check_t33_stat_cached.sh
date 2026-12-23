#!/bin/sh
# check_t33_stat_cached.sh [driver]   (Lu-Fi/openimp#1322)
# Source guard: the T33 AE and AWB frame algorithms read their statistics through the cached alias after a cache
# invalidate of the bank they read, as the vendor tx-isp-t33.ko (tisp_ae_weight_mean / api_ae_long_process:
# private_dma_cache_sync(0, zone buffer, 4096, 0); tisp_awb_malloc_info: cached kmalloc banks read by
# tisp_t33_awb_long_alogrithm), not byte by byte through KSEG1.
d=${1:-$(dirname "$0")/../driver}
aec=$d/t33/tx_isp_t33_aec.c; awb=$d/t33/tx_isp_t33_awbc.c
[ -f "$aec" ] && [ -f "$awb" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fail=0
body() { awk -v F="$2" '$0 ~ "^static .*" F "\\(" {p=1} p {print} p && /^}/ {exit}' "$1"; }
body "$aec" aec_buf_cached | grep -q 't32_hw_stat_sync(c, bytes);' || { echo "check_t33_stat_cached: AE zone / histogram bank not invalidated"; fail=1; }
body "$aec" aec_buf_cached | grep -q 'CKSEG0ADDR' || { echo "check_t33_stat_cached: AE zone / histogram read not cached"; fail=1; }
grep -q 't33_ae_load(&aec, &front, aec_buf_cached(zbufs + front.zidx \* T33_AE_ZBUF_BYTES, T33_AE_ZBUF_BYTES),' "$aec" || { echo "check_t33_stat_cached: AE frame reads the uncached zone buffer"; fail=1; }
grep -q 'aec_buf_cached(hbufs + front.hidx \* T33_AE_HBUF_BYTES, T33_AE_HBUF_BYTES));' "$aec" || { echo "check_t33_stat_cached: AE frame reads the uncached histogram buffer (#1474)"; fail=1; }
body "$awb" awbc_stat_cached | grep -A1 -F '	*cur = t33_hw_rd(0x1608c) & 3;' | grep -qF 't32_hw_stat_sync(c + *cur * AWBC_STAT_ONE, AWBC_STAT_ONE);' || { echo "check_t33_stat_cached: AWB bank not invalidated"; fail=1; }
body "$awb" awbc_stat_cached | grep -q 'CKSEG0ADDR' || { echo "check_t33_stat_cached: AWB read not cached"; fail=1; }
grep -q 'awbc_stat_cached((const u8 \*)(unsigned long)stat\[1\], &cur)' "$awb" || { echo "check_t33_stat_cached: AWB process reads the uncached banks"; fail=1; }
grep -q 'define AWBC_STAT_ONE	29696U' "$awb" || { echo "check_t33_stat_cached: AWB bank size changed"; fail=1; }
[ $fail = 0 ] && echo "check_t33_stat_cached: OK"
exit $fail
