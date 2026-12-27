#!/bin/sh
# check_t31_bcsh_init_2038.sh [--mutate] [driver/t31]   (openimp #2038, B3-12)
# tiziano_bcsh_init runs again when the sensor or its mode changes.  Stock (0x2b0a4) clears only the BCSH attribute block
# and the BCSH_real words there: hue, brightness, contrast, saturation and the MJPEG fixed-contrast words of the user stay.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}; t=$d/tx_isp_tuning.c; n=check_t31_bcsh_init_2038
if [ $mut = 1 ]; then
	k=0
	for v in bcsh_contrast_user bcsh_hue_scaled s_bcsh_mjpeg_mode; do
		w=$(mktemp -d); sed "/^int tiziano_bcsh_init(void)/,/^}/s/^    BCSH_real = 1;/    $v = 0;\n&/" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $v"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done
	echo "$n: $k mutants caught"
fi
f=$(awk '/^int tiziano_bcsh_init\(void\)$/{on=1} on{print} on&&/^}/{exit}' "$t")
echo "$f" | grep -q 'memset(bcsh_attr_blob' || { echo "$n: FAIL tiziano_bcsh_init not found"; exit 1; }
if echo "$f" | grep -E '(bcsh_(hue|brightness|contrast|saturation)_user|bcsh_hue_scaled|s_bcsh_[a-z_]+) *='; then
	echo "$n: FAIL tiziano_bcsh_init resets a user control"; exit 1
fi
for v in bcsh_hue_user bcsh_brightness_user bcsh_contrast_user bcsh_saturation_user; do
	grep -q "^static uint8_t $v = 0x80;" "$t" || { echo "$n: FAIL $v does not start neutral"; exit 1; }
done
echo "$n: OK"
