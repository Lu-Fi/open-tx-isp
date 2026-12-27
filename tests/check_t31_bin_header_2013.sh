#!/bin/sh
# check_t31_bin_header_2013.sh [--mutate] [driver/t31]   (openimp #2013)
# The tuning bin loader refuses what the stock tiziano_load_parameters (0x158bc) refuses: wrong version string, header
# flag or checksum; also a size word beyond the file and a short file.  Host run of tx_isp_t31_binhdr.h on synthetic bins
# (checksum computed here, table = first 8 words of the CRC-32 table) and on every bin of T31_TUNING_BINS.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t31}; n=check_t31_bin_header_2013; CC=${HOSTCC:-cc}
run() {	# $1 = driver dir
	w=$(mktemp -d)
	cat > "$w/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "tx_isp_t31_binhdr.h"
static u32 f[0x18 / 4 + 64];
static u32 crc_tab(u32 i) { int k; for (k = 0; k < 8; k++) i = i & 1 ? (i >> 1) ^ 0xedb88320 : i >> 1; return i; }
static void good(void)
{
	u32 i, c = 0;
	memset(f, 0, sizeof(f)); strcpy((char *)f, "2.10"); strcpy((char *)f + 8, "header0"); f[4] = 64 * 4;
	for (i = 0; i < 64; i++) { f[6 + i] = i * 2654435761u; c ^= f[6 + i]; c ^= crc_tab(c & 7); }
	f[5] = c;
}
#define T(name, want, size) do { if ((t31_tuning_bin_bad(f, size) == 0) != (want)) { puts("case " name); bad = 1; } } while (0)
int main(int argc, char **argv)
{
	int bad = 0, i; u32 z = sizeof(f);
	good(); T("good", 1, z); T("short", 0, 0x10); T("size word", 0, z - 4);
	((char *)f)[3] = '1'; T("version", 0, z);
	good(); ((char *)f)[14] = '1'; T("flag", 0, z);
	good(); f[20] ^= 0x100; T("data bit", 0, z);
	good(); f[5]++; T("checksum", 0, z);
	good(); f[4] = 0xfffffffc; T("huge size", 0, z);
	for (i = 1; i < argc; i++) {
		static u32 b[0x40000]; FILE *p = fopen(argv[i], "rb"); size_t k = p ? fread(b, 1, sizeof(b), p) : 0;
		if (p) fclose(p);
		if (t31_tuning_bin_bad(b, k)) { printf("bin %s\n", argv[i]); bad = 1; }
	}
	return bad;
}
C
	set --; [ -d "${T31_TUNING_BINS:-}" ] && set -- "$T31_TUNING_BINS"/*.bin
	$CC -Wall -o "$w/t" -I"$RD" "$w/t.c" && "$w/t" "$@"; r=$?; rm -rf "$w"; return $r
}
RD=$d; run || { echo "$n: FAIL"; exit 1; }
# the loader asks before it copies or allocates anything
awk '/^static int tisp_load_single_bin_file\(/{on=1} on&&/t31_tuning_bin_bad\(file_buf, file_size\)/{c=1}
	on&&/TISP_PARAM_BLOCK_SIZE \* \(is_custom \? 1 : 2\)/{s=1} on&&/tisp_alloc_param_block|memcpy\(/{if(!c||!s)exit 1; m=1}
	on&&/^}/{exit !m}' "$d/tx_isp_tuning.c" || { echo "$n: FAIL the loader does not check first"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	for m in 's/"2.10", 8)/"2.10", 3)/' 's/"header0", 8)/"header0", 6)/' 's/c ^= tab\[c & 7\];/c ^= tab[c \& 3];/' \
	         's/if (n > (file_size/if (0 \&\& n > (file_size/' 's/return c == w\[5\] ? 0/return c ? 0/'; do
		w=$(mktemp -d); sed "$m" "$d/tx_isp_t31_binhdr.h" > "$w/tx_isp_t31_binhdr.h"
		cmp -s "$d/tx_isp_t31_binhdr.h" "$w/tx_isp_t31_binhdr.h" && { echo "$n: mutation did not apply: $m"; exit 1; }
		RD=$w; if (run) >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
