#!/bin/sh
# check_t41_dnrefresh_1906.sh [--mutate]   (openimp #1906)
# T41 day / night reload of the gain-driven blocks: tisp_dmsc_dn_params_refresh must hand the gain of the last refresh
# (block info +8, stock 0x42534) to the register refresh.  The lift dropped that argument; the row was triaged "dead" in
# t41_callarg_triage.txt and stayed there when the bank switch (t41_dn_bank_work) began to call the function.
# Source guard + mutants; the oracle (DMSC CDNS YDNS YSP SDNS on a real sensor bin, 144 cases each) needs T41_OEM_KO,
# T41_NOINL_O and T41_AWB_BIN (python3 unicorn + pyelftools), else SKIP.
N=check_t41_dnrefresh_1906; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
src() {
	b=$(awk 'index($0, "int32_t tisp_dmsc_dn_params_refresh(uint32_t channel)") == 1 && !/;[ \t]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$1" | tr '\n\t' '  ' | tr -s ' ')
	case "$b" in *'t41_dmsc_info_checked(channel);'*'return tisp_dmsc_all_reg_refresh(channel, info && info[2] <= (16U << 16) ? info[2] : 0);'*) return 0 ;; esac
	echo "$N: FAIL: the DMSC reload does not pass the last gain (stock 0x42534)"; return 1
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	T=$(mktemp); trap 'rm -f "$T"' EXIT; k=0
	while read -r e; do
		sed "/^int32_t tisp_dmsc_dn_params_refresh(uint32_t channel)\$/,/^}/ $e" "$f" > "$T"
		cmp -s "$f" "$T" && { echo "$N: mutant did not apply: $e"; exit 1; }
		src "$T" > /dev/null && { echo "$N: mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/info\[2\] : 0/info[1] : 0/
s/info\[2\] : 0/0 : 0/
s/tisp_dmsc_all_reg_refresh(/tisp_dmsc_par_refresh(/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || [ ! -r "${T41_AWB_BIN:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / T41_AWB_BIN / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_dnrefresh_1906.py" "$T41_OEM_KO" "$T41_NOINL_O" --bin "$T41_AWB_BIN" 2>&1); rc=$?
k=$(echo "$out" | grep -c ' 0 mismatches$')
[ $rc = 0 ] && [ "$k" = 5 ] || { echo "$out" | tail -8; echo "$N: oracle FAIL (rc $rc, $k of 5 blocks equal)"; exit 1; }
echo "$N: oracle ok (stock == ours, $k blocks)"
