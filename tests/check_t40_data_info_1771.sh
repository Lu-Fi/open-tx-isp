#!/bin/sh
# check_t40_data_info_1771.sh [--mutate]   (openimp #539, #1771)
# T40 tisp_data_info_get (statistics block of the tuning node) is readable C: AE / AWB stock-equal, the AF block is
# copied from the statistics buffer (stock copies its own stack, docs/BEYOND_VENDOR.md), a failed allocation
# returns without a copy, and the 5.4 KB lifted stack frame stays out.  Source guard on
# driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_data_info_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the
# source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
n=check_t40_data_info_1771
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t tisp_data_info_get\(uint32_t sensor, uint32_t type, uint32_t dst_addr, uintptr_t len_addr\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "$n: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "$n: $what"; r=1; }
	done <<'LIST'
1@AE length changed@    case 0: len = 1934; break;
1@AWB length changed@    case 1: len = 2700; break;
1@AF length changed@    case 2: len = 5400; break;
1@unknown types must do nothing@    default: return 0;
1@allocation check is gone@    if (!buf)
1@AE statistics call changed@        tisp_g_ae_statis_attr(sensor, buf);
1@AWB statistics call changed@        tisp_g_awb_statis_attr(sensor, buf);
1@AF statistics call changed@        tisp_g_af_statis_attr(sensor, buf);
1@copy must come from the statistics buffer@    memcpy((void *)(uintptr_t)dst_addr, (const void *)buf, len);
1@length word changed@    *(uint32_t *)len_addr = len;
1@buffer is not freed@    ((uintptr_t (*)(uintptr_t))(uintptr_t)private_vfree)(buf);
0@the on-stack frame copy is back@__frame
0@copy from the address of the pointer is back@&buf
LIST
	return $r
}
src < "$f" || exit 1
echo "$n: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "$n: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    case 2: len = 5400; break;$/    case 2: len = 2700; break;/
s/^    default: return 0;$/    default: len = 4; break;/
s/^    if (!buf)$/    if (0)/
s/^    memcpy((void \*)(uintptr_t)dst_addr, (const void \*)buf, len);$/    memcpy((void *)(uintptr_t)dst_addr, (const void *)\&buf, len);/
s/^    \*(uint32_t \*)len_addr = len;$/    *(uint32_t *)len_addr = len - 1;/
s/^    ((uintptr_t (\*)(uintptr_t))(uintptr_t)private_vfree)(buf);$//
MUT
	echo "$n: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_data_info_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "$n: oracle FAIL"; exit 1; }
echo "$n: oracle ok (stock == ours)"
