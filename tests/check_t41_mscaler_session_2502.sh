#!/bin/sh
# check_t41_mscaler_session_2502.sh [--mutate]   (openimp #2502)
# A sensor session starts without masks, ISP OSD and draw units: stock tisp_init clears the whole mscaler record
# (tx-isp-t41.ko 0x2060c-0x20610: memset(mscaler, 0, 2656); masks +0x730, dirty word +0xa58). Ours keeps the three sets
# outside mscaler, so tisp_init must reset them too, else the picture of the next process shows them.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
run() {
	awk '/^int64_t tisp_init\(uint32_t channel, uintptr_t config, uintptr_t param_path\)$/{p=1} p{print} p&&/^}/{exit}' \
		"$1/tx_isp_t41_recovered.c" | awk '/par, 0, 160/{exit} {print}' > "$T/fn.c"
	grep -q 'memset((void \*)&mscaler, 0, sizeof(mscaler_storage));' "$T/fn.c" || { echo "tisp_init: mscaler memset not found"; return 1; }
	for c in 't41_msca_mask_session(&t41_msca_mask);' 't41_osd_session(&t41_osd);' 't41_draw_session(&t41_draw);'; do
		grep -qF "    $c" "$T/fn.c" || { echo "tisp_init: $c missing (stock 0x20610 clears this set)"; return 1; }
	done
	${CC:-cc} -Wall -Wno-parentheses -I"$1" -o "$T/h" "$H/t41_mscaler_session_2502_host.c" 2>"$T/err" || { head -5 "$T/err"; return 1; }
	"$T/h"
}
run "$D" || { echo "check_t41_mscaler_session_2502: FAIL"; exit 1; }
[ $mut = 1 ] || exit 0
k=0
while IFS='|' read -r f e; do
	rm -rf "$T/m"; mkdir "$T/m"
	cp "$D/tx_isp_t41_recovered.c" "$D/tx_isp_t41_msca_ctl.h" "$D/tx_isp_t41_osd.h" "$D/tx_isp_t41_isp_extra.h" "$T/m/"
	sed "$e" "$D/$f" > "$T/m/$f"
	cmp -s "$D/$f" "$T/m/$f" && { echo "check_t41_mscaler_session_2502: mutant did not apply: $e"; exit 1; }
	run "$T/m" > "$T/out" 2>&1 && { echo "check_t41_mscaler_session_2502: mutant survived: $e"; exit 1; }
	grep -q 'FAIL\|missing' "$T/out" || { echo "check_t41_mscaler_session_2502: mutant broke the build: $e"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'M'
tx_isp_t41_recovered.c|/^    t41_msca_mask_session(&t41_msca_mask);$/d
tx_isp_t41_recovered.c|/^    t41_osd_session(&t41_osd);$/d
tx_isp_t41_recovered.c|/^    t41_draw_session(&t41_draw);$/d
tx_isp_t41_msca_ctl.h|s/^	t41_msca_mask_mark_enabled(s, (1U << T41_MSCA_OUTPUTS) - 1U);$//
tx_isp_t41_msca_ctl.h|s/^		s->block\[i\] = none;$/		;/
tx_isp_t41_msca_ctl.h|s/^	s->global_en = 0;$//
tx_isp_t41_osd.h|/^static inline void t41_osd_session/,/^}/s/^	t41_osd_mark_enabled(s);$//
tx_isp_t41_osd.h|s/^		s->block\[i\] = none;$/		;/
tx_isp_t41_osd.h|s/^	s->type = s->order = s->alpha_dis = 0;$//
tx_isp_t41_isp_extra.h|s/^			s->dirty |= 1U << n;$/			;/
tx_isp_t41_isp_extra.h|s/^		s->unit\[n\] = none;$/		;/
M
echo "check_t41_mscaler_session_2502: $k/$k mutants killed"
