#!/bin/sh
# t40_awb_get_attr_2570_oracle.sh [--mutate]: openimp #2570: T40 GetAwbAttr (tisp_g_awb_attr with its callee tisp_awb_get_attr) with the
# translated AWB chain live against the vendor tx-isp-t40.ko (0x84d9c / 0x341c8) in Unicorn (tools/ko_emu/t33_binoracle.py, hand spec
# tools/ko_emu/hand_t40/tisp_awb_get_attr.spec): the whole 76-byte attribute equal over 600 cases (mode 0..10 and above, mode 9 reads back
# as 0, the u16 gain pair, the live CT, the current gains as "start", custom block / frozen / start flag from tisp_tattr).
# --mutate: start gains from the register value (the code before #2570), the mode 9 rule dropped and the start flag not taken from the
# cache must fail.  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline), python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_awb_get_attr_2570_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
one() { # object
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$1" "$H/../tools/ko_emu/hand_t40/tisp_awb_get_attr.spec" --n 600 --cov 2>&1
}
out=$(one "$T40_RECOVERED_NOINL_O") || { echo "t40_awb_get_attr_2570_oracle: FAIL"; echo "$out" | cut -c1-300 | tail -4; exit 1; }
echo "$out" | grep -q "^t33_binoracle: [1-9][0-9][0-9]* cases, 0 mismatches" || { echo "t40_awb_get_attr_2570_oracle: FAIL (no clean run of 100+ cases)"; echo "$out" | tail -2; exit 1; }
echo "$out" | grep -q "^FAULTS tisp_g_awb_attr [1-9]" && { echo "t40_awb_get_attr_2570_oracle: FAIL faulting cases"; exit 1; }
echo "$out" | grep '^t33_binoracle:'
if [ "${1:-}" = --mutate ] && [ -r "${T40_KBUILD_CMD:-}" ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	SRC=$H/../driver/t40/tx_isp_t40_recovered.c
	k=0
	while IFS= read -r m; do
		sed "$m" "$SRC" >"$T/m.c"
		cmp -s "$SRC" "$T/m.c" && { echo "t40_awb_get_attr_2570_oracle: mutant changes nothing: $m"; exit 1; }
		SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_awb_get_attr_2570_oracle: mutant does not build"; exit 1; }
		one "$T/m.o" >"$T/out"
		grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_awb_get_attr_2570_oracle: mutant survived: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/attr->start.rgain = lcur\[0\];/attr->start.rgain = attr->gain.rgain;/
s/lmode == 9U ? 0U : lmode/lmode/
s/w\[16\] = tuning->channel\[vinum\].start;/w[16] = 1;/
M
	echo "t40_awb_get_attr_2570_oracle: $k/$k mutants killed"
fi
echo "t40_awb_get_attr_2570_oracle: ok"
