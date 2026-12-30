#!/bin/sh
# check_t40_mod_einval_1682.sh [--mutate]   (openimp #1682, like #1472)
# T40 ispcore_activate_module / ispcore_slake_module vs stock tx-isp-t40.ko (0x7953c / 0x7ab34): NULL and ERR_PTR
# arguments return -EINVAL (stock: v0 = -22 in the delay slot of beqz a0, common exit is a bare jr ra; the lift
# returned 0 there).  Source guard; oracle (T40_OEM_KO + T40_RECOVERED_O + python3 unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t40_mod_einval_1682.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	for fn in ispcore_activate_module ispcore_slake_module; do
		b=$(awk -v h="int32_t $fn(uintptr_t a0)" '$0==h{p=1} p{print} p&&/^}/{exit}' "$1")
		[ -n "$b" ] || { echo "check_t40_mod_einval_1682: $fn not found"; return 1; }
		echo "$b" | head -40 | tr '\n' ' ' | grep -q 'if (a0 == 0 || a0 >= (uintptr_t)-4095) *return -EINVAL;' ||
			{ echo "check_t40_mod_einval_1682: $fn: NULL/ERR_PTR exit does not return -EINVAL (stock -22)"; return 1; }
	done
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for m in 's/a0 >= (uintptr_t)-4095)$/a0 >= (uintptr_t)-4096)/' 's/^        return -EINVAL;$/        return 0;/' 's/if (a0 == 0 || a0 >= (uintptr_t)-4095)/if (a0 == 0)/'; do
		for fn in ispcore_activate_module ispcore_slake_module; do
			sed "/^int32_t $fn(uintptr_t a0)\$/,/^}/$m" "$f" > "$T/m.c"
			cmp -s "$f" "$T/m.c" && { echo "check_t40_mod_einval_1682: mutant did not apply: $fn $m"; exit 1; }
			src "$T/m.c" >/dev/null && { echo "check_t40_mod_einval_1682: mutant survived: $fn $m"; exit 1; }
			n=$((n + 1))
		done
	done
	echo "check_t40_mod_einval_1682: $n/$n source mutants killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_mod_einval_1682: source ok, oracle SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_mod_einval_1682.py" "$T40_OEM_KO" "$T40_RECOVERED_O" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t40_mod_einval_1682: oracle FAIL: $out"; exit 1; }
echo "check_t40_mod_einval_1682: ok ($out)"
