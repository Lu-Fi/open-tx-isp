#!/bin/sh
# t31_vic_bt_2010_oracle.sh   (openimp #2010)
# T31 tx_isp_vic_start, BT601 / BT656 / BT1120: our t31_vic_bt_start (driver/t31/tx_isp_t31_vic_bt.h, built for the
# host with a logging writel) vs the stock tx_isp_vic_start of the vendor tx-isp-t31.ko in Unicorn
# (tools/ko_emu/oracle_t31_vic_bt.py): return value and the ordered VIC register writes for every bus kind, GPIO
# modes 0..3 and several sizes.  Then every mutation below must be caught.
# Always: the caller in tx_isp_vic.c must use the helper for the three kinds.
# Needs T31_OEM_KO and python3 unicorn + pyelftools, else SKIP after the source check (error with T40_ORACLE_STRICT=1).
H=$(cd "$(dirname "$0")" && pwd); R=$H/..; n=t31_vic_bt_2010_oracle
hdr=$R/driver/t31/tx_isp_t31_vic_bt.h; vic=$R/driver/t31/tx_isp_vic.c
grep -q 'if (t31_vic_bt_start(vic_regs, kind, sensor_attr->bt601bus.gpio, actual_width, actual_height)) {' "$vic" &&
	! grep -q 'BT601 config done\|BT656 config done\|BT1120 config done' "$vic" || { echo "$n: FAIL tx_isp_vic_start does not use t31_vic_bt_start for the BT kinds"; exit 1; }
KO=${T31_OEM_KO:-}
if [ ! -r "$KO" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: SKIP (T31_OEM_KO / python3 unicorn+pyelftools missing; source check ok)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
for k in 601 656 1120; do for g in 0 1 2 3; do for s in "1920 1080" "1280 720" "720 576" "65535 1" "0 0"; do echo "$k $g $s"; done; done; done > "$W/cases"
python3 "$R/tools/ko_emu/oracle_t31_vic_bt.py" "$KO" < "$W/cases" > "$W/vendor.txt" || { echo "$n: FAIL vendor run"; exit 1; }
[ "$(wc -l < "$W/vendor.txt")" = "$(wc -l < "$W/cases")" ] || { echo "$n: FAIL vendor run: case count"; exit 1; }
cat > "$W/t.c" <<'T'
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint8_t u8;
static u8 bank[0x400];
static char line[2048];
static int pos;
#define writel(v, a) (pos += sprintf(line + pos, " %x=%x", (unsigned)((u8 *)(a) - bank), (unsigned)(u32)(v)))
#include "tx_isp_t31_vic_bt.h"
int main(void)
{
	unsigned int k, g, w, h;

	while (scanf("%u %u %u %u", &k, &g, &w, &h) == 4) {
		int r;

		pos = 0; line[0] = 0;
		r = t31_vic_bt_start(bank, k, g, w, h);
		printf("%u %u %u %u: %d%s%s\n", k, g, w, h, r, pos ? "" : " ", line);
	}
	return 0;
}
T
ours() { ${HOSTCC:-cc} -Wall -I"$1" -o "$W/t" "$W/t.c" 2> "$W/cc.log" && "$W/t" < "$W/cases" > "$W/ours.txt"; }
ours "$R/driver/t31" || { head -5 "$W/cc.log"; echo "$n: FAIL host build"; exit 1; }
cmp -s "$W/vendor.txt" "$W/ours.txt" || { diff "$W/vendor.txt" "$W/ours.txt" | head -6; echo "$n: FAIL (stock != ours)"; exit 1; }
k=0; mkdir "$W/m"
while IFS= read -r m; do
	[ -n "$m" ] || continue
	sed "$m" "$hdr" > "$W/m/tx_isp_t31_vic_bt.h"
	cmp -s "$hdr" "$W/m/tx_isp_t31_vic_bt.h" && { echo "$n: FAIL mutation did not apply: $m"; exit 1; }
	ours "$W/m" || { echo "$n: FAIL mutation does not build: $m"; exit 1; }
	cmp -s "$W/vendor.txt" "$W/ours.txt" && { echo "$n: FAIL mutation not detected: $m"; exit 1; }
	k=$((k + 1))
done <<'M'
/writel(2, r + 0x0);/d
s/writel(2, r + 0x0);/writel(1, r + 0x0);/
s/if (gpio != 0)/if (gpio > 1)/
s/if (gpio > 1)/if (gpio > 2)/
s/gpio == 0 ? 0x800c8000 : 0x88060820/gpio == 1 ? 0x800c8000 : 0x88060820/
s/writel(kind == 656 ? 0 : 4, r + 0xc);/writel(kind == 656 ? 4 : 0, r + 0xc);/
/^		if (kind == 656)$/,/^			writel(0, r + 0xc);$/d
s/writel((width << 1) | 0x100000, r + 0x18);/writel(width << 1, r + 0x18);/
s/writel(0x200, r + 0x1d4);/writel(0x200, r + 0x1d8);/
s/writel(0x1b8, r + 0x1c);/writel(0x1b8, r + 0x20);/
M
echo "$n: ok (stock == ours in $(wc -l < "$W/cases") cases, vendor ko md5 $(md5sum "$KO" | cut -c1-8), $k mutations detected)"
