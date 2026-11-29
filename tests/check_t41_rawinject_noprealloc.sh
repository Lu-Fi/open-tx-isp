#!/bin/sh
# check_t41_rawinject_noprealloc.sh [driver/t41]   (Lu-Fi/openimp#1011)
# The T41 RAW-inject buffer is not reserved at load by default (the vendor tx-isp-t41 has no RAW inject; a failed
# 10 MiB order-12 attempt dumped a page allocation call trace into every T41 4.4 boot log), and the optional
# allocations are __GFP_NOWARN (the driver logs its own error).
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_rawinject.c
[ -f "$f" ] || { echo "usage: $0 [driver/t41]" >&2; exit 2; }
fail=0
grep -q '^static uint32_t rj_prealloc_mb;$' "$f" || { echo "check_t41_rawinject_noprealloc: preallocation is not 0 by default"; fail=1; }
[ "$(grep -c 'dma_alloc_coherent(.*GFP_KERNEL | __GFP_NOWARN)' "$f")" -ge 1 ] && ! grep -q 'dma_alloc_coherent(NULL, bytes, &rj_dma, GFP_KERNEL);' "$f" || { echo "check_t41_rawinject_noprealloc: an allocation warns (no __GFP_NOWARN)"; fail=1; }
[ $fail -eq 0 ] && echo "check_t41_rawinject_noprealloc: OK"
exit $fail
