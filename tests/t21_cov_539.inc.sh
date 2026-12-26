# t21_cov_539.inc.sh: common body of check_t21_probes_539.sh / check_t21_params_539.sh (sets N, SET, SPECS)
mut=; [ "${1:-}" = "--mutate" ] && mut=--mutate
H=$(cd "$(dirname "$0")" && pwd); K=$H/../tools/ko_emu
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] ||
	! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_O / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
[ $SET = probes ] && O=$T21_RECOVERED_NOINL_O || O=$T21_RECOVERED_O
run() {	# run <label> <command>...: the last line must say "0 mismatches"
	l=$1; shift; out=$("$@" 2>&1) || { echo "$out" | tail -5 | cut -c1-600; echo "$N: FAILED ($l)"; exit 1; }
	case "$out" in *" 0 mismatches"*) echo "$N: $l: $(echo "$out" | grep ' 0 mismatches' | tail -1 | cut -c1-200)" ;; *) echo "$N: FAILED ($l did not run)"; exit 1 ;; esac
}
for s in $SPECS; do run "$s" python3 "$K/t33_binoracle.py" "$T21_OEM_KO" "$O" "$H/$s.spec" --n "${N_T21:-600}"; done
[ $SET = probes ] || for f in tisp_clm_param_array_set tisp_defog_param_array_get; do
	run "refused ids" python3 "$K/oracle_t21_param_refuse.py" "$T21_OEM_KO" "$O" --only $f
done
run "own rules" python3 "$K/oracle_t21_cov_539.py" "$T21_OEM_KO" "$T21_RECOVERED_O" "$T21_RECOVERED_NOINL_O" --set $SET
if [ -n "$mut" ]; then
	python3 "$K/oracle_t21_cov_539.py" "$T21_OEM_KO" "$T21_RECOVERED_O" "$T21_RECOVERED_NOINL_O" --set $SET --mutate --jobs "${HO_JOBS:-4}" ||
		{ echo "$N: FAILED (mutants)"; exit 1; }
fi
echo "$N: ok"
