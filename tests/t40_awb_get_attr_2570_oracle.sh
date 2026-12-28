#!/bin/sh
# t40_awb_get_attr_2570_oracle.sh [--mutate]: openimp #2570: T40 manual white balance against the vendor tx-isp-t40.ko in Unicorn
# (tools/ko_emu/t33_binoracle.py, hand specs tools/ko_emu/hand_t40/):
#  - tisp_g_awb_attr (with its callee tisp_awb_get_attr, 0x84d9c / 0x341c8) with the translated AWB chain live: the whole 76-byte
#    attribute equal over 600 cases (mode 0..10 and above, mode 9 reads back as 0, the u16 gain pair, the live CT, the current gains
#    as "start", custom block / frozen / start flag from tisp_tattr);
#  - tisp_awb_set_mode (0x33a3c) with the byte / u16 state pointers of the chain NOT word aligned (the old word-aligned check refused
#    every call, SetAwbAttr stored nothing on the camera): attribute words, mode byte, gain pair and update flag equal.
# --mutate: start gains from the register value (the code before #2570), the mode 9 rule dropped, the start flag not taken from the cache
# and the word-aligned pointer check back in tisp_awb_set_mode must each fail.  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O
# (tests/t40_recovered_o.sh --noinline), python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_awb_get_attr_2570_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
one() { # object, spec
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$1" "$H/../tools/ko_emu/hand_t40/$2.spec" --n 600 --cov 2>&1
}
for sp in tisp_awb_get_attr tisp_awb_set_mode; do
	out=$(one "$T40_RECOVERED_NOINL_O" $sp) || { echo "t40_awb_get_attr_2570_oracle: FAIL $sp"; echo "$out" | cut -c1-300 | tail -4; exit 1; }
	echo "$out" | grep -q "^t33_binoracle: [1-9][0-9][0-9]* cases, 0 mismatches" || { echo "t40_awb_get_attr_2570_oracle: FAIL $sp (no clean run of 100+ cases)"; echo "$out" | tail -2; exit 1; }
	echo "$out" | grep -q "^FAULTS [a-z_0-9]* [1-9]" && { echo "t40_awb_get_attr_2570_oracle: FAIL $sp faulting cases"; exit 1; }
	echo "$sp: $(echo "$out" | grep '^t33_binoracle:')"
done
if [ "${1:-}" = --mutate ] && [ -r "${T40_KBUILD_CMD:-}" ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	SRC=$H/../driver/t40/tx_isp_t40_recovered.c
	k=0
	while IFS='|' read -r sp m; do
		sed "$m" "$SRC" >"$T/m.c"
		cmp -s "$SRC" "$T/m.c" && { echo "t40_awb_get_attr_2570_oracle: mutant changes nothing: $m"; exit 1; }
		SRC="$T/m.c" sh "$H/t40_recovered_o.sh" --noinline "$T/m.o" || { echo "t40_awb_get_attr_2570_oracle: mutant does not build"; exit 1; }
		one "$T/m.o" $sp >"$T/out"
		grep -q '^t33_binoracle: [0-9]* cases, [1-9]' "$T/out" || { echo "t40_awb_get_attr_2570_oracle: mutant survived: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
tisp_awb_get_attr|s/attr->start.rgain = lcur\[0\];/attr->start.rgain = attr->gain.rgain;/
tisp_awb_get_attr|s/lmode == 9U ? 0U : lmode/lmode/
tisp_awb_get_attr|s/w\[16\] = tuning->channel\[vinum\].start;/w[16] = 1;/
tisp_awb_set_mode|s/if (!regtrace_is_kernel_ptr_any(mode_p) || !regtrace_is_kernel_ptr_any(gain_p)/if (!regtrace_is_kernel_ptr(mode_p) || !regtrace_is_kernel_ptr_any(gain_p)/
M
	echo "t40_awb_get_attr_2570_oracle: $k/$k mutants killed"
fi
echo "t40_awb_get_attr_2570_oracle: ok"
