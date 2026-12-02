#!/bin/sh
# check_t41_ivdc_reqbufs.sh [driver/t41]   (Lu-Fi/openimp #1124, review of 3a3352824 / #1108)
# Source guard for the T41 IVDC REQBUFS line-buffer allocation (event 0x3000007 in ivdc_pad_event_handle).
# Stock tx-isp-t41.ko (thingino build) 0xf6dc..0xf764 is an inlined dma_alloc_coherent(): get_dma_ops() falls
# back to mips_dma_map_ops (0xf6f8) when the device has no dma ops.  The lifted form set ops = NULL, its trap(0)
# is a no-op in this build, then dereferenced *ops.  Each check fails on the code before #1124.
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t41]" >&2; exit 2; }
fail=0
# the REQBUFS case body: from 'case 0x3000007:' to 'case 0x3000008:'
body=$(awk '/^    case 0x3000007:/{p=1} /^    case 0x3000008:/{p=0} p' "$f")
[ -n "$body" ] || { echo "check_t41_ivdc_reqbufs: REQBUFS case 0x3000007 not found"; exit 1; }
has() { printf '%s\n' "$body" | grep -qF -- "$1"; }
has 'dma_alloc_coherent(dev, ivdc->buf_size, &pa, GFP_KERNEL)' ||
  { echo "check_t41_ivdc_reqbufs: line buffer not allocated via dma_alloc_coherent (stock get_dma_ops fallback)"; fail=1; }
if has 'ops = NULL;' || has 'int32_t alloc_fn = (int32_t)*ops;'; then
  echo "check_t41_ivdc_reqbufs: lifted NULL-ops dereference still present"; fail=1; fi
has 'dma alloc frame buffer Failed\n", "ivdc_frame_channel_reqbufs", 656);' ||
  { echo "check_t41_ivdc_reqbufs: alloc-fail print lacks the stock line 656"; fail=1; }
has 'Error!!! direct_mode = %d is invalid' ||
  { echo "check_t41_ivdc_reqbufs: invalid direct_mode text differs from stock (line 689)"; fail=1; }
# T41_IVDC_ALLOC_LINEBUF: height >> 2 and size >> 3 are unsigned shifts (srl) in stock 0xf664/0xf66c
awk '/define T41_IVDC_ALLOC_LINEBUF/{p=1} p&&/while \(0\)/{exit} p' "$f" | grep -q 'uint32_t height = (ivdc)->fmt.height;' ||
  { echo "check_t41_ivdc_reqbufs: ALLOC_LINEBUF height is signed (sra, stock srl)"; fail=1; }
[ $fail = 0 ] && echo "check_t41_ivdc_reqbufs: PASS"
exit $fail
