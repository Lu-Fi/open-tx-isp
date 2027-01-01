#!/bin/bash
# T33 per-frame AE cost and result guard (openimp #1322): tests/t33_aecost/aecost_emu.c (t33_ae_frame + t33_ae_calc,
# built for mipsel with the kernel's -Os -ffreestanding) runs a closed 30 frame AE loop on the AE section of the
# cv2005 PRJ008 day bin in Unicorn (tools/ko_emu/prof_t33_ae.py).  The result trace (integration time, gains, mean,
# target and the histogram / luma / compensation snapshots per frame) must have the hash taken with the byte-wise word accessors (177557 instructions per frame), and the
# frame must stay under 100000 instructions (82001 with word loads in line).  Then mutations: a changed accessor must
# change the trace, the byte-wise accessor must break the limit.
# Needs T33_IQ_BIN (cv2005-PRJ008-day.bin), a mipsel-linux-gcc (T33_CC, else T40_CC), python3 unicorn + pyelftools; else SKIP.
HERE=$(cd "$(dirname "$0")" && pwd)
CC=${T33_CC:-${T40_CC:-}}; IQ=${T33_IQ_BIN:-}
if [ ! -r "$IQ" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "t33_aecost_host: SKIP (T33_IQ_BIN / T33_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
# openimp #1936: the trace belongs to the bin.  Both cv2005-PRJ008-day.bin builds are recorded (2026-12-24, unchanged
# from b15ace466 to next): the ingenic-sdk sensor-iq bin tools/oracle_env.sh sets since #1581 and the T33L flash bin
# the guard was written with (82001 instructions per frame, limit 100000; the SDK bin 54242, limit 66000 = the same
# 1.22 x headroom).
BIN=$(md5sum < "$IQ" | cut -c1-8)
case $BIN in 307538a2) REF=7eb74addc2380a3f; MAX=66000;; c07bdd1d) REF=878bd768328d2199; MAX=100000;;
*) echo "t33_aecost_host: SKIP (IQ bin md5 $BIN has no recorded AE trace: 307538a2 SDK / c07bdd1d T33L flash)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0;; esac
W=$(mktemp -d); trap 'rm -rf $W' EXIT
D=$HERE/t33_aecost; PY="python3 $HERE/../tools/ko_emu/prof_t33_ae.py"
"$D/build_emu.sh" "$CC" $W/ok.o || { echo "t33_aecost_host: FAIL build"; exit 1; }
$PY $W/ok.o "$IQ" --max $MAX > $W/log || { cat $W/log; echo "t33_aecost_host: FAIL"; exit 1; }
grep "insns/frame" $W/log
if ! grep -q "^t33 ae: trace $REF\$" $W/log; then
	grep "trace" $W/log; echo "t33_aecost_host: FAIL the AE result trace changed (expected $REF for IQ bin $BIN)"; exit 1
fi
NM=0; NF=0
mut() {		# mut FILE FROM TO : the run must fail (limit) or give another trace
	rm -rf $W/d; mkdir -p $W/d $W/common; cp "$HERE"/../driver/t32/*.h $W/d/; cp "$HERE"/../driver/common/*.h $W/common/
	python3 - "$2" "$3" $W/d/$1 <<'PY' || { echo "t33_aecost_host: mutation text not found: $2"; exit 1; }
import sys
a, b, p = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, "w").write(t.replace(a, b, 1))
PY
	"$D/build_emu.sh" "$CC" $W/m.o $W/d || { echo "t33_aecost_host: FAIL mutation build: $2"; exit 1; }
	if $PY $W/m.o "$IQ" --max $MAX > $W/mlog 2>&1 && grep -q "^t33 ae: trace $REF\$" $W/mlog; then echo "t33_aecost_host: FAIL mutation not detected: $2 => $3"; NF=$((NF + 1)); else NM=$((NM + 1)); fi
}
mut tx_isp_t32_stats.h 'return ((const struct t32_le_u32 *)(p + o))->v;' 'return ((const struct t32_le_u32 *)(p + o + 1))->v;'
mut tx_isp_t32_stats.h '((struct t32_le_u32 *)(p + o))->v = v;' '((struct t32_le_u32 *)(p + o))->v = v ^ 0x100;'
mut tx_isp_t32_stats.h '#define T32_LE_WORDS 1' '#undef T32_LE_WORDS'
mut tx_isp_t32_stats.h 'memcpy(dst, src, n);	/* separate blocks' 'memcpy(dst, src, n / 2);	/* separate blocks'
mut tx_isp_t33_stats.h 'return ((const struct t33_st_u32 *)p)->v;' 'return ((const struct t33_st_u32 *)p)->v >> 1;'
echo "t33_aecost_host: mutations $NM detected, $NF not detected"
[ $NF = 0 ] || exit 1
echo "t33_aecost_host: PASS"
