#!/bin/sh
# check_t21_builtin_bank_2536.sh [--mutate] [driver/t21]   (openimp #2536)
# Until a tuning bin is loaded T21 runs on the day / night tables of the stock tx-isp-t21.ko (.data tparams_day 0x15dd0,
# tparams_night 0x2b150, each + 0x6640, 0xed40 bytes); before, both were zero.  Host run of the real
# t21_builtin_bank_load() on common/tx_isp_bankpack.h and tx_isp_t21_builtin_bank.inc: the filled banks are the stock's
# (sha256; bytes of T21_OEM_KO when readable), the directory in front stays, cut and damaged blocks stay inside both
# buffers.  Source guard: the module data init calls it.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=${1:-$H/../driver/t21}; n=check_t21_builtin_bank_2536; CC=${HOSTCC:-cc}
SHA=9893a1d59fa732a6fd942af57a2fdf56d3052d9a5c1c706a55b80c374075e32f
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef uint32_t u32; typedef uint8_t u8;
#define __init
#define __initconst
#define vmalloc malloc
#define vfree free
#define pr_warn(...) printf(__VA_ARGS__)
static unsigned char tparams_day[0x15380], tparams_night[0x15380];
#include "tx_isp_bankpack.h"
#include "tx_isp_t21_builtin_bank.inc"
#include "fn.h"
#define PG 65536
/* n bytes that end (hi) or start at an unmapped page: an access outside is a SIGSEGV */
static u8 *edge(u32 n, int hi)
{
	u32 m = (n + PG - 1) / PG * PG; u8 *b = (u8 *)mmap(0, m + 2 * PG, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) + PG;
	mprotect(b, m, PROT_READ | PROT_WRITE);
	return hi ? b + m - n : b;
}
int main(void)
{
	u32 n = sizeof(t21_builtin_bank), size = 2 * 0xed40, i, k; u8 *p = edge(n, 1), *o = edge(size, 1);
	memset(tparams_day, 0xa5, 0x6640); memset(tparams_night, 0x5a, 0x6640);
	t21_builtin_bank_load();
	for (i = 0; i < 0x6640; i++) if (tparams_day[i] != 0xa5 || tparams_night[i] != 0x5a) return 1;
	fwrite(tparams_day + 0x6640, 1, 0xed40, stdout); fwrite(tparams_night + 0x6640, 1, 0xed40, stdout);
	for (i = 1; i < n; i += 97) {		/* cut: never complete */
		memcpy(p + n - i, t21_builtin_bank, i);
		if (!tx_isp_bank_unpack(p + n - i, i, o, size)) return 2;
	}
	for (k = 0; k < 2; k++, o = edge(size, 0)) for (i = 0; i < 4000; i++) {	/* damaged: any result, no access outside */
		memcpy(p, t21_builtin_bank, n); p[(i * 2654435761u) % n] ^= 1 + i % 255; p[(i * 40503u) % n] = 255;
		tx_isp_bank_unpack(p, n, o, size);
	}
	return 0;
}
C
run() {	# $1 = dir with the three files
	{ grep '^#define T21_TP_TABLES' "$1/tx_isp_t21_recovered.c"
	  awk '/^static void __init t21_builtin_bank_load\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_t21_recovered.c"; } > "$W/fn.h"
	$CC -w -O1 -o "$W/t" -I"$1" "$W/t.c" 2>/dev/null && "$W/t" > "$W/bank" || return 1
	[ "$(sha256sum "$W/bank" | cut -c1-64)" = "$SHA" ] || return 1
	if [ -r "${T21_OEM_KO:-}" ] && python3 -c 'import elftools' 2>/dev/null; then
		python3 - "$H/../tools" "$T21_OEM_KO" "$W/bank" <<'P' || return 1
import sys
sys.path.insert(0, sys.argv[1]); sys.dont_write_bytecode = True
from t21_builtin_bank import banks
sys.exit(banks(sys.argv[2]) != open(sys.argv[3], 'rb').read())
P
	fi
	awk '/^static void __init regtrace_patch_relocated_data\(void\)$/{p=1} p&&/^    t21_builtin_bank_load\(\);$/{f=1} p&&/^}/{exit} END{exit !f}' \
		"$1/tx_isp_t21_recovered.c"
}
cpy() { rm -rf "$W/m"; mkdir "$W/m"; cp "$d/../common/tx_isp_bankpack.h" "$d/tx_isp_t21_builtin_bank.inc" "$d/tx_isp_t21_recovered.c" "$W/m/" 2>/dev/null; }
cpy; run "$W/m" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r f m; do
		cpy; cp "$W/m/$f" "$W/o"; sed -i "$m" "$W/m/$f"
		cmp -s "$W/o" "$W/m/$f" && { echo "$n: mutation did not apply: $m"; exit 1; }
		if run "$W/m" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; exit 1; fi
		k=$((k + 1))
	done <<'M'
tx_isp_bankpack.h|s/off > o || //
tx_isp_bankpack.h|s/if (n > (u32)(end - in) || n > size - o)/if (n > size - o)/
tx_isp_bankpack.h|s/n += 4;/n += 5;/
tx_isp_t21_builtin_bank.inc|s/^\t0,/\t1,/
tx_isp_t21_recovered.c|s/^\t\t\tbuf\[T21_TP_TABLES_SIZE + i\] ^= buf\[i\];/\t\t\t;/
tx_isp_t21_recovered.c|s/memcpy(tparams_night + T21_TP_TABLES, buf/memcpy(tparams_day + T21_TP_TABLES, buf/
tx_isp_t21_recovered.c|s/^    t21_builtin_bank_load();$//
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
