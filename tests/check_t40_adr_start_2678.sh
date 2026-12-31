#!/bin/sh
# check_t40_adr_start_2678.sh [--mutate]   (openimp #2678)
# T40 ADR: the rate limiter starts from the knees 1..14, not 0..13 (stock tisp_adr_main_init 0x57a78:
# adr_kneepoint_x + 2 bytes).  Source guard + mutants; the oracle (stock init against t40_adr_init) needs T40_OEM_KO,
# T40_RECOVERED_NOINL_O and python3 unicorn + pyelftools, else SKIP.
N=check_t40_adr_start_2678; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_adr.h
src() {
	b=$(awk 'index($0, "static int t40_adr_init(uint32_t width, uint32_t height)") == 1 { p = 1 } p { print } p && /^}/ { exit }' "$1")
	[ "$(echo "$b" | grep -c 'memcpy(c->map_y_old\[i\],')" = 1 ] && echo "$b" | grep -qF 'memcpy(c->map_y_old[i], t40_adr_knee_x + 1, 28);' && return 0
	echo "$N: FAIL: the previous curves do not start at the second knee (stock 0x57a78)"; return 1
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	T=$(mktemp); trap 'rm -f "$T"' EXIT; k=0
	while read -r e; do
		sed "$e" "$f" > "$T"
		cmp -s "$f" "$T" && { echo "$N: mutant did not apply: $e"; exit 1; }
		src "$T" > /dev/null && { echo "$N: mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/t40_adr_knee_x + 1, 28/t40_adr_knee_x, 28/
s/t40_adr_knee_x + 1, 28/t40_adr_knee_x + 2, 28/
s/t40_adr_knee_x + 1, 28/t40_adr_knee_x + 1, 14/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t40_adr_start.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" 2>&1); rc=$?
[ $rc = 0 ] || { echo "$N: oracle FAIL: $(echo "$out" | tail -1)"; exit 1; }
echo "$N: oracle ok (24 start curves equal to stock)"
