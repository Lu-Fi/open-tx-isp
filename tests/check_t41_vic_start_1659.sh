#!/bin/sh
# check_t41_vic_start_1659.sh [--mutate]   (openimp #1659, #539)
# T41 tx_isp_vic_start: the DVP / BT601 / BT656 / BT1120 branches are readable C rebuilt from the stock tx-isp-t41.ko
# (0x151c).  The lifted body returned the sensor attribute word +148 instead of 0 / -1, returned 0 on its error tails
# and printed line 609 for every "gpio mode" error (stock 609 / 632 / 650).  MIPI stays in regtrace_t41_vic_start_mipi.
# Source guard on driver/t41/tx_isp_t41_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t41_vic_start.py (Unicorn, stock instructions vs our object: ordered register
# writes, prints, return value) when T41_OEM_KO and T41_RECOVERED_O are set, else only the source guard.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_vic_start_1659: $f not readable"; exit 1; }
# src: source text on stdin -> 0 when every stock fact is present
src() {
	body=$(awk '/^static int t41_vic_dvp_bus_word\(/{p=1} /^int64_t tx_isp_vic_start\(uintptr_t a0, uint32_t a1\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t41_vic_start_1659: tx_isp_vic_start not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t41_vic_start_1659: $what"; r=1; }
	done <<'LIST'
1@result is not the DVP bus-word status (stock s2)@ret = t41_vic_dvp_bus_word(link->mbus_code, bus, &word);
1@function does not end with the stock status (move v0,s2)@    return ret;
1@unsupported interface does not print line 671@isp_printf(1, "[ %s:%d ] do not support this interface\n", func, 671);
1@BT1120 gpio-mode error is not line 609@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 609);
1@BT656 gpio-mode error is not line 632@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 632);
1@BT601 gpio-mode error is not line 650@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 650);
1@DVP control bit is not 0x10@control |= 0x10;
1@DVP bus register is not hcomp_en << 31 with the bus word@t41_vic_reg_w(dev, 0x10, bus->hcomp_en << 31 | word);
2@DVP line register is not (hblanking << 16) + width, written twice@t41_vic_reg_w(dev, 0x18, (bus->hblanking << 16) + link->width);
1@DVP SONY 10-bit word for gpio mode 1 is not 0x130000@*word = 0x130000;
1@DVP 12-bit word is not 0x50000 / 0x40000 by timing mode@*word = dvp->timing_mode == 2 ? 0x50000 : 0x40000;
1@BT601 gpio mode 1 word is not 0x88060820@word = 0x88060820;
2@BT1120 / BT656 bus word is not 0x800c0000@t41_vic_reg_w(dev, 0x10, 0x800c0000);
1@linear-mode print is not tied to expo_fs == 0@if (attr->expo_fs == 0)
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'return -1;')" = 8 ] || { echo "check_t41_vic_start_1659: error tails do not return -1 (8 expected)"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t41_vic_start_1659: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_vic_start_1659: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t41_vic_start_1659: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
/^int64_t tx_isp_vic_start(uintptr_t a0, uint32_t a1)$/,/^}/s/^    return ret;$/    return attr->expo_fs;/
s/func, 632);/func, 609);/
s/func, 650);/func, 609);/
s/control |= 0x10;/control |= 0x1;/
s/bus->hcomp_en << 31 | word);/bus->hcomp_en << 30 | word);/
s/\*word = 0x130000;/*word = 0x120000;/
s/word = 0x88060820;/word = 0x800c8000;/
s/if (attr->expo_fs == 0)/if (attr->expo_fs != 0)/
s/ret = t41_vic_dvp_bus_word(link->mbus_code, bus, &word);/t41_vic_dvp_bus_word(link->mbus_code, bus, \&word);/
MUT
	echo "check_t41_vic_start_1659: $k/$k source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_vic_start_1659: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_vic_start.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-600}" --types 2,3,4,5,0,6,7 2>&1 | tail -1)
case "$out" in *" 0 mismatches "*) ;; *) echo "$out"; echo "check_t41_vic_start_1659: oracle FAIL"; exit 1;; esac
echo "check_t41_vic_start_1659: oracle ok (bus types 0,2..7: stock == ours)"
