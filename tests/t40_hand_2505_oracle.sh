#!/bin/sh
# t40_hand_2505_oracle.sh [--mutate]: openimp #2505: T40 functions whose generated oracle spec compares random
# pointers or leftovers of trapped 64-bit helpers: the vendor tx-isp-t40.ko vs ours in Unicorn (tools/ko_emu/t33_binoracle.py)
# with the hand state specs tools/ko_emu/hand_t40/<function>.spec.  Every case must be equal, none may fault, every vendor
# branch direction must run.  --mutate: tisp_af_set_attr without the sensor-1 context (the code before #2505) must fail.
# Needs T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_hand_2505_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
one() { # function, object
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$2" "$H/../tools/ko_emu/hand_t40/$1.spec" --n "${N:-300}" --cov 2>&1
}
bad=0
run() { # function, branch directions
	out=$(one "$1" "$T40_RECOVERED_NOINL_O") || { echo "t40_hand_2505_oracle: FAIL $1"; echo "$out" | cut -c1-400 | tail -4; bad=1; return; }
	echo "$out" | grep -q "^coverage $1: $2 branch directions" || { echo "t40_hand_2505_oracle: FAIL $1 coverage, want $2"; bad=1; return; }
	echo "$out" | grep -q "^FAULTS $1 [1-9]" && { echo "t40_hand_2505_oracle: FAIL $1 has faulting cases"; bad=1; return; }
	echo "$out" | grep '^t33_binoracle:' | sed "s|^|$1 ($2): |"
}
run system_reg_set_ae_trig 10/10
run tisp_af_set_attr 2/2
run tisp_awb_params_refresh 14/14
run tisp_lce_curve_init_default 6/6
# tisp_adr_param_array_get.spec runs in the merge oracle only (tools/ko_emu/oracle_auto.py, -fkeep-static-functions): nothing
# that the driver calls sets sec_adr_paras, so this object has no such symbol
run tisp_gsm_main_long_process_api 14/14
run tisp_gsm_sec_long_process_api 14/14
run tisp_gamma_deinit 12/12	# openimp #2573
run tisp_ae_main_deinit 6/6	# openimp #2127: ours also clears the two flicker pointers (GLOBAL c:0)
run tisp_hldc_main_init 2/2	# openimp #2613: ours holds t40_hldc_lock, the specs name the differences
run tisp_hldc_param_array_get 1/2	# sensor 1 has no init in ours
run tisp_hldc_param_array_set 1/2
[ $bad = 0 ] || exit 1
if [ "${1:-}" = --mutate ] && [ -r "${T40_KBUILD_CMD:-}" ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	SRC=$H/../driver/t40/tx_isp_t40_recovered.c
	sed '/^int32_t tisp_af_set_attr(uint32_t bank, uint32_t attr_addr)$/,/^}/s/^    if (af->ready)$/    if (!sec \&\& af->ready)/' "$SRC" >"$T/m.c"
	cmp -s "$SRC" "$T/m.c" && { echo "t40_hand_2505_oracle: mutant changes nothing"; exit 1; }
	SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_hand_2505_oracle: mutant does not build"; exit 1; }
	one tisp_af_set_attr "$T/m.o" >"$T/out"
	grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_hand_2505_oracle: mutant survived"; exit 1; }
	sed '/^int32_t tisp_gamma_deinit(uint32_t channel)$/,/^}/s/^    t40_gamma_ctx_tab\[channel\] = 0;$//' "$SRC" >"$T/m.c"
	cmp -s "$SRC" "$T/m.c" && { echo "t40_hand_2505_oracle: mutant changes nothing"; exit 1; }
	SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_hand_2505_oracle: mutant does not build"; exit 1; }
	one tisp_gamma_deinit "$T/m.o" >"$T/out"
	grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_hand_2505_oracle: mutant survived"; exit 1; }
	sed '/^int32_t tisp_ae_main_deinit(void)$/,/^}/s/^    fliker_para = 0;$//' "$SRC" >"$T/m.c"
	cmp -s "$SRC" "$T/m.c" && { echo "t40_hand_2505_oracle: mutant changes nothing"; exit 1; }
	SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_hand_2505_oracle: mutant does not build"; exit 1; }
	one tisp_ae_main_deinit "$T/m.o" >"$T/out"
	grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_hand_2505_oracle: mutant survived"; exit 1; }
	sed '/^int32_t tisp_ae_main_deinit(void)$/,/^}/s/^    private_kfree((void \*)fliker_para);$/    private_kfree((void *)fliker_info);/' "$SRC" >"$T/m.c"
	cmp -s "$SRC" "$T/m.c" && { echo "t40_hand_2505_oracle: mutant changes nothing"; exit 1; }
	SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_hand_2505_oracle: mutant does not build"; exit 1; }
	one tisp_ae_main_deinit "$T/m.o" >"$T/out"
	grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_hand_2505_oracle: mutant survived"; exit 1; }
	hldc() { # function, sed script
		sed "/^int[0-9]*_t $1(.*)\$/,/^}/$2" "$SRC0" >"$T/m.c"
		cmp -s "$SRC0" "$T/m.c" && { echo "t40_hand_2505_oracle: mutant changes nothing"; exit 1; }
		SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_hand_2505_oracle: mutant does not build"; exit 1; }
		one "$1" "$T/m.o" >"$T/out"
		grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_hand_2505_oracle: mutant survived ($1)"; exit 1; }
	}
	SRC0=$H/../driver/t40/tx_isp_t40_recovered.c
	hldc tisp_hldc_main_init 's/^    main_hldc_para = (uintptr_t)p;$//'
	hldc tisp_hldc_param_array_get 's/sizeof(\*para));$/28);/'
	hldc tisp_hldc_param_array_set 's/ + 68U, 3);$/ + 68U, 1);/'
	echo "t40_hand_2505_oracle: 7/7 mutants killed"
fi
echo "t40_hand_2505_oracle: ok"
