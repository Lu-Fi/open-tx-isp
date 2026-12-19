#!/bin/sh
# check_t41_slake_wdr_1566.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1566)
# Stock tx-isp-t41.ko tisp_slake_all (0x1f550, audit/delift/vendor-ko) is `lui/addiu t9, tisp_wdr_process_deinit;
# jr.hb t9`: a tail call. ispcore_slake_module (live, ispcore_internal_ops + 4) calls tisp_slake_all, so the
# body must return tisp_wdr_process_deinit() and the caller must keep the call.
# --mutate: the lost-tail stub (return 0) or a dropped call in ispcore_slake_module must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fnbody() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	b=$(fnbody "$1" 'int32_t tisp_slake_all(void)')
	[ -n "$b" ] || { echo "check_t41_slake_wdr_1566: tisp_slake_all not found"; return 1; }
	echo "$b" | grep -q '^    return tisp_wdr_process_deinit();$' ||
		{ echo "check_t41_slake_wdr_1566: tisp_slake_all lost the tisp_wdr_process_deinit tail call"; return 1; }
	c=$(fnbody "$1" 'int32_t ispcore_slake_module(uintptr_t a0)')
	echo "$c" | grep -q '^	tisp_slake_all();$' ||
		{ echo "check_t41_slake_wdr_1566: ispcore_slake_module no longer calls tisp_slake_all"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; k=0
	for e in 's/^    return tisp_wdr_process_deinit();$/    return 0;/' 's/^	tisp_slake_all();$/	;/'; do
		sed "$e" "$f" > "$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "check_t41_slake_wdr_1566: stale mutant ($e)"; exit 1; }
		run "$W/m.c" > /dev/null && { echo "check_t41_slake_wdr_1566: mutant survived ($e)"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_slake_wdr_1566: ok ($k mutants killed)"
else
	echo "check_t41_slake_wdr_1566: ok"
fi
