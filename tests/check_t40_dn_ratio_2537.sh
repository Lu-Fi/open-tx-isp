#!/bin/sh
# check_t40_dn_ratio_2537.sh [--mutate] [driver/t40]   (openimp #2537)
# The DRC and DPC strength of SetModule_Ratio stay across a T40 day/night switch: after the ADR / DPC block took the new
# bank the user's ratio is applied again (beyond vendor: stock tisp_s_drc_ratio 0x5c8e0 / tisp_s_dpc_ratio 0x445cc run
# from tisp_s_module_ratio_attr only).  Host run of the two blocks cut out of the real day/night function.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t40}; f=$d/tx_isp_t40_recovered.c; n=check_t40_dn_ratio_2537
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
static uint32_t tisp_tattr; static int regtrace_t40_adr_active, regtrace_t40_dpc_active; static char lg[64];
#define REGTRACE_T40_DN_STEP(call) do { subret = (int)(call); if (subret && !ret) ret = subret; } while (0)
static int t40_adr_dn_refresh(void) { strcat(lg, "A"); return 0; }
static int t40_dpc_dn_refresh(void) { strcat(lg, "D"); return 0; }
static int t40_adr_drc_ratio(void) { strcat(lg, "a"); return 0; }
static int tisp_s_dpc_ratio(uint32_t s) { strcat(lg, s ? "?" : "d"); return 0; }
#include "fn.h"
static int run(void)
{
	int ret = 0, subret = 0;
	lg[0] = 0;
#include "blk.h"
	return ret | subret;
}
static uint8_t *t;
static void set(int e, uint32_t en, uint8_t v) { *(uint32_t *)(void *)(t + 832 + 8 * e) = en; t[836 + 8 * e] = v; }
static int is(int a, int p, const char *w) { regtrace_t40_adr_active = a; regtrace_t40_dpc_active = p; run(); if (strcmp(lg, w)) printf("got %s want %s\n", lg, w); return strcmp(lg, w) != 0; }
int main(void)
{
	int bad = 0, e;
	t = mmap((void *)0x10000000, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	bad |= is(1, 1, "AD");				/* no tuning block */
	tisp_tattr = (uint32_t)(uintptr_t)t;
	for (e = 0; e < 16; e++) set(e, 0, 128);
	bad |= is(1, 1, "AD");
	set(2, 1, 255); bad |= is(1, 1, "AaD"); bad |= is(0, 1, "D");
	set(3, 1, 0); bad |= is(1, 1, "AaDd"); bad |= is(1, 0, "Aa");
	set(2, 1, 128); bad |= is(1, 1, "ADd");
	set(3, 0, 40); bad |= is(1, 1, "AD");		/* not enabled */
	set(0, 1, 9); set(1, 1, 9); set(4, 1, 9); bad |= is(1, 1, "AD");
	return bad;
}
C
check() {
	awk '/^static uint32_t t40_module_ratio_user\(/{p=1} p{print} p&&/^}/{exit}' "$1" > "$W/fn.h"
	awk '/^static int regtrace_t40_refresh_daynight_pipeline\(void\)$/{p=1} p' "$1" |
		awk '/^    if \(regtrace_t40_(adr|dpc)_active\)/{b=1; one=!/{$/} b{print} b&&(/^    }$/||(one&&/;$/)){b=0} /^}/{exit}' > "$W/blk.h"
	[ -s "$W/fn.h" ] && [ -s "$W/blk.h" ] && ${CC:-cc} -w -I"$W" -o "$W/t" "$W/t.c" 2>/dev/null && "$W/t"
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		if check "$W/m.c" > /dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
s/^            REGTRACE_T40_DN_STEP(t40_adr_drc_ratio());/            ;/
s/^            REGTRACE_T40_DN_STEP(tisp_s_dpc_ratio(0)); .*/            ;/
s/if (t40_module_ratio_user(2) != 128U)/if (t40_module_ratio_user(3) != 128U)/
s/if (t40_module_ratio_user(3) != 128U)/if (1)/
s/(t + 832 + 8 \* entry) ? t\[836 + 8 \* entry\] : 128U;/(t + 832 + 8 * entry) ? 128U : t[836 + 8 * entry];/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
