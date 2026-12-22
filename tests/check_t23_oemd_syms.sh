#!/bin/sh
# openimp #539: driver/t23/tx_isp_t23_adr_syms.inc (names for the T23 ADR / defog OEM blobs) matches the symbol table
# of the stock tx-isp-t23.ko (tools/t23_oemd_syms.py --check), and no accessor leaves its blob.
# Needs T23_OEM_KO (md5 8237acb18a548d8ad8c2d3fcf1517724) for the first part, else only the range check runs.
cd "$(dirname "$0")" || exit 2
INC=../driver/t23/tx_isp_t23_adr_syms.inc
python3 - $INC <<'PY' || exit 1
import re, sys
n = 0
for m in re.finditer(r'#define oemd_(\w+) T23_ADR_([DB])\(0x([0-9a-f]+)u\)\t/\* (\d+) \*/', open(sys.argv[1]).read()):
    a, size = int(m.group(3), 16), int(m.group(4)); lo, ln = {"D": (0x2c120, 28064), "B": (0x10a30, 19216)}[m.group(2)]
    if not (lo <= a and a + size <= lo + ln):
        print("FAIL: oemd_%s leaves its blob" % m.group(1)); sys.exit(1)
    n += 1
if n < 300: print("FAIL: only %d accessors parsed" % n); sys.exit(1)
print("t23_oemd_syms: %d accessors inside the blobs" % n)
PY
if [ -f "$T23_OEM_KO" ] && [ "$(md5sum < "$T23_OEM_KO" | cut -c1-32)" = 8237acb18a548d8ad8c2d3fcf1517724 ]; then
	python3 ../tools/t23_oemd_syms.py "$T23_OEM_KO" --check $INC || exit 1
else
	echo "t23_oemd_syms: SKIP symbol table compare (T23_OEM_KO not set or another vendor build)"
fi
