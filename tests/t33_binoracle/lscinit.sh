#!/bin/sh
# T33 binary oracle block "lscinit" (openimp #539): tests/t33_binoracle/lscinit.c (driver/t32/tx_isp_t33_lsc.h
# t33_lsc_init with t33_lsc_ct / t33_lsc_strength / t33_lsc_distance / t33_lsc_para / t33_lsc_store) vs the vendor
# tisp_lsc_init and all its callees in Unicorn (tools/ko_emu/diff_t33_lscinit.py), then one-token mutations of
# the header that must be detected (lines: header @ from @ to).
# Needs T33_OEM_KO, T33_CC (else T40_CC) and python3 unicorn + pyelftools, else SKIP (run.sh checks).
H=$(cd "$(dirname "$0")" && pwd)
KO=${T33_OEM_KO:-}; CC=${T33_CC:-${T40_CC:-}}
PY="python3 $H/../../tools/ko_emu/diff_t33_lscinit.py"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
"$H/build_emu.sh" "$CC" "$H/lscinit.c" "$W/ok.o" || { echo "t33_binoracle lscinit: FAIL build"; exit 1; }
$PY "$KO" "$W/ok.o" --n "${N:-300}" > "$W/out" || { tail -30 "$W/out"; echo "t33_binoracle lscinit: FAIL"; exit 1; }
tail -1 "$W/out"
[ -z "$NOMUT" ] || exit 0
NM=0; NF=0
while IFS='@' read -r f a b; do
	[ -n "$f" ] || continue
	rm -rf "$W/d"; mkdir -p "$W/d"; cp "$H"/../../driver/t32/*.h "$W/d/"
	python3 - "$W/d/$f" "$a" "$b" <<'PY' || { echo "t33_binoracle lscinit: mutation text not found: $a"; exit 1; }
import sys
p, a, b = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, 'w').write(t.replace(a, b, 1))
PY
	"$H/build_emu.sh" "$CC" "$H/lscinit.c" "$W/m.o" "$W/d" 2>/dev/null || { echo "t33_binoracle lscinit: mutation does not build: $a"; exit 1; }
	if $PY "$KO" "$W/m.o" --n "${MUT_N:-40}" > /dev/null; then
		echo "t33_binoracle lscinit: mutation NOT detected: $a => $b"; NF=$((NF + 1))
	else NM=$((NM + 1)); fi
done <<'M'
tx_isp_t33_lsc.h@g[j] += (g[j] >> 7) & 1;@g[j] += (g[j] >> 6) & 1;
tx_isp_t33_lsc.h@m->pl[k][i] = (u16)((((y - x) * f) >> 12) + x);@m->pl[k][i] = (u16)((((y - x) * f) >> 11) + x);
tx_isp_t33_lsc.h@hi = m->ct[t + 1] - t32_tp_le16(hyst + 2 * t + 2);@hi = m->ct[t + 1] - t32_tp_le16(hyst + 2 * t);
tx_isp_t33_lsc.h@p[4] = (u8)((g[i] >> 8 & 0xf) | d[i + 1] << 4);@p[4] = (u8)((g[i] >> 8 & 0xf) | d[i] << 4);
tx_isp_t33_lsc.h@while ((off & 7) && off < T33_LSC_LUT_BYTES)@while ((off & 3) && off < T33_LSC_LUT_BYTES)
tx_isp_t33_lsc.h@{ T33_LSC_B_RNG0_LO, T33_LSC_SEC_RNG0_LO, 1 }@{ T33_LSC_B_RNG0_LO, T33_LSC_SEC_RNG1_LO, 1 }
tx_isp_t33_lsc.h@return (int)lo + 1 < (int)hi ? 0x400 / (hi - lo) : 0x3ff;@return (int)lo < (int)hi ? 0x400 / (hi - lo) : 0x3ff;
tx_isp_t33_lsc.h@(v[T33_LSC_R_VEC1] & 0xffff) | v[T33_LSC_R_VEC0] << 16);@(v[T33_LSC_R_VEC1] & 0xffff) | v[T33_LSC_R_VEC0] << 15);
tx_isp_t33_lsc.h@own[T33_LSC_SEC_CELL_W] = T33_LSC_CELL_FALLBACK;@(void)0;
tx_isp_t33_lsc.h@else if (mode == T33_LSC_MODE_CT_FIXED)@else if (mode == 3)
M
echo "t33_binoracle lscinit: mutations $NM detected, $NF not detected"
[ $((NM + NF)) -gt 0 ] || { echo "t33_binoracle lscinit: FAIL 0 mutations ran (a block with no mutation proves nothing; check MUTATIONS quoting, openimp #99)"; exit 1; }
[ $NF = 0 ] || exit 1
echo "t33_binoracle lscinit: PASS"
