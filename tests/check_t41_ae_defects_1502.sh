#!/bin/sh
# check_t41_ae_defects_1502.sh [driver/t41/tx_isp_t41_ae_c.inc]   (Lu-Fi/openimp#1502, beyond vendor, user OK 2026-12-16)
# 1. host test of t41ae_deflick_n / t41ae_deflick_find (deflick_n 0 / 255 / above the table, bounded search)
# 2. source guard: clamped count, no 16-bit wrap of k, no 8-bit wrap of j, thresholds copied with 8 bytes
# 3. mutants: every guard removed must be caught
f=${1:-$(dirname "$0")/../driver/t41/tx_isp_t41_ae_c.inc}
[ -f "$f" ] || { echo "usage: $0 [tx_isp_t41_ae_c.inc]" >&2; exit 2; }
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT

check() { # file -> 0 ok
	g=$1
	{
		printf '#include <stdint.h>\n#include <stdio.h>\ntypedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;\n'
		sed -n '/^#define T41AE_DFK_MAX/p' "$g"
		sed -n '/^static u32 t41ae_deflick_n(/,/^}/p;/^static u32 t41ae_deflick_find(/,/^}/p' "$g"
		cat <<'C'
int main(void)
{
	u16 per[120]; u32 i, r[8];
	for (i = 0; i < 120; i++) per[i] = 100 * (i + 1);
	r[0] = t41ae_deflick_n(0); r[1] = t41ae_deflick_n(1); r[2] = t41ae_deflick_n(119); r[3] = t41ae_deflick_n(120); r[4] = t41ae_deflick_n(255);
	r[5] = t41ae_deflick_find(per, 0, 119, 1000000);	/* never above: ends one past k */
	r[6] = t41ae_deflick_find(per, 0, 119, 250);		/* 250 < per[2] = 300 */
	r[7] = t41ae_deflick_find(per, 2, 4, 1000);		/* 800 <= 1000 < 1200 */
	printf("%u %u %u %u %u %u %u %u\n", r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
	return 0;
}
C
	} > $tmp/h.c
	gcc -w -o $tmp/h $tmp/h.c 2>/dev/null && [ "$($tmp/h)" = "0 1 119 119 119 120 2 2" ] || { echo "host test of the deflicker helpers wrong"; return 1; }
	a=$(sed -n '/^static void t41ae_ev_alloc_calc(/,/^}/p' "$g")
	printf '%s\n' "$a" | grep -q 'n = t41ae_deflick_n(st->deflick_n);' || { echo "deflick_n not clamped"; return 1; }
	printf '%s\n' "$a" | grep -q 'if (k <= 1) {' || { echo "k below 1 not stopped"; return 1; }
	printf '%s\n' "$a" | grep -q '0xffff' && { echo "k wraps at 16 bit"; return 1; }
	printf '%s\n' "$a" | grep -q 't41ae_deflick_find(period, sh, k, time)' || { echo "search not bounded"; return 1; }
	sed -n '/^static u32 t41ae_deflick_find(/,/^}/p' "$g" | grep -q '& 255' && { echo "j wraps at 8 bit"; return 1; }
	h=$(sed -n '/^static void t41ae_api_long_process(/,/^}/p' "$g")
	printf '%s\n' "$h" | grep -q 'thr), 8);' || { echo "thresholds not copied with 8 bytes"; return 1; }
	printf '%s\n' "$h" | grep -q ', 16);' && { echo "16-byte copy"; return 1; }
	return 0
}

check "$f" || { echo "FAIL: T41 AE defect guards (#1502)"; exit 1; }
n=0
mut() { # sed-expr
	n=$((n + 1)); sed "$1" "$f" > $tmp/m.inc
	cmp -s "$f" $tmp/m.inc && { echo "mutant $n does not change the file"; exit 1; }
	check $tmp/m.inc >/dev/null 2>&1 && { echo "FAIL: mutant $n survived: $1"; exit 1; }
}
mut 's/return n > T41AE_DFK_MAX ? T41AE_DFK_MAX : n;/return n;/'
mut 's/n = t41ae_deflick_n(st->deflick_n);/n = st->deflick_n;/'
mut 's/if (k <= 1) {/if (!(k = (k - 1) \& 0xffff)) {/'
mut 's/for (j = 1; j <= k; j++)/for (j = 1; j <= k; j = (j + 1) \& 255)/'
mut 's/thr), 8);/thr), 16);/'
mut 's/t41ae_deflick_find(period, sh, k, time)/1/'
echo "ok: T41 AE defect guards (#1502), $n mutants caught"
