#!/bin/sh
# check_t41_dn_1675.sh [--mutate]   (openimp #1675, #539)
# T41 tisp_day_or_night_event vs stock tx-isp-t41.ko a7149dfe 0x6ba10: the fixed CSC-CR branch (bank bytes 34 and 35
# set) writes 0 to 0xf08ec and 1 to 0xf0010 like stock (the lift scaled 0xf0000 + 2284 / + 16 as a word pointer).
# Source guard; oracle (T41_OEM_KO + T41_RECOVERED_O + python3 unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t41_dn_539.py (every stock instruction must run).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	b=$(awk '/^int32_t tisp_day_or_night_event\(uint32_t ch, uint32_t unused, uint32_t night, uint32_t mode_hi\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$b" ] || { echo "check_t41_dn_1675: tisp_day_or_night_event not found"; return 1; }
	echo "$b" | grep -q 'T41_REGW(0xf0000 + 2284, 0);' && echo "$b" | grep -q 'T41_REGW(0xf0000 + 16, 1);' ||
		{ echo "check_t41_dn_1675: fixed CSC-CR branch does not write 0xf08ec / 0xf0010 like stock"; return 1; }
	# the lift kept the register base in a word pointer named after its register (uintptr_t *s2 = 0; s2 = 0xf0000), so
	# "+ 2284" became + 9136: no such pointer may come back, whatever its register
	echo "$b" | grep -qE '(uintptr_t|uint32_t|unsigned int|u32) \*[astv][0-9]( |;|=|,)' && { echo "check_t41_dn_1675: word-pointer register base is back (lift #1675)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	sed 's/T41_REGW(0xf0000 + 2284, 0);/T41_REGW(0xf0000 + 2284 * 4, 0);/' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_dn_1675: mutant did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_dn_1675: mutant survived"; exit 1; }
	# the lifted form next to the right writes: only the word-pointer test can see it
	sed '/^int32_t tisp_day_or_night_event(uint32_t ch, /,/^}/s/^\( *\)T41_REGW(0xf0000 + 2284, 0);/\1uintptr_t *s2 = 0; s2 = (uintptr_t *)0xf0000;\n\1system_reg_write(s2 + 2284, 0);\n&/' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_dn_1675: mutant 2 did not apply"; exit 1; }
	src "$T/m.c" | grep -q 'word-pointer register base is back' || { echo "check_t41_dn_1675: mutant 2 survived"; exit 1; }
	echo "check_t41_dn_1675: 2/2 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_dn_1675: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_dn_539.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-1000}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_dn_1675: oracle FAIL: $out"; exit 1; }
echo "check_t41_dn_1675: oracle ok (tisp_day_or_night_event: vendor == ours, all stock instructions run)"
