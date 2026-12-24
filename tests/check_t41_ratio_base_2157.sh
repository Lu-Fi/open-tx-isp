#!/bin/sh
# check_t41_ratio_base_2157.sh [--mutate]   (openimp #2157)
# T41 DPC / DRC ratio bases (t41_dpc_ratio_apply / t41_drc_ratio_apply snapshots) are dropped together with the gamma
# base by t41_param_bases_invalidate wherever the parameter set is (re)loaded or switched: SwitchBin
# (t41_tuning_switch_bin), the day/night bank worker, tisp_deinit, tisp_init, tisp_core_switch_bin.  Stock
# tisp_s_dpc_ratio 0x4ed58 / tisp_s_drc_ratio 0x637d4 scale from the pristine bank of the current mode every call.
# Source guard (+ --mutate source mutants); own model (T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/model_t41_ratio_base_2157.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fnbody() { awk -v s="$2" 'index($0, s) == 1 && $0 !~ /;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	fnbody "$1" 'static void t41_param_bases_invalidate(void)' > "$T/h.c"
	for v in t41_gamma_base_valid t41_dpc_base_valid t41_drc_base_valid; do
		grep -q "^    $v = false;\$" "$T/h.c" || { echo "check_t41_ratio_base_2157: t41_param_bases_invalidate must clear $v"; return 1; }
	done
	for fn in 'static int t41_tuning_switch_bin(' 'static void t41_dn_bank_workfn(' 'int tisp_deinit(int channel)' \
		  'int64_t tisp_init(uint32_t channel' 'int64_t tisp_core_switch_bin(uint32_t channel'; do
		fnbody "$1" "$fn" | grep -q 't41_param_bases_invalidate();' || { echo "check_t41_ratio_base_2157: $fn must call t41_param_bases_invalidate"; return 1; }
	done
	# only the helper and the gamma "another parameter block" drop may clear the gamma flag alone
	[ "$(grep -c 't41_gamma_base_valid = false;' "$1")" = 2 ] || { echo "check_t41_ratio_base_2157: a gamma-only invalidation is left (use t41_param_bases_invalidate)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/^static void t41_param_bases_invalidate(void)$/,/^}$/{/t41_dpc_base_valid = false;/d}' \
		 '/^static void t41_param_bases_invalidate(void)$/,/^}$/{/t41_drc_base_valid = false;/d}' \
		 '/^static void t41_param_bases_invalidate(void)$/,/^}$/{/t41_gamma_base_valid = false;/d}' \
		 's/^    t41_param_bases_invalidate();\t\/\* day\/night parameter set \*\//    t41_gamma_base_valid = false;/' \
		 's/^    t41_param_bases_invalidate();\t\/\* new bin\/param load \*\//    (void)0;/' \
		 '/^static void t41_dn_bank_workfn(/,/^}$/{s/t41_param_bases_invalidate();/t41_gamma_base_valid = false;/}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ratio_base_2157: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ratio_base_2157: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ratio_base_2157: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ratio_base_2157: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_ratio_base_2157.py" "$T41_NOINL_O" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches' || { echo "check_t41_ratio_base_2157: model FAIL: $out"; exit 1; }
echo "check_t41_ratio_base_2157: ok ($out)"
