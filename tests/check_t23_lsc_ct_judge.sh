#!/bin/sh
# check_t23_lsc_ct_judge.sh [driver/t23]   (Lu-Fi/openimp#1047)
# Stock pike T23 1.3.0 tx-isp-t23.ko: tisp_lsc_ct_update @0x312d0 stores every CT (no range gate);
# tisp_lsc_judge_ct_update_flag @0x315a8 splits the CT into 5 parts by lsc_ct_points (<= p0 A LUT),
# rewrites the LUT on a part change and, inside a blend part (1, 3), on a CT step >= 30 K.
# The open AWB path skipped every CT < lsc_ct_points[0] (2850 K on SC2336P): at 3000 K lamps the
# LUT stayed at the CT of the startup path (different shading per restart, PSNR -3.8 dB).
# This test compiles the real helper text from the driver on the host and checks the stock decisions.
d=${1:-$(dirname "$0")/../driver/t23}
a=$d/tx_isp_t23_awb_runtime.inc; c=$d/tx_isp_t23_core.c
for f in "$a" "$c"; do [ -f "$f" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }; done
fail=0
grep -q 'result.ct >= ((uint32_t \*)(void \*)lsc_ct_points)\[0\]' "$a" && { echo "check_t23_lsc_ct_judge: AWB LSC path has the lower CT gate again"; fail=1; }
grep -q 'regtrace_t23_lsc_judge_ct_update(' "$a" || { echo "check_t23_lsc_ct_judge: AWB LSC path does not use the stock judge"; fail=1; }
upd=$(awk '/^int32_t tisp_lsc_ct_update\(uint32_t a0\)/{on=1} on{print} on&&/^}/{exit}' "$c")
echo "$upd" | grep -q 'points\[0\]' && { echo "check_t23_lsc_ct_judge: tisp_lsc_ct_update rejects CTs below lsc_ct_points[0]"; fail=1; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
{
	echo '#include <stdint.h>'; echo '#include <stdbool.h>'; echo '#include <stdio.h>'
	echo 'static uint32_t lsc_ct_points_w[4] = {2850, 3650, 4050, 6200};'
	echo '#define lsc_ct_points lsc_ct_points_w'
	awk '/^static uint32_t regtrace_t23_lsc_ct_part\(uint32_t ct\)/{on=1} on{print} on&&/^}/{on=0}
	     /^static bool regtrace_t23_lsc_judge_ct_update\(/{on2=1} on2{print} on2&&/^}/{on2=0}' "$a"
	cat <<'EOF'
static int bad;
static void t(uint32_t last, uint32_t ct, bool want, uint32_t want_last)
{
	uint32_t l = last;
	bool got = regtrace_t23_lsc_judge_ct_update(ct, &l);
	if (got != want || l != want_last) {
		printf("check_t23_lsc_ct_judge: last %u ct %u -> %d last %u, stock %d last %u\n", last, ct, got, l, want, want_last);
		bad = 1;
	}
}
int main(void)
{
	t(5000, 2778, true, 5000);   /* startup CT (T/D blend) -> 3000 K lamps: part change, A LUT */
	t(2900, 2778, true, 2900);   /* A/T blend -> below p0 */
	t(2778, 2801, false, 2801);  /* inside part 0: remembered only */
	t(2850, 2700, false, 2700);  /* p0 itself is part 0 */
	t(3000, 3029, false, 3000);  /* blend part, step 29 */
	t(3000, 3030, true, 3000);   /* blend part, step 30 */
	t(3000, 2970, true, 3000);
	t(3700, 4000, false, 4000);  /* T LUT part */
	t(6300, 9000, false, 9000);  /* D LUT part */
	t(4000, 4100, true, 4000);   /* T -> T/D blend */
	return bad;
}
EOF
} > "$t/j.c"
cc -O1 -Wall -Werror -o "$t/j" "$t/j.c" || { echo "check_t23_lsc_ct_judge: helper does not compile on the host"; exit 1; }
"$t/j" || fail=1
[ $fail -eq 0 ] && echo "check_t23_lsc_ct_judge: OK"
exit $fail
