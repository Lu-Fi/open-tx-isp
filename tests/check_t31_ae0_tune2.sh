#!/bin/sh
# check_t31_ae0_tune2.sh [--mutate]   (openimp #2019, #2017, #2016, #2044)
# T31 AE solver (driver/t31/tx_isp_tuning.c ae0_tune2) against the whole stock ae0_tune2 of tx-isp-t31.ko in Unicorn:
# tools/ko_emu/oracle_t31_ae0_tune2.py, sets AE0_SETS.  It is the vendor proof of ae0tune2.basepatch, which the self
# oracles ae0tune / aesp1126 / flk1161 apply to their old trees.  --mutate: every source mutation must be detected.
# Needs T31_OEM_KO, T31_CC (else T33_CC / T40_CC), python3 unicorn + pyelftools; SKIP without (error with
# T40_ORACLE_STRICT=1).
AE0_SETS="scene split pin"
n=check_t31_ae0_tune2; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$H/..; CC=${T31_CC:-${T33_CC:-${T40_CC:-}}}
if [ ! -s "${T31_OEM_KO:-}" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: SKIP (T31_OEM_KO / T31_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=${AE0_KEEP:-$(mktemp -d)}; [ -n "${AE0_KEEP:-}" ] || trap 'rm -rf "$W"' EXIT
mkdir -p "$W/driver/t31/linux" && cp -r "$R/driver/include" "$R/driver/common" "$W/driver/" && cp "$R"/driver/t31/*.h "$W/driver/t31/" &&
	mkdir -p "$W/driver/t31/include" && cp "$R"/driver/t31/include/*.h "$W/driver/t31/include/" 2>/dev/null
printf '%s\n' '#include <stdint.h>' 'typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;' \
	'typedef int32_t s32; typedef int64_t s64;' > "$W/driver/t31/linux/types.h"
printf '%s\n' 'static inline u64 div64_u64(u64 a, u64 b) { return a / b; }' > "$W/driver/t31/linux/math64.h"
# obj SOURCE OUT: the self-oracle wrapper ae0tune.c around ae0_tune2 of SOURCE
obj() {
	python3 "$H/t31_binoracle/extract.py" "$1" "$W/driver/t31/t31_extract.h" tisp_ae_target_ex '^^/\*\sae0_tune2\s^ae0_tune2' &&
		"$H/t33_binoracle/build_emu.sh" "$CC" "$H/t31_binoracle/ae0tune.c" "$2" "$W/driver/t31"
}
run() { python3 "$R/tools/ko_emu/oracle_t31_ae0_tune2.py" "$T31_OEM_KO" "$@"; }
obj "$R/driver/t31/tx_isp_tuning.c" "$W/o.o" || { echo "$n: FAIL build"; exit 1; }
for s in $AE0_SETS; do run "$W/o.o" --set "$s" --n "${N:-2000}" || { echo "$n: FAIL"; exit 1; }; done
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		python3 - "$m" "$R/driver/t31/tx_isp_tuning.c" "$W/m.c" <<'PY' || { echo "$n: mutation does not apply exactly once: $m"; exit 1; }
import re, sys
fn, a, b = sys.argv[1].split('|', 2); t = open(sys.argv[2]).read()
i = list(re.finditer(r' %s\((const struct ae0_tune \*t|struct ae0_tune \*t|uint32_t wmean, uint32_t q, uint32_t fifo_target,\n)' % fn, t))[-1].start()     # the definition, not a forward declaration
j = t.index('\n}\n', i); f = t[i:j]
if f.count(a) != 1: sys.exit(1)
open(sys.argv[3], 'w').write(t[:i] + f.replace(a, b) + t[j:])
PY
		obj "$W/m.c" "$W/m.o" 2>/dev/null || { echo "$n: mutation does not build: $m"; exit 1; }
		dead=0
		for s in $AE0_SETS; do run "$W/m.o" --set "$s" --n "${MUT_N:-1000}" --quiet > "$W/mout" 2>&1 || { grep -q ' [1-9][0-9]* mismatches' "$W/mout" && dead=1; }; [ $dead = 0 ] || break; done
		[ $dead = 1 ] || { echo "$n: mutation survived: $m"; exit 1; }
		k=$((k + 1))
	done <<'MUT'
ae0_tune2_gains_ref_it|if (t->it < ref_it)|if (t->it > ref_it)
ae0_tune2_gains_ref_it|ref_it < t->max_it ? ref_it : t->max_it|ref_it
ae0_tune2_gains_ref_it|t->dg) >= t->new_ev)|t->dg) >= t->ev)
ae0_tune2_gains_ref_it|need < t->max_dg ? need : t->max_dg|need
ae0_tune2_init|t->it = ae_exp_th.data[4];|t->it = 1;
ae0_tune2_init|t->ag = ae_exp_th.data[5];|t->ag = t->one;
ae0_tune2_init|t->dg = ae_exp_th.data[7];|t->dg = t->one;
ae0_tune2_init|t->max_dg = ae_exp_th.data[3];|t->max_dg = ae_exp_th.data[2];
ae0_tune2_split_deflicker|            entry_q = _deflick_lut.data[idx] << qm;|            entry_q = fix_point_div_32(prec, _deflick_lut.data[idx] << qm, cur_it_q ? cur_it_q : 1);
ae0_tune2_scene|if (scene[2] >= ae_hist_bright_sum)|if (scene[2] > ae_hist_bright_sum)
ae0_tune2_scene|if (scene[4] >= ae_hist_dark_sum)|if (scene[4] > ae_hist_dark_sum)
ae0_tune2_scene|if (fix_point_mult2_32(prec, roui_q, th[3]) < roi_q)|if (fix_point_mult2_32(prec, roui_q, th[3]) >= roi_q)
ae0_tune2_scene|roi >= 0x29)|roi > 0x29)
ae0_tune2_scene|roui >= 0x29;|roui > 0x29;
ae0_tune2|    if (t.converging == 0 && t.stable != 1)|    if (t.converging == 0)
ae0_tune2|    t.cnt = s4_2_flag ? |    t.cnt = !s4_2_flag ? 
MUT
	echo "$n: $k mutations detected"
fi
echo "$n: OK"
