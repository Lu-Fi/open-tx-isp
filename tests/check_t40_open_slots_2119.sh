#!/bin/sh
# check_t40_open_slots_2119.sh [--mutate] [driver/t40]   (openimp #2119)
# T40 /dev/tx-isp: the first open never shows an empty subdev slot to tx_isp_notify (stock clears no slot, 0x10f34..).
# The real functions run on the host; after every memset and every store the three slots must hold their subdevs.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_t40_open_slots_2119
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep -E '^#define REGTRACE_TX_ISP_SUBDEV_SLOT(0|S_END|_FS|_SENSOR) |^#define REGTRACE_TX_ISP_CONTEXT_SIZE ' "$1"
	  echo '#define memset(p, v, n) hook_memset(p, v, n)'
	  fn "$1" 'static void regtrace_sync_tx_isp_slots('; fn "$1" 'static void regtrace_prepare_tx_isp_context('; } > "$W/body.inc"
	cat > "$W/h.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static unsigned char regtrace_tx_isp_context[0x0c + 308] __attribute__((aligned(4)));
static unsigned char regtrace_tx_isp_file_shadow[0x100] __attribute__((aligned(4)));
static void *regtrace_core_subdev = (void *)0x1110, *regtrace_fs_subdev = (void *)0x2220, *regtrace_sensor_subdev = (void *)0x3330;
static int bad, calls;
static uint32_t rd(unsigned o) { uint32_t v; memcpy(&v, regtrace_tx_isp_context + o, 4); return v; }
static void slots(const char *w)
{
	if (rd(0x3c) != 0x1110 || rd(0x4c) != 0x2220 || rd(0x78) != 0x3330) { printf("FAIL slot empty after %s\n", w); bad = 1; }
}
static void hook_memset(void *p, int v, size_t n) { (memset)(p, v, n); calls++; slots("a memset"); }
#include "body.inc"
#undef memset
int main(void)
{
	unsigned i;

	memset(regtrace_tx_isp_context, 0x5a, sizeof(regtrace_tx_isp_context));
	regtrace_sync_tx_isp_slots();
	regtrace_prepare_tx_isp_context();
	slots("the open");
	if (sizeof(regtrace_tx_isp_context) != REGTRACE_TX_ISP_CONTEXT_SIZE) { printf("FAIL context size\n"); bad = 1; }
	for (i = 0; i < sizeof(regtrace_tx_isp_context); i++)
		if ((i < 0x3c || i >= 0x7c) && regtrace_tx_isp_context[i]) { printf("FAIL byte %#x not cleared\n", i); return 1; }
	if (calls < 3) { printf("FAIL %d memsets\n", calls); bad = 1; }
	return bad;
}
C
	${CC:-cc} -O1 -w -I"$W" "$W/h.c" -o "$W/h" || { echo "$n: host build failed"; return 2; }
	"$W/h"
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0; t=0
	while IFS= read -r m; do
		t=$((t + 1)); sed "$m" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "$n: mutant $t changes nothing: $m"; continue; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "$n: mutant $t survived: $m"
	done <<'M'
s/^    memset(regtrace_tx_isp_context, 0, REGTRACE_TX_ISP_SUBDEV_SLOT0);/    memset(regtrace_tx_isp_context, 0, sizeof(regtrace_tx_isp_context));/
s/^    memset(regtrace_tx_isp_context, 0, REGTRACE_TX_ISP_SUBDEV_SLOT0);/    memset(regtrace_tx_isp_context, 0, 0x38);/
s/^    memset(regtrace_tx_isp_context + REGTRACE_TX_ISP_SUBDEV_SLOTS_END, 0,$/    memset(regtrace_tx_isp_context + 0x74, 0,/
s/(REGTRACE_TX_ISP_SUBDEV_SLOT0 + 16 \* 4)$/(REGTRACE_TX_ISP_SUBDEV_SLOT0 + 17 * 4)/
M
	[ $k = $t ] || exit 1
	echo "$n: $k/$t mutants killed"
fi
echo "$n: ok"
