#!/bin/sh
# check_t41_silent_skip_1831.sh [--mutate]   (Lu-Fi/openimp #1831)
# The Unicorn parts of check_t41_antiflick_1259, check_t41_raw_row_1385 and check_t41_vae_direct_1480 needed
# T41_UC_PY, which no gate sets, and skipped without a word.  Now T41_UC_PY defaults to python3 (with unicorn +
# pyelftools) and a missing input prints "... SKIP (...)" (counted as skip by make check / check_changed).
# Check: run each guard without T41_OEM_KO / T41_OBJ: rc 0 and a "SKIP (" line.  --mutate: dropping the SKIP line or
# the T41_UC_PY default must fail.
cd "$(dirname "$0")" || exit 2
G="check_t41_antiflick_1259.sh check_t41_raw_row_1385.sh check_t41_vae_direct_1480.sh"
DEF="[ -n \"\${T41_UC_PY:-}\" ] || { python3 -c 'import unicorn, elftools' 2>/dev/null && T41_UC_PY=python3; }"
chk() {	# $1 = guard to replace by the file $2 (a mutant copy in this dir, so ../driver etc. stay reachable)
	for g in $G; do
		f=$g; [ "$g" = "${1:-}" ] && f=$2
		grep -qF "$DEF" "$f" || { echo "$g: no T41_UC_PY default"; return 1; }
		o=$(env -u T41_OEM_KO -u T41_OBJ -u T41_UC_PY sh "./$f" 2>&1); r=$?
		[ $r = 0 ] && echo "$o" | grep -q "^${g%.sh}: .*SKIP (" || { echo "$g: rc $r, no SKIP line"; return 1; }
	done
}
chk || { echo "check_t41_silent_skip_1831: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	n=0; k=0
	for m in 'check_t41_antiflick_1259.sh|s/^else echo "check_t41_antiflick_1259: oracle SKIP .*$/else :/' \
		'check_t41_raw_row_1385.sh|s/^else echo "check_t41_raw_row_1385: oracle SKIP .*$/else :/' \
		'check_t41_vae_direct_1480.sh|s/^else echo "check_t41_vae_direct_1480: object part + oracle SKIP .*$/else :/' \
		'check_t41_raw_row_1385.sh|s/T41_UC_PY=python3; }/:; }/'; do
		f=${m%%|*}; s=${m#*|}; n=$((n + 1)); c=.mut1831.$$.sh
		sed "$s" "$f" > "$c"; cmp -s "$f" "$c" && { rm -f "$c"; echo "check_t41_silent_skip_1831: FAIL mutant $n did not apply"; exit 1; }
		if chk "$f" "$c" > /dev/null 2>&1; then echo "mutant $n ($f): SURVIVED"; else k=$((k + 1)); fi
		rm -f "$c"
	done
	echo "check_t41_silent_skip_1831: mutants $k/$n killed"
	[ $k = $n ] || { echo "check_t41_silent_skip_1831: FAIL"; exit 1; }
fi
echo "check_t41_silent_skip_1831: ok"
