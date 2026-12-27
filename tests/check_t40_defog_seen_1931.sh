#!/bin/sh
# check_t40_defog_seen_1931.sh [--mutate] [driver/t40]   (openimp #1931)
# T40 defog after a day -> night switch: lumas the day frames contained keep air light and transmission (>= 180) of the day
# bank, brighter ones (IR hot spot) get the night bank, like the per-value caches of stock Tiziano_defog_soft.  Host run of
# tx_isp_t40_defog.h on generated banks against the frozen output of the stock functions (sha256 per case, made with
# tools/ko_emu/diff_defog_dn.py <tx-isp-t40.ko> BIN HOST --synth --seen 185 --trans 1 --ev 2000 --n 12 --freeze FILE).
# Functions run: t40_defog_init, t40_defog_dn_refresh (both t40_dfg_note_bank), t40_dfg_process, t40_dfg_soft, t40_dfg_curve,
# t40_dfg_trans.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=$(cd "${1:-$H/../driver/t40}" && pwd)/tx_isp_t40_defog.h; n=check_t40_defog_seen_1931
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
check() {
	${CC:-cc} -O1 -w -DDEFOG_H="\"$1\"" -o "$W/dn" "$H/t40_defog/dn_harness.c" 2> "$W/err" || { head -3 "$W/err"; return 2; }
	timeout 60 python3 "$H/../tools/ko_emu/diff_defog_dn.py" - "$W/bin" "$W/dn" --synth --seen 185 --trans 1 --ev 2000 --n 12 \
		--frozen "$H/t40_defog/dn_seen_1931_vendor.txt"
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.h"; cmp -s "$f" "$W/m.h" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.h" > "$W/out" 2>&1; r=$?
		[ $r = 1 ] || { echo "$n: mutant not caught (rc $r): $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/return c->day_bank || !c->day_seen ? 255 : top;/return 255;/
s/return c->day_bank || !c->day_seen ? 255 : top;/return c->day_bank || !c->day_seen ? 255 : 180;/
s/if (t40_defog_air_day && v > t40_dfg_day_top(c, c->top_air))/if (0)/
s/^\tc->day_seen |= c->day_bank;/\t;/
s/^\t\thi = c->tool\[DFG_T_CTL + 3\];/\t\t;/
s/^\t\tc->top_trans = y;/\t\t;/
s/^\t\tc->top_air = v;/\t\t;/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
