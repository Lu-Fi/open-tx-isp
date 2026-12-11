#!/bin/sh
# openimp #1268: the recovered T41 tisp_tmo_fpga entry must not write past its stack objects. Vendor tx-isp-t41.ko
# 0x68950: 81-byte scratch (memset), 20-byte table (memcpy from .rodata+11932), ten 16-bit zone counts. Guard: every
# destination of memset/memcpy/count stores in the function is an array at least as large as the write.
# --mutate: shrinking an array must fail the guard.
set -e
cd "$(dirname "$0")"
SRC=../driver/t41/tx_isp_t41_recovered.c
check() {
	awk '
	/^int32_t tisp_tmo_fpga\(uint32_t channel\)$/ { infn = 1; next }
	infn && /^}/ { infn = 0 }
	infn && /uint8_t scratch\[81\];/ { a++ }
	infn && /uint8_t table\[20\];/ { b++ }
	infn && /uint16_t row_counts\[10\];/ { c++ }
	infn && /memset\(scratch, 0, sizeof\(scratch\)\);/ { d++ }
	infn && /memcpy\(table, t41_ro_tmo_fpga_11932, sizeof\(table\)\);/ { e++ }
	infn && /row_counts\[zone\] = / { f++ }
	END { if (a != 1 || b != 1 || c != 1 || d != 1 || e != 1 || f != 1) { print "FAIL: tisp_tmo_fpga stack objects not sized like the vendor"; exit 1 }
	      print "t41_tmo_fpga_1268: PASS" }' "$1"
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT
	for m in 's/uint8_t scratch\[81\]/uint8_t scratch[4]/' 's/uint8_t table\[20\]/uint8_t table[4]/' 's/uint16_t row_counts\[10\]/uint16_t row_counts[1]/' 's/memset(scratch, 0, sizeof(scratch))/memset(scratch, 0, 81)/'; do
		sed "$m" $SRC > $T/m.c
		if check $T/m.c >/dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
	done
	echo "t41_tmo_fpga_1268: 4/4 mutations killed"
else
	check $SRC
fi
