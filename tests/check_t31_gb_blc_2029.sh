#!/bin/sh
# check_t31_gb_blc_2029.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2029)
# The five GB black-level lists of the tuning bank (R, Gr, Gb, B, IR at bank + 0x12824, 36 bytes each) go to the
# stock objects tisp_gb_blc_r / _gr / _gb / _b / _ir (tisp_gb_params_refresh 0x22be4), which lie in memory in the
# order ir, b, gb, gr, r.  tisp_gb_blc_offset[45] is that memory block ([0] = IR ... [36] = R; interpolation and
# parameter ids 0x3f8..0x3fc), so bank list K must land at word 36 - 9 * K.  The loader stored them from the bottom.
# With T31_OEM_KO set the bank order and the memory order are read from the ko (t31_ko_memcpy_list.py, t31_ko_data.py).
# --mutate: the old order and single exchanges must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_gb_blc_2029
t=$d/tx_isp_tuning.c
[ -f "$t" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
s/tisp_gb_blc_offset\[36\], p + GB_TBIN_BLC_OFFSET_BASE + 0 \*/tisp_gb_blc_offset[0],  p + GB_TBIN_BLC_OFFSET_BASE + 0 */;s/tisp_gb_blc_offset\[0\],  p + GB_TBIN_BLC_OFFSET_BASE + 4 \*/tisp_gb_blc_offset[36], p + GB_TBIN_BLC_OFFSET_BASE + 4 */
s/tisp_gb_blc_offset\[27\], p + GB_TBIN_BLC_OFFSET_BASE + 1 \*/tisp_gb_blc_offset[9], p + GB_TBIN_BLC_OFFSET_BASE + 1 */
s/tisp_gb_blc_offset\[18\], p + GB_TBIN_BLC_OFFSET_BASE + 2 \*/tisp_gb_blc_offset[18], p + GB_TBIN_BLC_OFFSET_BASE + 3 */
s/source_ptr = &tisp_gb_blc_offset\[0x24\];/source_ptr = \&tisp_gb_blc_offset[0];/
s/#define GB_TBIN_BLC_OFFSET_BASE 0x12824/#define GB_TBIN_BLC_OFFSET_BASE 0x12848/
M
	echo "$n: $k mutants caught"; exit 0
fi
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	r=$(python3 "$here/t31_ko_memcpy_list.py" "$T31_OEM_KO" tisp_gb_params_refresh | sort -k2,2 | awk '$1 ~ /^tisp_gb_blc_(r|gr|gb|b|ir)$/ { printf "%s ", $1 }')
	[ "$r" = "tisp_gb_blc_r tisp_gb_blc_gr tisp_gb_blc_gb tisp_gb_blc_b tisp_gb_blc_ir " ] || { echo "$n: FAIL stock bank order: $r"; exit 1; }
	o=$(python3 "$here/t31_ko_memcpy_list.py" "$T31_OEM_KO" tisp_gb_params_refresh | awk '$1 == "tisp_gb_blc_r" { print $2 }')
	[ "$o" = 239e4 ] || { echo "$n: FAIL stock bank offset of the R list: tparams + 0x$o (pinned 0x239e4 = bank + 0x12824)"; exit 1; }
	r=$(python3 "$here/t31_ko_data.py" "$T31_OEM_KO" -a tisp_gb_blc_ir tisp_gb_blc_b tisp_gb_blc_gb tisp_gb_blc_gr tisp_gb_blc_r |
		{ b=; while read -r _ a; do [ -n "$b" ] || b=$a; printf '%d ' $((0x$a - 0x$b)); done; })
	[ "$r" = "0 36 72 108 144 " ] || { echo "$n: FAIL stock memory order ir, b, gb, gr, r: byte offsets $r"; exit 1; }
	ko=" (bank and memory order read from the ko)"
fi
fail=0
grep -q '^#define GB_TBIN_BLC_OFFSET_BASE 0x12824 ' "$t" || { echo "$n: FAIL bank offset of the lists (0x12824)"; fail=1; }
for kv in "0 36" "1 27" "2 18" "3 9" "4 0"; do
	set -- $kv
	grep -Eq "^ *memcpy\(&tisp_gb_blc_offset\[$2\], +p \+ GB_TBIN_BLC_OFFSET_BASE \+ $1 \* GB_BLC_CH_BYTES, GB_BLC_CH_BYTES\);" "$t" ||
		{ echo "$n: FAIL bank list $1 must be stored at tisp_gb_blc_offset[$2]"; fail=1; }
done
# parameter ids 0x3f8..0x3fc = R, Gr, Gb, B, IR (get and set) on the same memory order
for kv in "0x3f8 0x24" "0x3f9 0x1b" "0x3fa 0x12" "0x3fb 9" "0x3fc 0"; do
	set -- $kv
	grep -A1 "^        case $1:" "$t" | grep -q "source_ptr = &tisp_gb_blc_offset\[$2\];" ||
		{ echo "$n: FAIL parameter id $1 must read tisp_gb_blc_offset[$2]"; fail=1; }
done
[ $fail -eq 0 ] && echo "$n: OK$ko"
exit $fail
