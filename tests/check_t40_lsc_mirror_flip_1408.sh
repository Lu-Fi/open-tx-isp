#!/bin/sh
# check_t40_lsc_mirror_flip_1408.sh [--mutate] [driver/t40]   (openimp #1408)
#
# Vendor tx-isp-t40.ko tisp_lsc_hvflip is a tail call of tisp_lsc_mirror_flip
# (flip modes 4..6 turn / mirror the three LSC tool LUTs and rebuild the real
# LUT).  Ours runs regtrace_lsc_lit_mirror_flip on the live lit LSC state.
# Source guard: tisp_lsc_hvflip returns regtrace_lsc_lit_mirror_flip(bank..mirror)
# when the lit chain is on, and the frame hook calls the lit gain update every
# frame (restores the gain the OEM mirror/flip computes from lsc_ct).
# Oracle (needs T40_OEM_KO, T40_RECOVERED_O = tx_isp_t40_recovered.o of this
# tree, python3 unicorn + pyelftools, else SKIP): vendor tisp_lsc_mirror_flip
# vs ours tisp_lsc_hvflip, spec t40_lsc_mirror_flip_1408.spec.
# --mutate: a stub hvflip or a cached gain update must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 = source file
	awk '/^int32_t tisp_lsc_hvflip\(uintptr_t bank, uint32_t width, uint32_t height, uint32_t flip, uint32_t mirror\)$/ {p=1; next}
		p && /^}/ {exit}
		p && /^    return regtrace_lsc_lit_mirror_flip\(bank, width, height, flip, mirror\);$/ {ok=1}
		END {exit !ok}' "$1" ||
		{ echo "check_t40_lsc_mirror_flip_1408: tisp_lsc_hvflip does not run the LSC mirror/flip"; return 1; }
	grep -qE '^        regtrace_lsc_lit_gain_update\(0, regtrace_lsc_lit_gain\);$' "$1" ||
		{ echo "check_t40_lsc_mirror_flip_1408: lit gain update is not run every frame"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
		if run "$W/m.c" > /dev/null; then echo "check_t40_lsc_mirror_flip_1408: mutant '$1' survived"; m=1; fi
	}
	mutant stub 's/^    return regtrace_lsc_lit_mirror_flip(bank, width, height, flip, mirror);$/    return 0;/'
	mutant cached 's/^        regtrace_lsc_lit_gain_update(0, regtrace_lsc_lit_gain);$/        if (0) regtrace_lsc_lit_gain_update(0, regtrace_lsc_lit_gain);/'
	[ $m = 0 ] || exit 1
	echo "check_t40_lsc_mirror_flip_1408: ok ($n/$n source mutants killed)"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_lsc_mirror_flip_1408: oracle SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_O" "$H/t40_lsc_mirror_flip_1408.spec" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t40_lsc_mirror_flip_1408: oracle FAIL: $out"; exit 1; }
echo "check_t40_lsc_mirror_flip_1408: oracle ok (vendor == ours)"
