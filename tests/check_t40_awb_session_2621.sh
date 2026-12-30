#!/bin/sh
# check_t40_awb_session_2621.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2621)
# T40: the AWB working block starts from the defaults in every session, like stock (tisp_awb_main_deinit frees it at the session
# end, tisp_awb_main_init copies .data).  Before, the zone history of the last session stayed: 3046 K in the first session
# after the module load, 2850 K in all later ones at 3000 K (stock 3000 to 3010 K).  Host run of the real function.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; s=$d/tx_isp_t40_recovered.c; N=check_t40_awb_session_2621
[ -f "$s" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
cat > "$T/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
static unsigned char stMainAwbInterOri[60328];
static uintptr_t stMainAwbInter;
static int allocs, fail;
static uintptr_t private_vmalloc(uintptr_t n) { if (fail || n != 60328) return 0; allocs++; return (uintptr_t)memset(malloc(n), 0x5a, n); }
#include "fn.inc"
int main(void)
{
	unsigned int i, s;

	for (i = 0; i < sizeof(stMainAwbInterOri); i++)
		stMainAwbInterOri[i] = (unsigned char)(i * 7 + 1);
	fail = 1;
	if (regtrace_awb_main_inter_alloc() || stMainAwbInter)
		return puts("FAIL: a failed allocation is not reported"), 1;
	fail = 0;
	for (s = 1; s <= 3; s++) {
		if ((uintptr_t)regtrace_awb_main_inter_alloc() != stMainAwbInter || !stMainAwbInter)
			return puts("FAIL: no block"), 1;
		if (memcmp((void *)stMainAwbInter, stMainAwbInterOri, sizeof(stMainAwbInterOri)))
			return printf("FAIL: session %u starts with the AWB state of the last one\n", s), 1;
		memset((void *)stMainAwbInter, 0xee, sizeof(stMainAwbInterOri));	/* the AWB worked */
	}
	return allocs == 1 ? 0 : (puts("FAIL: a block is lost with every session"), 1);
}
C
run() { # source
	awk '/^static void \*regtrace_awb_main_inter_alloc\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.inc"
	[ -s "$T/fn.inc" ] || { echo "function not found"; return 3; }
	grep -q 'if (!regtrace_awb_main_inter_alloc())' "$d/tx_isp_t40_vawb.h" || { echo "FAIL: the AWB init does not call it"; return 1; }
	${HOSTCC:-cc} -std=gnu11 -O1 -w -I"$T" -o "$T/t" "$T/t.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/t"
}
run "$s" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	sed "/^static void \*regtrace_awb_main_inter_alloc(void)$/,/^}/$m" "$s" > "$T/m.c"
	cmp -s "$s" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m.c") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
s/^    return memcpy(.*/    return (void *)stMainAwbInter;/
s/^    if (!stMainAwbInter)$/    if (1)/
s/sizeof(stMainAwbInterOri));$/60000);/
s/^        return NULL;/        return (void *)1;/
EOF
echo "$N: $k/$k mutations killed"
