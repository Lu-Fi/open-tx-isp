#!/bin/sh
# check_t41_wdr_ev_2156.sh [--mutate]   (openimp #2156 B2-02, B3-01)
# The vendor AE pushes the exposure of a WDR sensor mode as events 6 (long EV), 10 (short EV) and 8 (short gain); the driver
# dropped all three, so tisp_wdr_process ran with exposure 0.  Now 8 and 10 reach their stock handlers through the queue and
# the long EV goes to tisp_wdr_long_ev_update unless the WDR block is bypassed (stock tisp_long_ev_update 0x1dc14, TOP bypass
# bit 3).  Host run of the real vae_x_tisp_event_push() with the real three WDR / fan-out receivers behind it.
# Source: tisp_ae_init puts the start-frame counters into the AE cache (stock 0x2904c / 0x2905c, s4 = ae_cache[ch]).
mut=0; [ "$1" = --mutate ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; n=check_t41_wdr_ev_2156
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64;
#define BIT(x) (1U << (x))
enum { T41_GATE_STG, T41_GATE_SEV };
static bool t41_gate_take(int g) { (void)g; return false; }
static uint32_t top_bypass_global[2], ev_wdr_l[4], ev_wdr_s[4], wdr_ev_changed, force_triger, stgain_last[2], sev_last[2];
static u32 t41_vae_events, vae_events_seen, vae_events_dropped, dfg, blc, dpc, other;
static int32_t tisp_blc_again_update(uint32_t c, uint32_t f, uint32_t g) { blc = c << 30 | f << 28 | g; return 0; }
static int32_t tisp_dpc_s_gain_update(uint32_t c, uint32_t f, uint32_t g) { dpc = c << 30 | f << 28 | g; return 0; }
static u32 vae_lw(u32 a, int s) { (void)s; return *(u32 *)(uintptr_t)a; }
static bool t41_dfg_event(u32 c, u32 id, u32 ev) { (void)c; (void)ev; dfg |= BIT(id); return id == 3; }
#include "fn.inc"
static int tisp_event_push(uint32_t ch, uintptr_t src)	/* queue + tisp_event_process: callback(ch, arg3, arg0, arg1) */
{
	u32 *e = (u32 *)src;

	switch (e[2]) {
	case 8: tisp_short_tgain_update(ch, e[7], e[4], e[5]); break;
	case 10: tisp_short_ev_update(ch, e[7], e[4], e[5]); break;
	default: other++;
	}
	return 0;
}
#include "push.inc"
static u32 ev[12];
static void push(u32 ch, u32 id, u64 v) { memset(ev, 0, sizeof(ev)); ev[2] = id; ev[4] = (u32)v; ev[5] = v >> 32; vae_x_tisp_event_push(ch, (u32)(uintptr_t)ev, 0, 0, 0); }
#define T(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
int main(void)
{
	int bad = 0;

	push(0, 6, 0x123456789000ULL); T(ev_wdr_l[0] == (u32)(0x123456789000ULL >> 10) && ev_wdr_l[1] == 0x123456789000ULL >> 42 && wdr_ev_changed);
	push(1, 6, 77 << 10); T(ev_wdr_l[2] == 77 && ev_wdr_l[3] == 0 && ev_wdr_l[0] == (u32)(0x123456789000ULL >> 10));
	wdr_ev_changed = 0; push(0, 10, 0x700000400ULL); T(ev_wdr_s[0] == 0x01c00001 && ev_wdr_s[1] == 0 && wdr_ev_changed);
	push(0, 8, 0x54321); T(blc == (1U << 28 | 0x54321) && dpc == (1U << 28 | 0x54321));
	top_bypass_global[0] = 8; wdr_ev_changed = 0;		/* WDR block bypassed: a linear mode sees no change */
	push(0, 6, 5 << 10); push(0, 10, 6 << 10); push(0, 8, 7);
	T(!wdr_ev_changed && ev_wdr_l[0] != 5 && ev_wdr_s[0] != 6 && blc != (1U << 28 | 7));
	push(1, 6, 9 << 10); T(ev_wdr_l[2] == 9);		/* each channel has its own bypass word */
	T(!other && (dfg & (BIT(6) | BIT(8) | BIT(10))) == (BIT(6) | BIT(8) | BIT(10)));
	push(0, 4, 1); push(0, 5, 1); T(!other); push(0, 3, 1); T(other == 1);	/* 4 / 5: the gain fan-out of the driver */
	return bad;
}
C
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {	# $1 recovered.c, $2 vae.h
	for x in 'int32_t tisp_wdr_long_ev_update(' 'int32_t tisp_wdr_short_ev_update(' 'int32_t tisp_short_tgain_update(' 'int32_t tisp_short_ev_update('; do fn "$1" "$x"; done > "$W/fn.inc"
	fn "$2" 'static u64 vae_x_tisp_event_push(' > "$W/push.inc"
	${CC:-cc} -O1 -Wall -no-pie -fno-pie -I"$W" -o "$W/t" "$W/t.c" 2> "$W/cc.log" || { cat "$W/cc.log"; return 1; }
	timeout 10 "$W/t" || { echo "$n: the WDR blocks do not get the AE exposure"; return 1; }
	fn "$1" 'int64_t tisp_ae_init(uint32_t channel, uintptr_t par)' > "$W/i.inc"
	for x in 1664 1665; do
		grep -qF "((uint8_t *)cache)[$x] = *(uint32_t *)(info[0] + 1648) + 1;" "$W/i.inc" || { echo "$n: start-frame counter $x is not in the AE cache"; return 1; }
	done
	! grep -q 'state\[166[45]\]' "$W/i.inc" || { echo "$n: start-frame counter written into the state block"; return 1; }
}
f=$D/tx_isp_t41_recovered.c; v=$D/tx_isp_t41_vae.h
run "$f" "$v" || exit 1
echo "$n: ok"
[ $mut = 1 ] || exit 0
k=0
for m in 'v:s/if (id == 8 || id == 10)/if (id == 10)/' 'v:s/if (id == 8 || id == 10)/if (id == 8)/' 'v:s/if (id == 6 \&\& x0 < 2/if (0/' \
	'v:s/ \&\& !(((uint32_t \*)(void \*)top_bypass_global)\[x0\] \& 8U)//' 'v:s/top_bypass_global)\[x0\]/top_bypass_global)[0]/' \
	'v:s/vae_lw(x1 + 16, 5), vae_lw(x1 + 20, 5)/vae_lw(x1 + 20, 5), vae_lw(x1 + 16, 5)/' 's:s/((uint8_t \*)cache)\[1664\]/state[1664]/' \
	's:s/((uint8_t \*)cache)\[1665\]/state[1665]/'; do
	cp "$f" "$W/m.c"; cp "$v" "$W/m.h"
	case $m in v:*) sed -i "${m#v:}" "$W/m.h";; *) sed -i "${m#s:}" "$W/m.c";; esac
	cmp -s "$W/m.c" "$f" && cmp -s "$W/m.h" "$v" && { echo "$n: mutant did not apply: $m"; exit 1; }
	run "$W/m.c" "$W/m.h" >/dev/null 2>&1 && { echo "$n: mutant survived: $m"; exit 1; }
	k=$((k + 1))
done
echo "$n: $k mutants killed"
