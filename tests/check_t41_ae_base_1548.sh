#!/bin/sh
# check_t41_ae_base_1548.sh [--mutate] [repo root]   (Lu-Fi/openimp #1548)
# oracle_t41_ae_c.py compares the C rewrite with a reference object (BASE_O).  A BASE_O built before a later AE behaviour
# change (e.g. #1502) makes the oracle fail on clean next and hides real regressions.  Checked here:
#  1. every commit after c3c84b766 that touches the T41 AE files and is not part of the #539 rewrite series is listed
#     as "accounted" in tests/t41_ae_base.txt (skipped without git history);
#  2. with T41_BASE_OBJ: its sha256 equals base_sha256 of that file (a stale or foreign base object fails);
#  3. --mutate: an unlisted commit, a wrong sha must fail.
# New bookings use "patch <patch-id> <subject>" (openimp #2159): the key does not change when a commit is picked again, so
# the line sits in the commit it books.  Both must match; the patch-id covers the AE files only, with context.
# Key of a commit: check_t41_ae_base_1548.sh --key <commit> [repo root]
AE="driver/t41/tx_isp_t41_ae_c.inc driver/t41/tx_isp_t41_vae_gen.inc driver/t41/tx_isp_t41_vae.h"
key() {	# $1 repo, $2 commit: "<patch-id> <subject>", independent of the diff settings of the user
	k=$(git -C "$1" diff-tree -p --root --no-commit-id --no-ext-diff --no-textconv --no-color --no-renames --src-prefix=a/ --dst-prefix=b/ \
		--diff-algorithm=myers --no-indent-heuristic --inter-hunk-context=0 -U3 "$2" -- $AE | git patch-id --stable | cut -d' ' -f1)
	[ ${#k} = 40 ] || return 1
	printf '%s %s\n' "$k" "$(git -C "$1" log -1 --format=%s "$2")"
}
[ "$1" = "--key" ] && { key "${3:-$(dirname "$0")/..}" "$2"; exit; }
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
R=${1:-$(dirname "$0")/..}
L=$R/tests/t41_ae_base.txt
[ -f "$L" ] || { echo "check_t41_ae_base_1548: missing $L" >&2; exit 2; }
# a commit landed by cherry-pick -x (mergeq) counts as accounted when the source sha of its LAST "(cherry picked from
# commit <sha>)" line (the direct -x source) starts with an accounted sha of at least 9 hex digits (openimp #2418:
# in-chain bookings change hash on landing; earlier lines of a pick-of-pick do not count)
src_match() {	# $1 list file, $2 commit message
	s=$(printf '%s\n' "$2" | sed -n 's/^(cherry picked from commit \([0-9a-f]\{40\}\))$/\1/p' | tail -n 1)
	[ -n "$s" ] || return 1
	for a in $(sed -n 's/^accounted \([0-9a-f]\{9,40\}\) .*/\1/p' "$1"); do
		case $s in "$a"*) return 0 ;; esac
	done
	return 1
}
src_ok() {	# $1 list file, $2 commit
	src_match "$1" "$(git -C "$R" log -1 --format=%B "$2")"
}
patch_ok() {	# $1 list file, $2 commit, $3 repo: whole line "patch <patch-id> <subject>"
	kl=$(key "$3" "$2") && grep -qxF "patch $kl" "$1"
}
check() {	# $1 list file, $2 object or empty
	if git -C "$R" rev-parse -q --verify c3c84b766 >/dev/null 2>&1; then
		for c in $(git -C "$R" log --format=%h c3c84b766..HEAD -- $AE); do
			git -C "$R" log -1 --format=%s "$c" | grep -q '#539' && continue
			grep -q "^accounted $c" "$1" || src_ok "$1" "$c" || patch_ok "$1" "$c" "$R" || { echo "check_t41_ae_base_1548: commit $c changed the AE files but is not accounted in t41_ae_base.txt (base object or oracle may be stale)"; return 1; }
		done
	else
		echo "check_t41_ae_base_1548: no git history, commit check skipped"
	fi
	if [ -n "$2" ]; then
		want=$(sed -n 's/^base_sha256 //p' "$1"); have=$(sha256sum "$2" | cut -d' ' -f1)
		[ "$want" = "$have" ] || { echo "check_t41_ae_base_1548: base object $2 is stale (sha256 $have, expected $want)"; return 1; }
	fi
	return 0
}
check "$L" "$T41_BASE_OBJ" || exit 1
echo "check_t41_ae_base_1548: ok"
[ $mut = 1 ] || exit 0
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; n=0
grep -v '^accounted 08e381b45' "$L" > "$W/a.txt"; check "$W/a.txt" "" >/dev/null && { echo "check_t41_ae_base_1548: mutant 'commit not accounted' survived"; exit 1; }; n=$((n+1))
sed 's/^base_sha256 ./base_sha256 0/' "$L" > "$W/b.txt"; echo x > "$W/o"; check "$W/b.txt" "$W/o" >/dev/null && { echo "check_t41_ae_base_1548: mutant 'wrong sha' survived"; exit 1; }; n=$((n+1))
# #2418: the cherry-pick source path works (positive), and a source line pointing at an unaccounted sha fails
src=$(git -C "$R" log -1 --format=%B 08e381b45 2>/dev/null | sed -n 's/^(cherry picked from commit \([0-9a-f]\{40\}\))$/\1/p' | head -n 1)
if [ -n "$src" ]; then
	{ grep -v '^accounted 08e381b45' "$L"; echo "accounted $(echo "$src" | cut -c1-9) #2418 source sha of 08e381b45"; } > "$W/c.txt"
	check "$W/c.txt" "" >/dev/null || { echo "check_t41_ae_base_1548: cherry-pick source sha not accepted"; exit 1; }
	bad=$(echo "$src" | cut -c1-8)$(echo "$src" | cut -c9 | tr '0-9a-f' '123456789abcdef0')
	{ grep -v '^accounted 08e381b45' "$L"; echo "accounted $bad #2418 wrong source sha"; } > "$W/d.txt"
	check "$W/d.txt" "" >/dev/null && { echo "check_t41_ae_base_1548: mutant 'cherry-pick line to an unaccounted sha' survived"; exit 1; }; n=$((n+1))
	{ grep -v '^accounted 08e381b45' "$L"; echo "accounted $(echo "$src" | cut -c1-8) #2418 short prefix"; } > "$W/e.txt"
	check "$W/e.txt" "" >/dev/null && { echo "check_t41_ae_base_1548: mutant 'source prefix shorter than 9' survived"; exit 1; }; n=$((n+1))
fi
# #2418 D7 nit 1: only the last cherry-pick line counts (an earlier line to an accounted sha must not pass)
printf 'accounted 111111111 #2418 earlier source\n' > "$W/f.txt"
src_match "$W/f.txt" "$(printf 'x\n\n(cherry picked from commit %s)\n(cherry picked from commit %s)' 1111111111111111111111111111111111111111 2222222222222222222222222222222222222222)" && { echo "check_t41_ae_base_1548: mutant 'earlier cherry-pick line counts' survived"; exit 1; }; n=$((n+1))
src_match "$W/f.txt" "$(printf 'x\n\n(cherry picked from commit %s)\n(cherry picked from commit %s)' 2222222222222222222222222222222222222222 1111111111111111111111111111111111111111)" || { echo "check_t41_ae_base_1548: last cherry-pick line not accepted"; exit 1; }
# patch-id key, in a scratch repository: the booked change passes after a second pick (other hash, other lines above);
# a foreign commit, the booked subject on other code and the booked code under another subject fail
G=$W/g; F=driver/t41/tx_isp_t41_ae_c.inc
g() { git -C "$G" -c user.name=t -c user.email=t@t -c core.hooksPath=/dev/null -c commit.gpgsign=false "$@"; }
co() { g add -A && g commit -qm "$1"; }
git init -q "$G" && mkdir -p "$G/driver/t41" && seq 1 40 > "$G/$F" && co base
b=$(g rev-parse HEAD); sed -i 's/^30$/30 fix/' "$G/$F"; echo a > "$G/list"; co 'T41: booked'; p=$(g rev-parse HEAD)
echo "patch $(key "$G" "$p")" > "$W/p.txt"
g checkout -q --detach "$b"; sed -i '1i new' "$G/$F"; co 'T41: foreign'
patch_ok "$W/p.txt" HEAD "$G" && { echo "check_t41_ae_base_1548: mutant 'foreign commit' survived"; exit 1; }; n=$((n+1))
g cherry-pick -x "$p" >/dev/null 2>&1; g commit -q --amend -m "$(g log -1 --format=%B; echo; echo second pick)"
[ "$(g rev-list --count "$b..HEAD")" = 2 ] && patch_ok "$W/p.txt" HEAD "$G" || { echo "check_t41_ae_base_1548: booked patch not accepted after another pick"; exit 1; }
g commit -q --amend -m 'T41: other subject'
patch_ok "$W/p.txt" HEAD "$G" && { echo "check_t41_ae_base_1548: mutant 'booked code, other subject' survived"; exit 1; }; n=$((n+1))
sed -i 's/^30 fix$/30 fix2/' "$G/$F"; g add -A; g commit -q --amend -m 'T41: booked'
patch_ok "$W/p.txt" HEAD "$G" && { echo "check_t41_ae_base_1548: mutant 'booked subject, other code' survived"; exit 1; }; n=$((n+1))
echo x > "$G/list"; co 'T41: booked'
patch_ok "$W/p.txt" HEAD "$G" && { echo "check_t41_ae_base_1548: mutant 'no AE change' survived"; exit 1; }; n=$((n+1))
echo "check_t41_ae_base_1548: $n mutants died"
