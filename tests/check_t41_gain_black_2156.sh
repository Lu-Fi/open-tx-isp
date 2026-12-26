#!/bin/sh
# check_t41_gain_black_2156.sh [--mutate]   (openimp #2156)
# The black level follows the total gain like stock tisp_long_tgain_update (tx-isp-t41.ko 0x1d8e8): BLC unless bypass bit
# 0, GIB unless bit 5.  The update was off by default, so the black level stayed at the gain of the stream start.
# Source guard (+ --mutate); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_gain_black_2156.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "check_t41_gain_black_2156: $1"; return 1; }
src() {
	m=$(sed -n 's/^static unsigned int t41_safe_gain_fanout_mask = \(0x[0-9a-fA-F]*\)U;$/\1/p' "$1")
	[ -n "$m" ] && [ $((m & 1)) = 1 ] || { no "the black level must be in the default gain fan-out"; return 1; }
	awk '/^static int t41_apply_safe_gain_fanout\(/{b=""; p=1} p{b=b $0 "\n"} p&&/^}/{p=0} p&&/;$/&&b!~/{/{p=0} END{printf "%s", b}' "$1" > "$T/fn"
	tr -d '\n\t' < "$T/fn" > "$T/l"
	grep -q 'if (mask & T41_GAIN_FANOUT_GIB) {' "$T/l" || { no "GIB branch not found"; return 1; }
	grep -q 'if (!(top & BIT(0)))[^;]*(void)tisp_blc_again_update(channel, 0, gain_q16);' "$T/l" || { no "BLC by gain unless bypass bit 0 (stock 0x1d940)"; return 1; }
	grep -q 'if (!(top & BIT(5)))[^;]*gib_ret = (int)tisp_gib_a_gain_update(channel, gain_q16, 0);' "$T/l" || { no "GIB by gain unless bypass bit 5 (stock 0x1db24)"; return 1; }
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^\(static unsigned int t41_safe_gain_fanout_mask = 0x8000003\)3U;/\12U;/' 's/if (!(top & BIT(5)))/if (!(top \& BIT(4)))/' \
		's/if (!(top & BIT(0)))/if (top \& BIT(0))/' 's/(int)tisp_gib_a_gain_update(channel, gain_q16, 0);/0;/'; do
		sed "$e" "$f" > "$T/m.c"; cmp -s "$f" "$T/m.c" && { no "source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { no "source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_gain_black_2156: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_gain_black_2156: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_gain_black_2156.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1200}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches; never run: -$' || { echo "check_t41_gain_black_2156: oracle FAIL: $out"; exit 1; }
echo "check_t41_gain_black_2156: ok ($out)"
