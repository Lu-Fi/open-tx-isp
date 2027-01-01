#!/bin/sh
# openimp #2740: which zones the stock white balance of T10 / T20 averages (awb_calc_avg_weighted_gr_gb_mesh): 5 = only those
# near light source 0, 6 = all but those, 7 = all in the box.  The block of the driver against the branches of the stock
# modules (T10 0x2cd40 to 0x2ce10, T20 0x2d4c0 to 0x2d590).  --mutate: the two sides of avg_a < avg_b swapped must be red.
set -e
d=$(cd "$(dirname "$0")" && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
run() {
	{
		echo '#include <stdio.h>'
		echo 'static int ours(unsigned zones, unsigned near0, unsigned avg_a, unsigned avg_b, unsigned ct) { int mode;'
		awk '/^	if \(\(zones >> 3\) < near0\) \{/{f=1} f{print} f&&/^	}$/{exit}' "$1"
		cat <<'C'
	return mode; }
static int stock(unsigned zones, unsigned near0, unsigned a, unsigned b, unsigned ct)
{
	if (!((zones >> 3) < near0)) {		/* beqz 2cd48 -> 2cdf0 */
		if (!near0) return 7;		/* 2cdf0 */
	} else if (a < b) {			/* 2cd50 not taken */
		if (ct < 101) return 7;		/* 2cd58 */
		return ct < 901 ? 5 : 6;	/* 2cd64 */
	}
	return ct < 901 ? 7 : 6;		/* 2cdfc */
}
int main(void)
{
	static const unsigned n[] = { 0, 1, 28, 29, 225 }, c[] = { 0, 100, 101, 500, 900, 901, 5000 }, s[] = { 15, 50, 83 };
	unsigned i, j, k, l, bad = 0;
	for (i = 0; i < 5; i++) for (j = 0; j < 7; j++) for (k = 0; k < 3; k++) for (l = 0; l < 3; l++) {
		int o = ours(225, n[i], s[k], s[l], c[j]), v = stock(225, n[i], s[k], s[l], c[j]);
		if (o != v && !bad++) printf("RED near %u, shares %u / %u, limit %u: zones %d, stock %d\n", n[i], s[k], s[l], c[j], o, v);
	}
	return bad != 0;
}
C
	} > "$w/t.c"
	${HOSTCC:-cc} -O1 -w -o "$w/t" "$w/t.c" && "$w/t"
}
F=$d/../driver/t20/tx_isp_t20_firmware.c
run "$F"
if [ "$1" = --mutate ]; then
	sed '/^	if ((zones >> 3) < near0) {/,/^	}$/s/avg_a < avg_b/avg_b <= avg_a/' "$F" > "$w/m.c"
	if run "$w/m.c" > /dev/null; then echo "FAIL: mutant passes"; exit 1; fi
fi
echo "check_t20_awb_zone_mode_2740: ok"
