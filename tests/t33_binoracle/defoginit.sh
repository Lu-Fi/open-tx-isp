#!/bin/sh
# T33 binary oracle block "defoginit" (openimp #539): tests/t33_binoracle/defoginit.c (driver/t32/tx_isp_t33_defog.h
# t33_defog_init with t33_defog_para1 / _para2 / _para3) vs the vendor tisp_defog_init and its register callees in
# Unicorn (tools/ko_emu/diff_t33_defoginit.py), then one-token mutations of the header that must be detected
# (lines: header @ from @ to).
# Needs T33_OEM_KO, T33_CC (else T40_CC) and python3 unicorn + pyelftools, else SKIP (run.sh checks).
H=$(cd "$(dirname "$0")" && pwd)
KO=${T33_OEM_KO:-}; CC=${T33_CC:-${T40_CC:-}}
PY="python3 $H/../../tools/ko_emu/diff_t33_defoginit.py"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
"$H/build_emu.sh" "$CC" "$H/defoginit.c" "$W/ok.o" || { echo "t33_binoracle defoginit: FAIL build"; exit 1; }
$PY "$KO" "$W/ok.o" --n "${N:-600}" > "$W/out" || { tail -30 "$W/out"; echo "t33_binoracle defoginit: FAIL"; exit 1; }
tail -1 "$W/out"
NM=0; NF=0
while IFS='@' read -r f a b; do
	[ -n "$f" ] || continue
	rm -rf "$W/d"; mkdir -p "$W/d"; cp "$H"/../../driver/t32/*.h "$W/d/"
	python3 - "$W/d/$f" "$a" "$b" <<'PY' || { echo "t33_binoracle defoginit: mutation text not found: $a"; exit 1; }
import sys
p, a, b = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, 'w').write(t.replace(a, b, 1))
PY
	"$H/build_emu.sh" "$CC" "$H/defoginit.c" "$W/m.o" "$W/d" 2>/dev/null || { echo "t33_binoracle defoginit: mutation does not build: $a"; exit 1; }
	if $PY "$KO" "$W/m.o" --n "${MUT_N:-80}" > /dev/null; then
		echo "t33_binoracle defoginit: mutation NOT detected: $a => $b"; NF=$((NF + 1))
	else NM=$((NM + 1)); fi
done <<'M'
tx_isp_t33_defog.h@return gain < 0x41 ? (val * gain) >> 6@return gain < 0x41 ? (val * gain) >> 5
tx_isp_t33_defog.h@0x7f - (((0x7f - val) * (0x80 - gain)) >> 6)@0x7f - (((0x7f - val) * (0x7f - gain)) >> 6)
tx_isp_t33_defog.h@(t33_defog_scale7(pair_b[k], gain_b) & 0x7f) << 7@(t33_defog_scale7(pair_b[k], gain_b) & 0x7f) << 8
tx_isp_t33_defog.h@sec[T33_DEFOG_S_LUT_D_GAIN]) & 0x3fff) >> 7);@sec[T33_DEFOG_S_LUT_D_GAIN]) & 0x3fff) >> 6);
tx_isp_t33_defog.h@(S8(T33_DEFOG_S_CTRL_24) & 1) << 24@(S8(T33_DEFOG_S_CTRL_24) & 1) << 25
tx_isp_t33_defog.h@t33_defog_b4(sec + T33_DEFOG_S_LUT_C + 4 * k)@t33_defog_b4(sec + T33_DEFOG_S_LUT_B + 4 * k)
tx_isp_t33_defog.h@pair[T33_DEFOG_PAIRS - 1] & 0x3fff@pair[T33_DEFOG_PAIRS - 2] & 0x3fff
tx_isp_t33_defog.h@(half_h % T33_DEFOG_CELL_H) << 16@(half_h % T33_DEFOG_CELL_W) << 16
tx_isp_t33_defog.h@(n > 0x8000 ? 3 : 2)@(n > 0x8000 ? 2 : 2)
tx_isp_t33_defog.h@dma + k * (T33_DEFOG_DMA_BYTES / T33_DEFOG_STAT_AREAS)@dma + k * (T33_DEFOG_DMA_BYTES / 2)
M
echo "t33_binoracle defoginit: mutations $NM detected, $NF not detected"
[ $((NM + NF)) -gt 0 ] || { echo "t33_binoracle defoginit: FAIL 0 mutations ran (a block with no mutation proves nothing; check MUTATIONS quoting, openimp #99)"; exit 1; }
[ $NF = 0 ] || exit 1
echo "t33_binoracle defoginit: PASS"
