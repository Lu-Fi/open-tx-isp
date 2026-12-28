#!/bin/sh
# check_t40_dev1906.sh [--mutate]   (openimp #1906)
# T40 rows of the reval1224 list (automatic oracle DEVIATION, never proven) against stock tx-isp-t40.ko b311092b on a
# valid state: oracle_t40_dev1906.py.  Real faults found there: tisp_reg_map_set returned the MDNS trigger value,
# tisp_wdr_main_interrupt_static returned 0, tisp_wdr_main_init lost its divisions and both hooks, tisp_bcsh_ct_update
# never wrote the CT matrix.
# Source guard + mutants; the oracle needs T40_OEM_KO and T40_RECOVERED_NOINL_O (python3 unicorn + pyelftools), else SKIP.
N=check_t40_dev1906; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
no() { echo "$N: FAIL: $1"; return 1; }
fn() {	# one function on one line, comments out
	awk -v h="$2" 'index($0, h) == 1 && !/;[ \t]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$1" |
		sed 's:/\*[^*]*\*/::g' | tr '\n\t' '  ' | sed 's:/\*[^*]*\*/::g' | tr -s ' '
}
src() {
	fn "$1" 'int64_t tisp_reg_map_set(uint32_t a0, uint32_t a1)' | grep -q 'tisp_mdns_reg_trig)(s1); return 0;' || no "tisp_reg_map_set does not return 0 after the MDNS start (stock 0x17d34)" || return 1
	fn "$1" 'int32_t tisp_wdr_main_interrupt_static(void)' | grep -q 'tisp_event_push(0, (uintptr_t)&event); return 1;' || no "tisp_wdr_main_interrupt_static does not return 1 (stock 0x42004)" || return 1
	b=$(fn "$1" 'int32_t tisp_wdr_main_init(uint32_t a0, uint32_t a1)')
	case "$b" in *'system_irq_func_set(11, tisp_wdr_main_interrupt_static); return tisp_event_set_cb(0, 15, (uintptr_t)tisp_wdr_main_process); }'*) ;; *) no "tisp_wdr_main_init hooks (stock 0x4328c, 0x432c8)" || return 1 ;; esac
	[ "$(echo "$b" | grep -o ' / 15);' | wc -l)" = 2 ] && echo "$b" | grep -q '(a0 + 5000) / 10000;' || no "tisp_wdr_main_init block sizes (stock 0x43144, 0x43170, 0x431f8)" || return 1
	fn "$1" 'int32_t tisp_bcsh_ct_update(uintptr_t bcsh, uint32_t ct)' | grep -q 'return tisp_bcsh_ct_set_parameter((void \*)bcsh, ct);' || no "tisp_bcsh_ct_update does not write the CT matrix (stock 0x6a7c0)" || return 1
	return 0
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
s/^    return 0;	\/\* stock 0x17d34.*/    return (int64_t)v0;/
s/^    return 1;	\/\* stock 0x42004.*/    return 0;/
s/system_irq_func_set(11, tisp_wdr_main_interrupt_static);/tisp_wdr_main_interrupt_static();/
s/((uintptr_t)s2 - 1) \/ 15);/((uintptr_t)s2 - 1));/
s/^    return tisp_bcsh_ct_set_parameter((void \*)bcsh, ct);/    return 0;/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t40_dev1906.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${ORACLE_N:-60}" 2>&1); rc=$?
k=$(echo "$out" | grep -c ' 0 mismatches$')
[ $rc = 0 ] && [ "$k" = 11 ] || { echo "$out" | tail -8; echo "$N: oracle FAIL (rc $rc, $k of 11 functions equal)"; exit 1; }
echo "$N: oracle ok (stock == ours, $k functions)"
