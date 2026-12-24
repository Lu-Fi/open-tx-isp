#!/bin/sh
# openimp #1960: T10/T20 MMAP pool put behaves as its comment says (A-11: top-most retreat, no hole reuse, reset
# when empty; host model on the real function text) and a 3.10 dma-buf export pins the module until the
# dma-buf is released (A-12a; source guard).  --mutate drops each part and must fail.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/tx-isp-videobuf.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
cut() { awk '/^static unsigned int t20_mmap_live;/{print} /^static void frame_channel_vb2_put\(void \*buf_priv\)/{f=1} f{print} f&&/^}/{exit}' "$1" |
	sed -e '/^#ifdef TX_ISP_T20_K7$/,/^#else$/d' -e '/^#endif$/d' > "$w/fn.c"; }
run() { $CC -O1 -w -DFN_FILE="\"$w/fn.c\"" -o "$w/t" "$d/t20_mmap_pool_1960_host.c" && "$w/t"; }
pin_ok() {
	awk '/^static struct dma_buf \*frame_channel_vb2_get_dmabuf\(void \*buf_priv\)/{f=1} f{print} f&&/^}/{exit}' "$1" | grep -q '__module_get(THIS_MODULE);' &&
	awk '/^static void frame_channel_dmabuf_release\([^;]*$/{f=1} f{print} f&&/^}/{exit}' "$1" |
		awk '/^#ifndef TX_ISP_T20_K7$/{g=1} g&&/module_put\(THIS_MODULE\);/{ok=1} END{exit !ok}'
}
cut "$SRC"; run
pin_ok "$SRC" || { echo "FAIL: 3.10 dma-buf export does not pin the module"; exit 1; }
if [ "$1" = "--mutate" ]; then
	n=0
	mut() { # name, kind (model|pin), perl -0 expression
		perl -0pe "$3" "$SRC" > "$w/m.c"
		cmp -s "$SRC" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if [ "$2" = model ]; then cut "$w/m.c"; if run > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		else if pin_ok "$w/m.c"; then echo "FAIL: mutant $1 passes"; exit 1; fi; fi
		n=$((n + 1))
	}
	mut no_reset model 's/\t\tif \(!t20_mmap_live\)\n\t\t\tmmap->used = 0;\n\t\telse if/\t\tif/'
	mut no_retreat model 's/\t\t\tmmap->used -= PAGE_ALIGN\(buf->size\);/\t\t\t;/'
	mut sdk_subtract model 's/\t\telse if \(buf->paddr \+ PAGE_ALIGN\(buf->size\) ==\n\t\t\t mmap->paddr \+ mmap->used\)\n/\t\telse\n/'
	mut no_get pin 's/\t__module_get\(THIS_MODULE\);\n//'
	mut no_put pin 's/\tmodule_put\(THIS_MODULE\);[^\n]*\n//'
	echo "check_t20_mmap_pool_1960: $n mutants die"
fi
