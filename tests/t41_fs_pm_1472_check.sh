#!/bin/sh
# t41_fs_pm_1472_check.sh [--mutate]   (openimp #1472, wired by #1918)
# T41 fs_resume_module / fs_suspend_module return -EINVAL for NULL and error pointers and compare state / count /
# channel state signed like the vendor.  Runs the source guard check_t41_fs_pm_1472.py (--mutate: its source mutants
# must die) and the Unicorn oracle t41_fs_pm_1472_oracle.py (vendor ko vs this tree's object: T41_OEM_KO +
# T41_RECOVERED_O, python3 unicorn + pyelftools; else a SKIP line, an error with T41_ORACLE_STRICT=1).
H=$(cd "$(dirname "$0")" && pwd)
python3 "$H/check_t41_fs_pm_1472.py" || exit 1
if [ "$1" = "--mutate" ]; then
	out=$(python3 "$H/check_t41_fs_pm_1472.py" --mutate) || { echo "$out"; echo "t41_fs_pm_1472_check: source mutant survived"; exit 1; }
	k=$(echo "$out" | sed -n 's/^mutants: \([0-9]*\)\/\([0-9]*\) killed$/\1 \2/p')
	set -- $k; [ -n "$1" ] && [ "$1" = "$2" ] && [ "$1" -gt 0 ] || { echo "$out"; echo "t41_fs_pm_1472_check: no mutant count"; exit 1; }
	echo "t41_fs_pm_1472_check: $1/$2 source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t41_fs_pm_1472_check: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	[ -z "${T41_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/t41_fs_pm_1472_oracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" 2>&1); rc=$?
[ $rc = 0 ] || { echo "$out" | tail -6; echo "t41_fs_pm_1472_check: oracle FAIL (rc $rc)"; exit 1; }
n=$(echo "$out" | grep -c 'vendor=.* ok$')
echo "t41_fs_pm_1472_check: oracle ok (fs_resume_module + fs_suspend_module, vendor == ours, $n pointer cases + state grid)"
