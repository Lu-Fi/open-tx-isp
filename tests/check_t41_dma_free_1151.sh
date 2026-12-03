#!/bin/sh
# check_t41_dma_free_1151.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1151)
# Stock tx-isp-t41.ko (md5 4bf4e6fb) private_dma_free_coherent 0x10d4..0x1214 is the inline
# dma_free_coherent(dev, size, vaddr, handle): mips_dma_map_ops fallback when dev/ops is NULL (0x110c),
# ops->free gets the real dma handle (a3, 0x11dc) and attrs NULL (sw zero,16(sp), 0x11e4).
# The lifted body trapped on a device without dma ops and passed handle 0 without attrs.
# Source guard: the body is dma_free_coherent with the handle, no trap, no hand-made ops->free call,
# and the IVDC release (event 0x3000008) frees buf_vaddr/buf_paddr of the REQBUFS dma_alloc_coherent.
# --mutate: the old trap / the 4-argument free / a swapped handle must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	body=$(awk '/^void private_dma_free_coherent\(void \*dev, int32_t size, int32_t vaddr, int32_t handle\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t41_dma_free_1151: private_dma_free_coherent(dev, size, vaddr, handle) not found"; return 1; }
	echo "$body" | grep -q '__builtin_trap' && { echo "check_t41_dma_free_1151: trap on NULL dev/ops (stock falls back to mips_dma_map_ops)"; return 1; }
	echo "$body" | grep -q 'free_fn\|(char \*)ops + 4' && { echo "check_t41_dma_free_1151: hand-made ops->free call (stock passes handle + attrs NULL)"; return 1; }
	echo "$body" | tr -d '\n\t' | grep -q 'dma_free_coherent((struct device \*)dev, (size_t)size, *(void \*)(uintptr_t)vaddr, (dma_addr_t)(uint32_t)handle);' ||
		{ echo "check_t41_dma_free_1151: body is not dma_free_coherent(dev, size, vaddr, handle)"; return 1; }
	grep -q 'private_dma_free_coherent(rsd->dev, ivdc->buf_size, ivdc->buf_vaddr, ivdc->buf_paddr);' "$1" ||
		{ echo "check_t41_dma_free_1151: IVDC release does not free (buf_size, buf_vaddr, buf_paddr)"; return 1; }
	grep -q 'dma_alloc_coherent(dev, ivdc->buf_size, &pa, GFP_KERNEL);' "$1" && grep -q 'ivdc->buf_paddr = (int32_t)pa;' "$1" ||
		{ echo "check_t41_dma_free_1151: REQBUFS alloc pair (buf_size, &buf_paddr) changed"; return 1; }
	return 0
}
run "$f" || exit 1
echo "check_t41_dma_free_1151: ok (dma_free_coherent like stock 0x10d4, pairs with REQBUFS alloc)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp); trap 'rm -f "$tmp"' EXIT
m() { sed "$1" "$f" > "$tmp"; cmp -s "$tmp" "$f" && { echo "check_t41_dma_free_1151: mutation '$1' did not apply"; exit 1; }
	run "$tmp" >/dev/null && { echo "check_t41_dma_free_1151: mutation '$1' not caught"; exit 1; }; }
m '/^void private_dma_free_coherent(void \*dev, int32_t size, int32_t vaddr, int32_t handle)$/,/^}/s/^{$/{\n\tif (!dev) __builtin_trap();/'
m 's/(void \*)(uintptr_t)vaddr, (dma_addr_t)(uint32_t)handle);/(void *)(uintptr_t)vaddr, 0);/'
m 's/ivdc->buf_vaddr, ivdc->buf_paddr);/ivdc->buf_paddr, ivdc->buf_vaddr);/'
echo "check_t41_dma_free_1151: --mutate ok"
