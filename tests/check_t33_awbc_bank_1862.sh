#!/bin/sh
# check_t33_awbc_bank_1862.sh [driver] [--mutate]   (Lu-Fi/openimp#1862)
# T33 AWB work: the dn_vis observer must read the statistics bank that awbc_stat_cached invalidated (register
# 0x1608c & 3), not the bank index latched in the interrupt (num_stat).  Host run of the driver's own lines:
# awbc_stat_cached and the t33_awb_dn_vis call are cut out of tx_isp_t33_awbc.c and run with the register at
# bank r and the latched index at n for all 16 (r, n): synced bank == observed bank == r.
d=${1:-$(dirname "$0")/../driver}
CC=${CC:-cc}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver
	self=$0; bad=0
	mut() { t=$(mktemp -d); cp -r "$d" "$t"/driver; sed -i "$2" "$t/driver/$1"; sh "$self" "$t/driver" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $3 not caught"; bad=1; }; rm -rf "$t"; }
	mut t33/tx_isp_t33_awbc.c 's/bank + cur \* AWBC_STAT_ONE, ACCESS_ONCE(dn_vis)/bank + (num \& 3) * AWBC_STAT_ONE, ACCESS_ONCE(dn_vis)/' latched
	mut t33/tx_isp_t33_awbc.c 's/t32_hw_stat_sync(c + \*cur \* AWBC_STAT_ONE/t32_hw_stat_sync(c + 0 * AWBC_STAT_ONE/' sync0
	mut t33/tx_isp_t33_awbc.c 's/^\t\*cur = t33_hw_rd(0x1608c) & 3;$/\t*cur = t33_hw_rd(0x1608c) \& 1;/' mask
	[ $bad -eq 0 ] && echo "check_t33_awbc_bank_1862: mutations caught"
	exit $bad
fi
f=$d/t33/tx_isp_t33_awbc.c
[ -f "$f" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^#define AWBC_STAT_ONE/ {p=1} p {print} p && /^}/ {exit}' "$f" > "$w/fn.h"
grep -F 't33_awb_dn_vis(&ai.a, bank + ' "$f" | head -1 > "$w/call.h"
[ -s "$w/fn.h" ] && [ -s "$w/call.h" ] || { echo "check_t33_awbc_bank_1862: FAIL (awbc_stat_cached or the dn_vis call not found)"; exit 1; }
cat > "$w/t.c" <<'C'
#include <stdio.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint32_t u32;
#define CONFIG_MIPS 1
#define CKSEG0ADDR(x) (x)
#define CPHYSADDR(x) (x)
#define ACCESS_ONCE(x) (x)
static u32 reg; static const u8 *synced, *seen; static u32 synced_len;
static u32 t33_hw_rd(u32 r) { return r == 0x1608c ? reg : 0xffffffffU; }
static void t32_hw_stat_sync(const u8 *p, u32 n) { synced = p; synced_len = n; }
static struct { int a; } ai; static unsigned int dn_vis = 1;
static void t33_awb_dn_vis(void *a, const u8 *p, unsigned int m) { (void)a; (void)m; seen = p; }
#include "fn.h"
int main(void)
{
	static u8 buf[4 * AWBC_STAT_ONE];
	u32 r, num, cur; const u8 *bank; int bad = 0;
	for (r = 0; r < 4; r++)
		for (num = 0; num < 4; num++) {
			reg = 0x40 | r; synced = seen = 0; cur = 9;
			bank = awbc_stat_cached(buf, &cur);
#include "call.h"
			if (bank != buf || synced != buf + r * AWBC_STAT_ONE || synced_len != AWBC_STAT_ONE || seen != synced) {
				printf("reg bank %u latched %u: synced bank %ld, dn_vis bank %ld\n", r, num,
				       synced ? (long)(synced - buf) / (long)AWBC_STAT_ONE : -1L,
				       seen ? (long)(seen - buf) / (long)AWBC_STAT_ONE : -1L);
				bad = 1;
			}
		}
	return bad;
}
C
$CC -O1 -w -I "$w" -o "$w/t" "$w/t.c" 2> "$w/err" || { head -5 "$w/err"; echo "check_t33_awbc_bank_1862: FAIL (awbc_stat_cached does not hand out the invalidated bank)"; exit 1; }
"$w/t" > "$w/out" || { head -4 "$w/out"; echo "check_t33_awbc_bank_1862: FAIL (dn_vis does not read the invalidated bank)"; exit 1; }
echo "check_t33_awbc_bank_1862: OK"
