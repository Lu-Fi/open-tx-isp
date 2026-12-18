#!/bin/sh
# check_t41_wdr_process_1165.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1165)
# Source guard for the readable tisp_wdr_process and its exposure writers tisp_wdr_long/short_ev_update (stock
# tx-isp-t41.ko 1.2.5 md5 4bf4e6fb nm 0x3bc28 / 0x37000 / 0x3703c): no lifted &ivdc_threshold_line + stock .bss offset
# left (wdr_info +16248, wdr_count +16196, ev_wdr_l +16120, ev_wdr_s +16104), the frame counter wraps at 30, the
# deghost limit is min(par+500, par+512) in mode 1, ev_wdr_s/l are u64 [2] written as (a3:a2) >> 10.
# Full stock-vs-ours run: tools/ko_emu/oracle_t41_wdr_process.py (here with T41_OEM_KO + T41_OBJ).
# --mutate: max instead of min for the deghost limit and a lifted anchor in an ev writer must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	b=$(fn "$1" 'int64_t tisp_wdr_process(uint32_t a0)')
	[ -n "$b" ] || { echo "check_t41_wdr_process_1165: tisp_wdr_process not found"; return 1; }
	echo "$b" | grep -q 'ivdc_threshold_line\|+ 16248\|+ 16196' && { echo "check_t41_wdr_process_1165: lifted .bss anchor left in tisp_wdr_process"; return 1; }
	for l in 'uint32_t info = ((uint32_t *)&wdr_info)[a0];' 'wdr_count = v == 30 ? 0 : v;' \
		'r = lim_dg < lim ? lim_dg : lim;' 'tg = (uint64_t)t41_tgain_wdr_s_hi[0] << 32 | tgain_wdr_s;' \
		'ev[0] = ev_wdr_s[0];' 'ev[1] = ev_wdr_l[0];' 'memcpy(out + 700, (uint8_t *)ev + 36, 54);'; do
		echo "$b" | grep -qF "$l" || { echo "check_t41_wdr_process_1165: tisp_wdr_process lacks: $l"; return 1; }
	done
	for k in long:l short:s; do
		w=$(fn "$1" "int32_t tisp_wdr_${k%%:*}_ev_update(uint32_t channel, uint32_t unused, uint32_t ev_lo, uint32_t ev_hi)")
		[ -n "$w" ] || { echo "check_t41_wdr_process_1165: tisp_wdr_${k%%:*}_ev_update not found"; return 1; }
		echo "$w" | grep -q 'ivdc_threshold_line' && { echo "check_t41_wdr_process_1165: lifted .bss anchor left in tisp_wdr_${k%%:*}_ev_update"; return 1; }
		echo "$w" | grep -qF "ev_wdr_${k#*:}[2 * channel] = ev_lo >> 10 | ev_hi << 22;" || { echo "check_t41_wdr_process_1165: tisp_wdr_${k%%:*}_ev_update does not store ev_wdr_${k#*:}[channel]"; return 1; }
	done
	grep -q '^static uint32_t ev_wdr_s\[4\]' "$1" || { echo "check_t41_wdr_process_1165: ev_wdr_s is not u64 [2]"; return 1; }
	return 0
}
run "$f" || exit 1
echo "check_t41_wdr_process_1165: ok (wdr_info/wdr_count/ev_wdr_s/l by name, counter wrap 30, deghost min limit)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp); trap 'rm -f "$tmp"' EXIT
for m in 's/r = lim_dg < lim ? lim_dg : lim;/r = lim_dg > lim ? lim_dg : lim;/' \
	 's/^    ev_wdr_s\[2 \* channel\] = ev_lo >> 10 | ev_hi << 22;/    *(uint32_t *)((char *)\&ivdc_threshold_line + 16104 + 8 * channel) = ev_lo >> 10 | ev_hi << 22;/'; do
	sed "$m" "$f" > "$tmp"
	cmp -s "$tmp" "$f" && { echo "check_t41_wdr_process_1165: mutation did not apply: $m"; exit 1; }
	run "$tmp" >/dev/null && { echo "check_t41_wdr_process_1165: mutation not caught: $m"; exit 1; }
done
echo "check_t41_wdr_process_1165: --mutate ok"
if [ -r "${T41_OEM_KO:-}" ] && [ -r "${T41_OBJ:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$(dirname "$0")/../tools/ko_emu/oracle_t41_wdr_process.py" "$T41_OEM_KO" "$T41_OBJ" --n 100 | tail -2 \
		|| { echo "check_t41_wdr_process_1165: FAIL (stock oracle)"; exit 1; }
else
	echo "check_t41_wdr_process_1165: stock oracle SKIP (T41_OEM_KO / T41_OBJ)"
fi
