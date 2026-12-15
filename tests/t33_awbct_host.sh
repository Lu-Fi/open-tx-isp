#!/bin/bash
# T33 per-frame AWB, whole frames, against the instructions of the vendor tx-isp-t33.ko in Unicorn (openimp #1322):
# tisp_awb_process (long_par_update, spec_calculate, tisp_t33_awb_long_alogrithm with tisp_awb_ct_detect_simd_3 and its
# MXU2 code, set_gain) and ours (tests/t33_awbct/awbct_emu.c, built for mipsel with the kernel's -Os -ffreestanding)
# on the AWB section of a cv2005 PRJ008 IQ bin and synthetic scenes (tools/ko_emu/diff_t33_awbct.py); the MXU2
# instructions of both sides run on tools/ko_emu/mxu2_uc.py.  Parameter block, run state, history block, table and
# drop counter must be equal after every frame, with our MXU2 paths (as on the device) and with the scalar ones.
# Then: no memcpy / memset call of <= 8 bytes per frame (the kernel build is -ffreestanding: such a call is real),
# our instructions per frame within 10 % of the vendor's, and one-token mutations of the headers must be detected.
# Needs T33_OEM_KO, T33_IQ_BIN, a mipsel-linux-gcc with MXU2 mnemonics (T33_CC, else T40_CC) and python3 unicorn +
# pyelftools, else SKIP.
HERE=$(cd "$(dirname "$0")" && pwd)
KO=${T33_OEM_KO:-}; CC=${T33_CC:-${T40_CC:-}}; IQ=${T33_IQ_BIN:-}
if [ ! -r "$KO" ] || [ ! -r "$IQ" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "t33_awbct_host: SKIP (T33_OEM_KO / T33_IQ_BIN / T33_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
W=$(mktemp -d); trap 'rm -rf $W' EXIT
D=$HERE/t33_awbct; PY="python3 $HERE/../tools/ko_emu/diff_t33_awbct.py"
if ! "$D/build_emu.sh" "$CC" $W/ok.o 2> $W/build.log; then
	if grep -qi "unrecognized opcode\|mxu2" $W/build.log; then echo "t33_awbct_host: SKIP (the assembler of $CC has no MXU2 mnemonics)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
	cat $W/build.log; echo "t33_awbct_host: FAIL build"; exit 1
fi
$PY "$KO" $W/ok.o "$IQ" --n ${N:-3} --frames ${FRAMES:-5} --mx 1 --quiet > $W/mx.log || { cat $W/mx.log; echo "t33_awbct_host: FAIL (MXU2 paths)"; exit 1; }
grep -E "^t33 awbct: [0-9]|^insns|^library|^AWBG" $W/mx.log
# #1469: the AWBG list words of tisp_awb_set_gain must have been compared
grep -qE "^AWBG gain words compared in [1-9]" $W/mx.log || { echo "t33_awbct_host: FAIL no AWBG gain words compared"; exit 1; }
$PY "$KO" $W/ok.o "$IQ" --n 1 --frames 4 --mx 0 --quiet --seed 11 > $W/sc.log || { cat $W/sc.log; echo "t33_awbct_host: FAIL (scalar paths)"; exit 1; }
grep -E "^t33 awbct: [0-9]" $W/sc.log
# cost guards (old code: 7369 memcpy calls of 4 / 2 bytes per frame, 1.41 x the vendor's instructions with MXU2 on)
python3 - $W/mx.log <<'PY' || { echo "t33_awbct_host: FAIL cost guard"; exit 1; }
import re, sys
t = open(sys.argv[1]).read()
v, o = map(int, re.search(r"insns/frame: vendor (\d+), ours (\d+)", t).groups())
small = int(re.search(r"library calls/frame ours:.*of <= 8 bytes: (\d+)", t).group(1))
mxn = int(re.search(r"our MXU2 insns (\d+)", t).group(1))
bad = []
if small: bad.append("%d library calls of <= 8 bytes per frame" % small)
if o * 100 > v * 110: bad.append("ours %d instructions per frame, vendor %d (> 110 %%)" % (o, v))
if not mxn: bad.append("no MXU2 instruction of ours ran")
if bad: print("t33_awbct_host: " + "; ".join(bad)); sys.exit(1)
print("t33_awbct_host: cost ok (ours %d / vendor %d instructions per frame = %.2f, small library calls 0)" % (o, v, o / v))
PY
NM=0; NF=0
mut() {		# mut MX FILE FROM TO : edit a copy of the headers, the oracle must fail
	rm -rf $W/d; mkdir -p $W/d; cp "$HERE"/../driver/t32/*.h $W/d/
	python3 - "$3" "$4" $W/d/$2 <<'PY' || { echo "t33_awbct_host: mutation text not found: $3"; exit 1; }
import sys
a, b, p = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, "w").write(t.replace(a, b, 1))
PY
	"$D/build_emu.sh" "$CC" $W/m.o $W/d || { echo "t33_awbct_host: FAIL mutation build: $3"; exit 1; }
	$PY "$KO" $W/m.o "$IQ" --n 1 --frames 3 --mx $1 --quiet > /dev/null 2>&1 && { echo "t33_awbct_host: FAIL mutation not detected: $3 => $4"; NF=$((NF + 1)); return; }
	NM=$((NM + 1))
}
mut 1 tx_isp_t32_awbdet.h 'VADDW(1, 1, 13);' 'VADDW(1, 1, 12);'
mut 1 tx_isp_t32_awbdet.h 'VSLLIW(12, 12, 8); VSRLW(11, 12, 5);' 'VSLLIW(12, 12, 7); VSRLW(11, 12, 5);'
mut 1 tx_isp_t32_awbdet.h 'VMFW(4, os);' 'VMFW(4, os + 1);'
mut 1 tx_isp_t33_awbL.h 'return ((const struct t33_aL_u16 *)(p + off))->v;' 'return ((const struct t33_aL_u16 *)(p + off + 2))->v;'
mut 1 tx_isp_t33_awbL.h '((struct t33_aL_u32 *)(p + off))->v = v;' '((struct t33_aL_u32 *)(p + off))->v = v + 1;'
mut 0 tx_isp_t32_awbdet.h 'd->tw[l] += w;' 'd->tw[l] += w >> 1;'
# #1469: the AWBG words themselves (not in the compared state blocks; before #1469 the oracle did not see these)
mut 1 tx_isp_t32_awb.h 'w[n].reg = 0x6044; w[n++].val = b_reg;' 'w[n].reg = 0x6044; w[n++].val = b_reg + 4;'
mut 1 tx_isp_t32_awb.h 'w[n].reg = 0x6040; w[n++].val = r_reg;' 'w[n].reg = 0x6040; w[n++].val = r_reg ^ 0x10000;'
echo "t33_awbct_host: mutations $NM detected, $NF not detected"
[ $((NM + NF)) -gt 0 ] || { echo "t33_awbct_host: FAIL 0 mutations ran"; exit 1; }
[ $NF = 0 ] || exit 1
echo "t33_awbct_host: PASS"
