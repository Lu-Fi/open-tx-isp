#!/bin/bash
# T32 / T33 defog soft path per frame vs the vendor instructions (openimp #1322): tests/t33_defogcost/dfs_emu.c
# (t32_defog_soft, built for mipsel with the kernel's -Os -ffreestanding) against Tiziano_defog_soft of the vendor
# tx-isp-t33.ko (and tx-isp-t32.ko when T32_OEM_KO is set) in Unicorn (tools/ko_emu/prof_t33_defog.py): the whole
# parameter block equal after two frames for random blocks of all 8 modes, the day / night defog sections of the
# cv2005 PRJ008 bins and edge kernels; the filtered (smooth on) bin groups within 1.10 x the vendor's instructions
# (per-tap bounds checks in t32_defog_img_filter: 1.32 x).  Then mutations: a wrong window clamp must change the
# output, the per-tap checks must break the limit.
# Needs T33_OEM_KO, T33_IQ_BIN (cv2005-PRJ008-day.bin, night.bin next to it), a mipsel-linux-gcc (T33_CC, else T40_CC),
# a host cc and python3 unicorn + pyelftools; else SKIP.
HERE=$(cd "$(dirname "$0")" && pwd)
KO=${T33_OEM_KO:-}; CC=${T33_CC:-${T40_CC:-}}; IQ=${T33_IQ_BIN:-}
if [ ! -r "$KO" ] || [ ! -r "$IQ" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "t33_defogcost_host: SKIP (T33_OEM_KO / T33_IQ_BIN / T33_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
W=$(mktemp -d); trap 'rm -rf $W' EXIT
D=$HERE/t33_defogcost; MAX=1.10
${HOSTCC:-cc} -Wall -I"$HERE/../driver/t32" "$D/sec_hex.c" -o $W/sechex || { echo "t33_defogcost_host: FAIL host build"; exit 1; }
BINS="--bin $IQ"; NIGHT=$(dirname "$IQ")/$(basename "$IQ" | sed 's/-day\.bin$/-night.bin/'); [ "$NIGHT" != "$IQ" ] && [ -r "$NIGHT" ] && BINS="$BINS --bin $NIGHT"
PY="python3 $HERE/../tools/ko_emu/prof_t33_defog.py"
"$D/build_emu.sh" "$CC" $W/ok.o || { echo "t33_defogcost_host: FAIL build"; exit 1; }
for k in "$KO" ${T32_OEM_KO:+"$T32_OEM_KO"}; do
	echo "vendor $(basename "$k"):"
	$PY "$k" $W/ok.o --sechelper $W/sechex $BINS --n ${N:-3} --ratio $MAX || { echo "t33_defogcost_host: FAIL ($(basename "$k"))"; exit 1; }
done
NM=0; NF=0
mut() {		# mut FROM TO : edit a copy of tx_isp_t32_defog.h; the run must fail
	rm -rf $W/d; mkdir -p $W/d; cp "$HERE"/../driver/t32/*.h $W/d/
	python3 - "$1" "$2" $W/d/tx_isp_t32_defog.h <<'PY' || { echo "t33_defogcost_host: mutation text not found: $1"; exit 1; }
import sys
a, b, p = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, "w").write(t.replace(a, b, 1))
PY
	"$D/build_emu.sh" "$CC" $W/m.o $W/d || { echo "t33_defogcost_host: FAIL mutation build: $1"; exit 1; }
	if $PY "$KO" $W/m.o --sechelper $W/sechex $BINS --n 1 --ratio $MAX > $W/mlog 2>&1; then echo "t33_defogcost_host: FAIL mutation not detected: $1 => $2"; NF=$((NF + 1)); else NM=$((NM + 1)); fi
}
mut 'dr1 = r + rad > 9 ? 9 - r : rad' 'dr1 = r + rad > 9 ? 8 - r : rad'
mut 'dc0 = c < rad ? -c : -rad' 'dc0 = c < rad ? -c : 1 - rad'
mut 'for (dc = dc0; dc <= dc1; dc++) {' 'for (dc = dc0; dc <= dc1; dc++) { if (c + dc < 0 || c + dc > 17 || r + dr < 0 || r + dr > 9) continue;'
echo "t33_defogcost_host: mutations $NM detected, $NF not detected"
[ $NF = 0 ] || exit 1
echo "t33_defogcost_host: ok"
