#!/bin/sh
# check_t30_fw_api_2068.sh [--mutate]   (openimp #2068, T30 firmware API handlers)
# Vendor oracle (tests/t30_fw_api_2068.spec) for test_pattern, register_value, histogram_lum and awb_range_low; the old forms
# of all four are compiled mutants (t30_mutobj.sh) that must fail.  Source guard first, oracle with T30_OEM_KO + T30_CORE_O.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_fw_api_2068
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
for p in '	if ((uint32_t)value >= 4) {' 'int32_t register_value(void *api, int32_t value, char direction, uint32_t *result_out)' \
	'	if (fw->irq_locked == 0)	/* OEM 0x21434' '			rg_lo = (rg_lo + interp) & 0xffff;'; do
	grep -qF -- "$p" "$F30" || { echo "$N: missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
t30_have_oracle || { echo "$N: SKIP (T30_OEM_KO / T30_CORE_O / unicorn missing; source ok)"; exit 0; }
out=$(t30_orc "$T30_CORE_O" t30_fw_api_2068 1000)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle: $out"; exit 1; }
echo "$N: oracle ok ($out)"
[ $mut = 1 ] || exit 0
t30_kill ctxtest 's/^\tif ((uint32_t)value >= 4) {/\tif (ctx >= 4) {/' t30_fw_api_2068
t30_kill char8 's/^\tstruct t20_isp_ctx \*isp = api;$/&\n\tvalue = (char)value;/' t30_fw_api_2068
t30_kill irqon 's/^\tif (fw->irq_locked == 0)\t\/\* OEM 0x21434.*/\tif (1)/' t30_fw_api_2068
t30_kill rglo 's/^\t\t\trg_lo = (rg_lo + interp) & 0xffff;$//' t30_fw_api_2068
t30_kill bg32 's/^\t\t\tresult = (bg_lo - (uintptr_t)interp) & 0xffff;.*/\t\t\tresult = bg_lo - (uintptr_t)interp;/' t30_fw_api_2068
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
