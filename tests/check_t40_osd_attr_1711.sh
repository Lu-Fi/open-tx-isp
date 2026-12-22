#!/bin/sh
# check_t40_osd_attr_1711.sh [--mutate]   (openimp #1711, #539)
# T40 OSD / mask / draw attribute wrappers of s_ctrl / g_ctrl (tx_isp_{mask,osd,draw}_s_attr, tx_isp_{osd,single_osd,
# draw}_g_attr) are readable C rebuilt from the stock tx-isp-t40.ko.  The three lifted getters returned 0 when the
# tisp getter failed (stock returns its error).
# Source guard (stock facts), --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_osd_attr.py (Unicorn, stock instructions vs our object) when T40_OEM_KO and
# T40_RECOVERED_NOINL_O are set (a SKIP is an error with T40_ORACLE_STRICT=1).
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_osd_attr_1711: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t tx_isp_(mask_s|osd_s|draw_s|osd_g|single_osd_g|draw_g)_attr_isra_[0-9]+\(.*\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_osd_attr_1711: wrappers not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_osd_attr_1711: $what"; r=1; }
	done <<'LIST'
6@a getter does not return the tisp getter's error (early) and the copy result (end)@    return ret;
2@osd / draw setter does not return the bytes not copied@        return left;
1@mask counter is not core +668, step 1@    t40_osd_count(a1, a0, 668, 1);
1@osd counter is not core +656, step 1@    t40_osd_count(a1, a0, 656, 1);
1@draw counter is not core +680, step 2@    t40_osd_count(a1, a0, 680, 2);
1@mask attribute is not 288 bytes@    uint8_t attr[288];
2@osd attribute is not 408 bytes@    uint8_t attr[408];
2@draw attribute is not 896 bytes@    uint8_t attr[896];
1@single-osd attribute is not 44 bytes@    uint8_t attr[44];
5@a buffer is not cleared first (stock: all but the mask setter)@    memset(attr, 0, sizeof(attr));
1@osd getter failure is not line 706@        isp_printf(1, t40_pf_33, t40_pf_36, 706);
1@single-osd getter failure is not line 667@        isp_printf(1, t40_pf_33, t40_pf_37, 667);
1@draw getter failure is not line 744@        isp_printf(1, t40_pf_33, t40_pf_38, 744);
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_osd_attr_1711: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_osd_attr_1711: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_osd_attr_1711: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
/^int32_t tx_isp_single_osd_g_attr_isra_37(/,/^}/s/        return ret;/        return 0;/
/^int32_t tx_isp_osd_s_attr_isra_10(/,/^}/s/        return left;/        return 0;/
s/    t40_osd_count(a1, a0, 680, 2);/    t40_osd_count(a1, a0, 680, 1);/
s/    t40_osd_count(a1, a0, 668, 1);/    t40_osd_count(a1, a0, 656, 1);/
/^int32_t tx_isp_draw_g_attr_isra_38(/,/^}/s/    memset(attr, 0, sizeof(attr));/    memset(attr, 0, 1);/
s/isp_printf(1, t40_pf_33, t40_pf_36, 706);/isp_printf(1, t40_pf_33, t40_pf_36, 712);/
MUT
	echo "check_t40_osd_attr_1711: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_osd_attr_1711: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_osd_attr.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches; vendor insns run 315/315;"*) ;; *) echo "$out"; echo "check_t40_osd_attr_1711: oracle FAIL"; exit 1;; esac
echo "check_t40_osd_attr_1711: oracle ok (stock == ours, every stock instruction of the six wrappers executed)"
