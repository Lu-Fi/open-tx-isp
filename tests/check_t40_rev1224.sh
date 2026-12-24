#!/bin/sh
# check_t40_rev1224.sh   (openimp #2115 ...)
# T40 fixes of the 2026-12-24 driver review, each against the stock tx-isp-t40.ko in Unicorn
# (tools/ko_emu/oracle_t40_rev1224.py on the harness of oracle_t40_ho1224.py).  Equal means: stop reason, return value,
# callee log, objects; every stock instruction run; single-instruction mutants of our functions must all die.
# Source guard first (works without the stock module).  Needs T40_OEM_KO and T40_RECOVERED_NOINL_O for the oracle;
# without them it is skipped (an error with T40_ORACLE_STRICT=1).  No temporary files.
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c; n=check_t40_rev1224
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
r=0
while IFS='@' read -r cnt what pat; do
	[ "$(grep -cF -- "$pat" "$f")" = "$cnt" ] || { echo "$n: $what"; r=1; }
done <<'LIST'
1@settle_time_cal lost the stock window 300..399 -> 8 (#2115)@    T40_SETTLE_WIN(300U, 100U, 8);
1@settle_time_cal lost the stock window 400..499 -> 11 (#2115)@    T40_SETTLE_WIN(400U, 100U, 11);
LIST
[ $r = 0 ] || exit 1
echo "$n: source ok"
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
want=$(python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import oracle_t40_rev1224 as R; print(len(R.MINE.split(",")))' "$H/../tools/ko_emu")
out=$(python3 "$H/../tools/ko_emu/oracle_t40_rev1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants "${MUTANTS:-200}" 2>&1); rc=$?
echo "$out" | grep '^oracle_t40_ho1224 '
ok=$(echo "$out" | grep -c ' cases, 0 mismatches, 0 vendor stops; vendor insns run \([0-9]*\)/\1$')
[ $rc = 0 ] && [ "$ok" = "$want" ] || { echo "$out" | grep -v '^oracle_t40_ho1224 ' | tail -8; echo "$n: oracle FAIL (rc $rc, $ok of $want functions equal with full stock coverage)"; exit 1; }
k=0; t=0; c=0
for l in $(echo "$out" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed; alive: -$/\1:\2/p'); do
	[ "${l%:*}" -gt 0 ] || { echo "$n: a function without a killed mutant"; exit 1; }
	k=$((k + ${l%:*})); t=$((t + ${l#*:})); c=$((c + 1))
done
[ "$c" = "$want" ] || { echo "$n: only $c of $want functions have all their mutants killed"; exit 1; }
echo "$n: oracle ok (stock == ours, $want functions)"
echo "$n: $k/$t instruction mutations killed"
