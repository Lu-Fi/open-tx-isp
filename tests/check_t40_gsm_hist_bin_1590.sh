#!/bin/sh
# check_t40_gsm_hist_bin_1590.sh [--mutate]   (openimp #1590)
# Stock tx-isp-t40.ko tisp_gsm_set_hist_bin 0x712f0 copies 4 bytes to tisp_gsm_{main,sec}_hist_last + 0x414 (BYTE
# offset: addiu a0,s1,1044; li a2,4) inside the 0x41c-byte tables.  The lift used a uint32_t pointer + 0x414
# (byte 0x1050, 3124 bytes past the table end).  Source guard: byte-typed table pointer, offset + 4 <= table size.
# --mutate: the old word-pointer form must fail.
cd "$(dirname "$0")" || exit 2
SRC=../driver/t40/tx_isp_t40_recovered.c
check() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
a = s.find('int32_t tisp_gsm_set_hist_bin(uint32_t channel, uint32_t src)\n{')
if a < 0: sys.exit('FAIL: tisp_gsm_set_hist_bin not found')
f = re.sub(r'/\*.*?\*/', '', s[a:s.index('\n}\n', a)], flags=re.S)
m = re.search(r'#define T40_GSM_HIST_BIN_OFF (0x[0-9a-fA-F]+)U?', s)
sz = {n: int(v) for n, v in re.findall(r'unsigned char __attribute__\(\(aligned\(4\)\)\) (tisp_gsm_(?:main|sec)_hist_last)\[(\d+)\]', s)}
bad = []
if not m or int(m.group(1), 16) != 0x414: bad.append('offset is not the stock byte offset 0x414')
if len(sz) != 2 or any(v != 0x41c for v in sz.values()): bad.append('hist_last tables are not 0x41c bytes')
if not re.search(r'unsigned char \*hist;', f): bad.append('table pointer is not byte-typed')
if not re.search(r'memcpy\(hist \+ T40_GSM_HIST_BIN_OFF, \(const void \*\)\(uintptr_t\)src,\s*sizeof\(uint32_t\)\);', f):
    bad.append('copy is not 4 bytes at hist + 0x414')
if m and sz and int(m.group(1), 16) + 4 > min(sz.values()): bad.append('copy ends past the table')
if bad: sys.exit('FAIL: ' + '; '.join(bad))
PY
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp "${TMPDIR:-/tmp}/t40hb.XXXXXX.c"); trap 'rm -f $T' EXIT
	check $SRC || { echo "FAIL: unmutated source does not pass"; exit 1; }
	n=0
	for m in 's/^    unsigned char \*hist;$/    uint32_t *hist;/' 's/^#define T40_GSM_HIST_BIN_OFF 0x414U$/#define T40_GSM_HIST_BIN_OFF 0x418U/' \
		's/memcpy(hist + T40_GSM_HIST_BIN_OFF, (const void \*)(uintptr_t)src,/memcpy(hist + 4 * T40_GSM_HIST_BIN_OFF, (const void *)(uintptr_t)src,/'; do
		sed "$m" $SRC > $T
		cmp -s $SRC $T && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if check $T > /dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		n=$((n + 1))
	done
	echo "check_t40_gsm_hist_bin_1590: $n/$n mutations killed"
else
	check $SRC || exit 1
	echo "check_t40_gsm_hist_bin_1590: OK"
fi
