#!/bin/sh
# check_t31_mdns_bulk_1203.sh [--mutate]   (Lu-Fi/openimp#1203)
# tisp_mdns_set_par_cfg (driver/t31/tx_isp_tuning.c, cut out and run on the host): every id 0x180..0x356 once at its
# running offset, no register refresh while the block is half loaded, then the lists of the active bank and the user's
# temper strength exactly once.  With T31_OEM_KO and T31_TUNING_BINS: what the stock does instead (loses both).
H=$(cd "$(dirname "$0")" && pwd); n=check_t31_mdns_bulk_1203
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {
	python3 "$H/t31_binoracle/extract.py" "$1" "$W/x.h" tisp_mdns_set_par_cfg || return 2
	cat > "$W/t.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <errno.h>
static int mdns_bulk_loading, mdns_wdr_en, data_9ab00 = 0x80;
static char buf[0x8000];
static int next = 0x180, off, bad, sel, ratio, fail_id = -1;
static int tisp_mdns_param_size(int id) { return id % 3 ? 36 : 4; }
static int tisp_mdns_param_array_set(int id, void *p, int *sz)
{
	if (id != next++ || p != buf + off || !mdns_bulk_loading)
		bad++;
	off += tisp_mdns_param_size(id);
	if (id == fail_id)
		return -1;
	*sz = tisp_mdns_param_size(id);
	return 0;
}
static void tisp_mdns_select_now_tables(int wdr) { if (mdns_bulk_loading || ratio || wdr != 1) bad++; sel++; }
static int tisp_s_mdns_ratio(int r) { if (mdns_bulk_loading || sel != 1 || r != 200) bad++; ratio++; return 0; }
#include "x.h"
int main(void)
{
	data_9ab00 = 200;
	mdns_wdr_en = 5;
	if (tisp_mdns_set_par_cfg(buf) || next != 0x357 || sel != 1 || ratio != 1)
		bad++;
	next = 0x180; off = sel = ratio = 0; fail_id = 0x200;
	if (tisp_mdns_set_par_cfg(buf) || next != 0x357 || sel != 1 || ratio != 1)
		bad++;
	if (tisp_mdns_set_par_cfg(0) != -EINVAL)
		bad++;
	return !!bad;
}
C
	${CC:-cc} -w -I"$W" -o "$W/t" "$W/t.c" || return 2
	"$W/t"
}
src=$H/../driver/t31/tx_isp_tuning.c
if [ "$1" = --mutate ]; then
	k=0
	while IFS= read -r e; do
		sed "$e" "$src" > "$W/m.c"
		cmp -s "$src" "$W/m.c" && { echo "$n: mutation did not apply: $e"; exit 1; }
		run "$W/m.c" 2>/dev/null; r=$?
		[ $r = 1 ] || { echo "$n: mutant not caught (rc $r): $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
/^int tisp_mdns_set_par_cfg/,/^}/s/^    mdns_bulk_loading = 1;$//
/^int tisp_mdns_set_par_cfg/,/^}/s/^    mdns_bulk_loading = 0;$//
/^int tisp_mdns_set_par_cfg/,/^}/s/^    return tisp_s_mdns_ratio(data_9ab00);$/    return 0;/
/^int tisp_mdns_set_par_cfg/,/^}/s/^    tisp_mdns_select_now_tables(mdns_wdr_en != 0);$//
/^int tisp_mdns_set_par_cfg/,/^}/s/i < 0x357/i < 0x356/
M
	echo "$n: $k mutants caught"; exit 0
fi
run "$src" || { echo "$n: FAIL"; exit 1; }
b=$(ls "${T31_TUNING_BINS:-/nonexistent}"/*-t31.bin 2>/dev/null | head -1)
if [ -r "${T31_OEM_KO:-}" ] && [ -n "$b" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t31_mdns_bulk_1203.py" "$T31_OEM_KO" "$b" || exit 1
else
	echo "$n: stock run SKIP (T31_OEM_KO / T31_TUNING_BINS / unicorn missing)"
fi
echo "$n: OK"
