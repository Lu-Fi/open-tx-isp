#!/bin/sh
# check_t31_builtin_bank_2014.sh [--mutate] [driver/t31]   (openimp #2014, B-03 a, B6-03, B6-04)
# Without a valid tuning bin the driver runs the tuning bank that is built into the stock tx-isp-t31.ko (before: zeroed
# banks, the ISP delivered no frame at all).  Host run of tx_isp_t31_bankpack.h on tx_isp_tuning_builtin_bank.inc: the
# unpacked bank is the stock's (sha256; bytes of T31_OEM_KO when readable), and every cut or damaged block stays inside
# both buffers.  Source guard: tisp_init loads it when the bin load fails and then activates the day bank.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t31}; n=check_t31_builtin_bank_2014; CC=${HOSTCC:-cc}
SHA=8810716e05319c20365dae6d1c7688fc78f4029ea4f311f5f8bf9c4414325608
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef uint32_t u32; typedef uint8_t u8;
#include "tx_isp_t31_bankpack.h"
#include "tx_isp_tuning_builtin_bank.inc"
#define SIZE 0x137f0
#define PG 65536
/* n bytes that end (hi) or start at an unmapped page: an access outside is a SIGSEGV */
static u8 *edge(u32 n, int hi)
{
	u32 m = (n + PG - 1) / PG * PG; u8 *b = mmap(0, m + 2 * PG, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) + PG;
	mprotect(b, m, PROT_READ | PROT_WRITE);
	return hi ? b + m - n : b;
}
int main(void)
{
	u32 n = sizeof(t31_builtin_bank), i, k; u8 *p = edge(n, 1), *o = edge(SIZE, 1);
	if (t31_bank_unpack(t31_builtin_bank, n, o, SIZE)) return 1;
	fwrite(o, 1, SIZE, stdout);
	for (i = 1; i < n; i += 97) {		/* cut: never complete */
		memcpy(p + n - i, t31_builtin_bank, i);
		if (!t31_bank_unpack(p + n - i, i, o, SIZE)) return 2;
	}
	for (k = 0; k < 2; k++, o = edge(SIZE, 0)) for (i = 0; i < 4000; i++) {		/* damaged bytes: result free, no access outside */
		memcpy(p, t31_builtin_bank, n); p[(i * 2654435761u) % n] ^= 1 + i % 255; p[(i * 40503u) % n] = 255;
		t31_bank_unpack(p, n, o, SIZE);
	}
	return 0;
}
C
run() {	# $1 = driver dir
	$CC -w -o "$W/t" -I"$1" "$W/t.c" && "$W/t" > "$W/bank" || return 1
	[ "$(sha256sum "$W/bank" | cut -c1-64)" = "$SHA" ] || return 1
	if [ -r "${T31_OEM_KO:-}" ] && python3 -c 'import elftools' 2>/dev/null; then
		python3 - "$H/../tools" "$T31_OEM_KO" "$W/bank" <<'P' || return 1
import sys
sys.path.insert(0, sys.argv[1]); sys.dont_write_bytecode = True
from t31_builtin_bank import bank
sys.exit(bank(sys.argv[2]) != open(sys.argv[3], 'rb').read())
P
	fi
	awk '/^int tisp_init\(void \*sensor_info_arg, char \*param_name\)$/{on=1} on&&/ret = tiziano_load_parameters\(param_name\);/{l=NR}
		on&&/ret = tisp_load_builtin_bank\(\);/{b=NR} on&&/tisp_set_active_param_block\(tparams_day, "day"\);/{exit !(l && l<b && b<NR)}' \
		"$1/tx_isp_tuning.c" || return 1
	awk '/^static int tisp_load_builtin_bank\(void\)$/{on=1} on{print} on&&/^}/{exit}' "$1/tx_isp_tuning.c" > "$W/f"
	grep -q 'memcpy(tparams_night, tparams_day, TISP_PARAM_BLOCK_SIZE);' "$W/f" && grep -q 'tuning_bin_loaded = true;' "$W/f"
}
run "$d" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r f m; do
		rm -rf "$W/m"; mkdir "$W/m"; cp "$d/tx_isp_t31_bankpack.h" "$d/tx_isp_tuning_builtin_bank.inc" "$d/tx_isp_tuning.c" "$W/m/"
		sed -i "$m" "$W/m/$f"; cmp -s "$d/$f" "$W/m/$f" && { echo "$n: mutation did not apply: $m"; exit 1; }
		if run "$W/m" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
tx_isp_t31_bankpack.h|s/off > o || //
tx_isp_t31_bankpack.h|s/if (n > (u32)(end - in) || n > size - o)/if (n > size - o)/
tx_isp_t31_bankpack.h|s/n += 4;/n += 5;/
tx_isp_tuning_builtin_bank.inc|s/^\t0,/\t1,/
tx_isp_tuning.c|s/^\t\tret = tisp_load_builtin_bank();/\t\tret = 0;/
tx_isp_tuning.c|s/^\tmemcpy(tparams_night, tparams_day, TISP_PARAM_BLOCK_SIZE);//
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
