#!/bin/sh
# t23_hand_2505_oracle.sh [--mutate]: openimp #2505: tiziano_awb_init and JZ_Isp_Get_Awb_Statistics (not reached in the shipped
# module) vs the stock tx-isp-t23.ko in Unicorn (tools/ko_emu/t33_binoracle.py, hand specs tools/ko_emu/hand_t23/<function>.spec).
# Every case must be equal, none may fault, every stock branch direction must run.  --mutate: the faults of the lifted forms
# (wrong object cleared, wrong gain table, scaled table offset, no frame counter reset) must fail.
# Needs T23_OEM_KO, T23_KBUILD_CMD (tests/t23_core_o.sh) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_KBUILD_CMD:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t23_hand_2505_oracle: SKIP (T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
SRC=$H/../driver/t23/tx_isp_t23_core.c
# no inlining, no IPA: the trapped callees stay calls with their own arguments; every static function is kept
T23_CORE_O_CFLAGS="-fkeep-static-functions -fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"
export T23_CORE_O_CFLAGS
one() { # function, object
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$2" "$H/../tools/ko_emu/hand_t23/$1.spec" --n "${N:-300}" --cov 2>&1
}
sh "$H/t23_core_o.sh" "$T/o.o" || { echo "t23_hand_2505_oracle: object does not build"; exit 1; }
for f in tiziano_awb_init JZ_Isp_Get_Awb_Statistics; do
	out=$(one $f "$T/o.o") || { echo "t23_hand_2505_oracle: FAIL $f"; echo "$out" | cut -c1-400 | tail -4; exit 1; }
	echo "$out" | grep "^coverage $f:" | grep -qv '(100.0 %)' && { echo "t23_hand_2505_oracle: FAIL $f coverage"; exit 1; }
	echo "$out" | grep -q "^coverage $f:" || { echo "t23_hand_2505_oracle: FAIL $f no coverage line"; exit 1; }
	echo "$out" | grep -q "^FAULTS $f [1-9]" && { echo "t23_hand_2505_oracle: FAIL $f has faulting cases"; exit 1; }
	echo "$out" | grep '^t33_binoracle:' | sed "s|^|$f: |"
done
if [ "${1:-}" = --mutate ]; then
	n=0
	while IFS='@' read -r f m; do
		sed "/^[a-z].* $f(.*[^;]\$/,/^}/$m" "$SRC" >"$T/m.c"
		cmp -s "$SRC" "$T/m.c" && { echo "t23_hand_2505_oracle: mutant changes nothing: $m"; exit 1; }
		sh "$H/t23_core_o.sh" "$T/m.o" "$T/m.c" || { echo "t23_hand_2505_oracle: mutant does not build: $m"; exit 1; }
		one "$f" "$T/m.o" >"$T/out"
		grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t23_hand_2505_oracle: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
tiziano_awb_init@s/memset(tisp_wb_attr, 0, 28);/memset(awb_array_r, 0, 28);/
tiziano_awb_init@s/_awb_mf_para, /_awb_parameter, /
JZ_Isp_Get_Awb_Statistics@s/awb_array_r)\[i\]/awb_array_r)[(4 * i) % 225]/
JZ_Isp_Get_Awb_Statistics@s/num == 50 ? 0 : num/num/
M
	echo "t23_hand_2505_oracle: $n/4 mutants killed"
	[ $n = 4 ] || exit 1
fi
echo "t23_hand_2505_oracle: ok"
