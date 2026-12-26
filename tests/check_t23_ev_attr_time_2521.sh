#!/bin/sh
# check_t23_ev_attr_time_2521.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2521)
# GetExpr / GetEVAttr exposure time = lines * line time for every integration time.  Stock (tx-isp-t23.ko 0x66288,
# mul) and the old code took lines * 1000000 in 32 bits: from 4295 lines on (10 fps in the dark) 4.4 ms instead of
# 99.9 ms.  Host model: the real body of t23_aelift_g_ev_attr with a plain 64 / 64 division helper.
N=check_t23_ev_attr_time_2521
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); F=${1:-$H/../driver/t23}/tx_isp_t23_ae_oem_glue.inc
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}; command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
model() {
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define noinline
#define __used
static uint32_t ctrls[64]; static uint8_t *oem_tisp_ae_ctrls = (uint8_t *)ctrls;
static uint8_t oem_sensor_info[0x60] __attribute__((aligned(4)));
static uint32_t g_den;
#define LA_tisp_log2_fixed_to_fixed(...) 0U
#define LA_fix_point_mult2_32(...) 0U
/* the last argument is the 32-bit address of the denominator: g_den here */
static uint64_t LA_fix_point_div_64(uint32_t q, uint32_t z, uint32_t lo, uint32_t hi, uint32_t p)
{ (void)q; (void)z; (void)p; return (((uint64_t)hi << 32) | lo) / g_den; }
EOF
	awk '/^static noinline __used uint32_t t23_aelift_g_ev_attr\(uint32_t \*w\)$/{p=1} p{print} p&&/^}/{exit}' "$1"
	cat <<'EOF'
int main(void)
{
	static const uint32_t it[] = { 1, 1794, 2994, 4294, 4295, 4494, 65535 };
	uint32_t w[64], fps[] = { 25, 15, 10, 1 }; unsigned i, k; int bad = 0;
	for (k = 0; k < 4; k++) for (i = 0; i < 7; i++) {
		uint32_t vts = 45000 / fps[k]; uint64_t want;
		memset(w, 0, sizeof(w)); ctrls[3] = it[i];
		*(uint32_t *)(oem_sensor_info + 0x30) = fps[k] << 16 | 1; *(uint16_t *)(oem_sensor_info + 0x4a) = (uint16_t)vts;
		g_den = fps[k] * (uint16_t)vts; want = (uint64_t)it[i] * 1000000U / g_den;
		t23_aelift_g_ev_attr(w);
		if (w[4] != (uint32_t)want) { if (!bad) printf("%u lines at %u fps: %u us, want %u\n", it[i], fps[k], w[4], (uint32_t)want); bad = 1; }
	}
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}
out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (exposure time right up to 65535 lines)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r l m; do
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.inc"
	cmp -s "$W/mut.inc" "$F" && { echo "$N: mutation $l does not apply"; exit 1; }
	o=$(model "$W/mut.inc"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $l killed ($(printf '%s\n' "$o" | head -1))"; else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
stock_32bit|s/num = (uint64_t)w\[0\] \* 1000000U \*/num = (uint64_t)(w[0] * 1000000U) */
high_word_lost|s/(uint32_t)(num >> 32),/0U,/
MUT
[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
