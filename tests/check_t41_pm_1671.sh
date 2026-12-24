#!/bin/sh
# check_t41_pm_1671.sh [--mutate]   (openimp #1671, #539)
# T41 ispcore_resume_module / ispcore_suspend_module vs stock tx-isp-t41.ko a7149dfe (0x72860 / 0x72b24): the state
# isp+296 is compared signed (stock slti) and a NULL / ERR_PTR core returns -EINVAL (stock v0 = -22 in the delay slot).
# Source guard; oracle (T41_OEM_KO + T41_RECOVERED_O + python3 unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t41_pm_1671.py (KSEG0 pointers, every stock instruction must run).
# openimp #1895 (beyond vendor): the suspend wait for the 0x204 ack is bounded (100000 reads + warning); stock polls
# forever (0x72c70..0x72c7c).  Oracle --no-ack: stock never returns, ours returns 0 after 100000 reads.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	for fn in resume suspend; do
		b=$(awk "/^int32_t ispcore_${fn}_module\(uintptr_t core\)\$/{p=1} p{print} p&&/^}/{exit}" "$1")
		echo "$b" | grep -q 'if (\*(int32_t \*)(isp + 296) < 2)' || { echo "check_t41_pm_1671: $fn state compare is not signed (stock slti)"; return 1; }
		[ "$(echo "$b" | grep -c 'return -22;')" = 2 ] || { echo "check_t41_pm_1671: $fn NULL / ERR_PTR core or isp does not return -EINVAL like stock"; return 1; }
	done
	b=$(awk '/^int32_t ispcore_suspend_module\(uintptr_t core\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	echo "$b" | grep -q 'while ((system_reg_read(516) & 1) == 0)' && { echo "check_t41_pm_1671: suspend waits for the 0x204 ack without a bound (#1895)"; return 1; }
	echo "$b" | grep -q 'for (spins = 0; spins < 100000; spins++) {' && echo "$b" | grep -q 'if (system_reg_read(516) & 1)' &&
		echo "$b" | grep -q 'ispcore suspend idle timeout' || { echo "check_t41_pm_1671: suspend 0x204 wait is not the bounded loop of #1895"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for e in 's/if (\*(int32_t \*)(isp + 296) < 2)/if (*(uint32_t *)(isp + 296) < 2)/' '/^int32_t ispcore_resume_module(uintptr_t core)$/,/return -22;/s/return -22;/return 0;/' \
		's/for (spins = 0; spins < 100000; spins++) {/for (spins = 0; ; spins++) {/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_pm_1671: mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_pm_1671: mutant survived: $e"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_pm_1671: $n/$n source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_pm_1671: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_pm_1671.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-1000}" --no-ack "${NOACK:-2}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_pm_1671: oracle FAIL: $out"; exit 1; }
echo "check_t41_pm_1671: oracle ok (resume / suspend_module: vendor == ours, all stock instructions run; no-ack: ours bounded)"
