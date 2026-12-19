#!/bin/sh
# t40_wdr_main_1542.sh [--mutate]: host guard for tisp_wdr_main_process and the short-frame stores in
# driver/t40/tx_isp_t40_recovered.c (openimp #1542 / #1551) against frozen vendor results
# (t40_wdr_main_1542/expected.txt, tools/gen_t40_wdr_main_1542.py).  --mutate: source mutants must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
SRC="$H/../driver/t40/tx_isp_t40_recovered.c"
extract() {
	awk '/^\/\* OEM tisp_wdr_main_short_ev_update \(b311092b 0x39d14/ {f=1} f {print} f && /^int32_t tisp_wdr_main_process\(void\)$/ {g=1} g && /^}/ {exit}' "$1"
}
extract "$SRC" > "$T/t40_wdr_main.c"
grep -q '^int32_t tisp_wdr_main_process(void)$' "$T/t40_wdr_main.c" || { echo "t40_wdr_main_1542: functions not found"; exit 1; }
$CC -O1 -Wall -Wextra -Werror -I"$T" -o "$T/host" "$H/t40_wdr_main_1542/host.c"
"$T/host" "$H/t40_wdr_main_1542/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$T/t40_wdr_main.c" > "$T/m.c"
	if cmp -s "$T/m.c" "$T/t40_wdr_main.c"; then echo "t40_wdr_main_1542: mutant $name did not apply"; exit 1; fi
	mkdir -p "$T/m"; cp "$T/m.c" "$T/m/t40_wdr_main.c"
	$CC -O1 -w -I"$T/m" -o "$T/mut" "$H/t40_wdr_main_1542/host.c"
	if "$T/mut" "$H/t40_wdr_main_1542/expected.txt" > /dev/null; then echo "t40_wdr_main_1542: mutant $name survived"; exit 1; fi
	n=$((n + 1))
done <<'M'
no_softout|s/    tisp_wdr_softout_reg_refresh(0);/    (void)0;/
frm_flag|s/wdr_frm_num + 1 != 0/wdr_frm_num != 0/
min_pick|s/out = d44 < d50 ? d44 : d50;/out = d44 < d50 ? d50 : d44;/
tg_word|s/tgain_wdr_s\[1\] != 0 || d4e < tgain)/tgain_wdr_s[2] != 0 || d4e < tgain)/
ev_first|s/        if (frm == 0)/        if (frm != 0)/
ev_shift|s/ev_wdr_s\[0\] = lo >> 10 | hi << 22;/ev_wdr_s[0] = lo >> 10 | hi << 21;/
tg_shift|s/tgain_wdr_s\[1\] = hi >> 16;/tgain_wdr_s[1] = hi >> 15;/
M
echo "t40_wdr_main_1542: $n mutants killed"
