#!/bin/sh
# check_t23_ae_depth_1704.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#1704, beyond vendor)
# _exp_parameter[10] of the bin is loop count and slot index of the AE delay lines (stock tx-isp-t23.ko 0x4ab88, 0x4ac84,
# 0x4ad78: no bound).  The lifted process must store the bounded value in EffectFrame, and slot depth + 1 / depth must
# lie inside the real arrays.  The AE debug page is a static buffer.  --mutate: every source mutant must fail.
N=check_t23_ae_depth_1704
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-$(dirname "$0")/../driver/t23}; A=$D/tx_isp_t23_ae_oem.inc; G=$D/tx_isp_t23_ae_oem_glue.inc
[ -r "$A" ] && [ -r "$G" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) && $0 !~ /;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {	# run <ae.inc> <glue.inc>
	# the word loaded from _exp_parameter + 40 (0x14034178 = 0x14030000 + 16824) goes through the bound into EffectFrame (0x1901f264)
	body "$1" 'uint64_t LA_tisp_ae0_process_impl(uint32_t r_a0' | awk '
		/r_v0 = \(uint32_t\)t23_ae_delay_depth\(\(int32_t\)\*\(uint32_t \*\)\(uintptr_t\)LIFT_XLATE\(r_v0 \+ \(uint32_t\)16824\)\);/{b=1; next}
		/LIFT_XLATE\(r_v0 \+ \(uint32_t\)16824\)/{raw=1}
		/LIFT_XLATE\(r_s0 \+ \(uint32_t\)-3484\) = r_v0;/{if (b) ok=1}
		b && !ok && /r_v0 = /{b=0}
		END{exit !(ok && !raw)}' || { echo "$N: EffectFrame takes the raw bin word"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#define noinline
#define __aligned(n)
EOF
	grep -E '^static uint8_t oem_(ev0|ad0|ag0|dg0)_cache\[' "$1"
	grep '^#define T23_AE_DELAY_MAX' "$1"; body "$1" 'int32_t t23_ae_delay_depth('
	grep '^static void \*t23_aelift_buf;\|^static uint32_t t23_aelift_show\[' "$2"
	body "$2" 'void *t23_aelift_kmalloc(uint32_t size)'
	cat <<'EOF'
int main(void)
{
	static const int32_t in[] = { INT_MIN, -1, 0, 1, 2, 7, 8, 9, 10, 100, INT_MAX }, want[] = { 0, 0, 0, 1, 2, 7, 8, 8, 8, 8, 8 };
	unsigned i, m = 0;
	for (i = 0; i < sizeof(in) / 4; i++) {
		unsigned d = (unsigned)t23_ae_delay_depth(in[i]);
		if (d != (unsigned)want[i]) { printf("depth %d -> %u\n", in[i], d); return 1; }
		if (d > m) m = d;
	}
	if ((m + 2) * 8 > sizeof(oem_ev0_cache) || (m + 2) * 4 > sizeof(oem_ad0_cache) || (m + 1) * 4 > sizeof(oem_ag0_cache) || (m + 1) * 4 > sizeof(oem_dg0_cache)) { printf("slot outside the arrays\n"); return 1; }
	if (!t23_aelift_kmalloc(0x3580) || t23_aelift_kmalloc(0x3584) || sizeof(t23_aelift_show) != 0x3580) { printf("debug page\n"); return 1; }
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { echo "$N: model does not build"; return 3; }
	"$W/m"
}
if [ $mut -eq 0 ]; then run "$A" "$G" || exit 1; echo "$N: OK"; exit 0; fi
run "$A" "$G" > /dev/null || { echo "$N: base already fails"; exit 1; }
bad=0
m() {	# name a|g sed-expr
	cp "$A" "$W/a.inc"; cp "$G" "$W/g.inc"; sed -i "$3" "$W/$2.inc"
	cmp -s "$A" "$W/a.inc" && cmp -s "$G" "$W/g.inc" && { echo "$N: mutation '$1' does not apply"; bad=1; return; }
	run "$W/a.inc" "$W/g.inc" > /dev/null; [ $? -eq 1 ] || { echo "$N: mutation '$1' NOT caught"; bad=1; }
}
m raw a 's/t23_ae_delay_depth((int32_t)\*(uint32_t/(*(uint32_t/'
m max9 a 's/T23_AE_DELAY_MAX	8/T23_AE_DELAY_MAX	9/'
m negative a 's/if (depth < 0)/if (0)/'
m nomax a 's/depth > T23_AE_DELAY_MAX ?/0 ?/'
m nosize g 's/if (size > sizeof(t23_aelift_show))/if (0)/'
[ $bad -eq 0 ] && echo "$N: 5 mutations caught"; exit $bad
