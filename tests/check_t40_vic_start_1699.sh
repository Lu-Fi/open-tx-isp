#!/bin/sh
# check_t40_vic_start_1699.sh [--mutate]   (openimp #1699, #1700, #539)
# T40 tx_isp_vic_start: the DVP / BT601 / BT656 / BT1120 branches and the common tail are readable C rebuilt from the
# stock tx-isp-t40.ko.  The lifted body read the VIC mux word at address index * 4 + 32 (the stack base of the stock
# local copy was lost): DVP and BT656 start faulted.  MIPI stays in regtrace_t40_vic_start_mipi; its per-link step
# is the stock 0x60 (#1700, was 0x58).
# Source guard on driver/t40/tx_isp_t40_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t40_vic_start.py (Unicorn, stock instructions vs our object: ordered register
# writes, prints, return value, VIC bytes) when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the source guard (a SKIP is an error with T40_ORACLE_STRICT=1).
# #1701: the MIPI start regtrace_t40_vic_start_mipi carries the stock frame-sync step (attribute +0x13c == 1: div_isp
# rate / 8000, / 16000 and 1 to VIC +0x394 / +0x398 / +0x390), the stock tail (0x4444 to +0x1a8), no width for an
# unknown CSI format, no mode words for an unknown frame mode, and the stock prints; oracle --mipi proves it.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_vic_start_1699: $f not readable"; exit 1; }
# src: source text on stdin -> 0 when every stock fact is present
src() {
	body=$(awk '/^#define REGTRACE_VIC_CHANNEL_STRIDE /{print} /^static int t40_vic_dvp_bus_word\(/{p=1} /^int64_t tx_isp_vic_start\(uintptr_t a0, uint32_t a1\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_vic_start_1699: tx_isp_vic_start not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_vic_start_1699: $what"; r=1; }
	done <<'LIST'
1@per-link step of the MIPI helpers is not the stock 0x60 (#1700)@#define REGTRACE_VIC_CHANNEL_STRIDE 0x60U
1@mux words are not copied after tx_isp_vic_index_cal@    memcpy(mux, dev->mux, sizeof(mux));
1@DVP control word is not mux[index] | 0x10@control = mux[index] | 0x10;
1@BT656 control word is not mux[index] | 0x10@writel(mux[index] | 0x10, bank + 0x1c0);
1@DVP mirror write is not tied to the sensor count word and index 0@writel(control, regs + (index == 0 ? 0x101c0 : 0x1c0));
1@result is not the DVP bus-word status@ret = t40_vic_dvp_bus_word(link->mbus_code, bus, &word);
1@function does not end with the stock status@    return ret;
1@unsupported interface does not print line 535@isp_printf(1, "[ %s:%d ] do not support this interface\n", func, 535);
1@BT1120 gpio-mode error is not line 470@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 470);
1@BT656 gpio-mode error is not line 498@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 498);
1@BT601 gpio-mode error is not line 516@isp_printf(0, "[ %s:%d ] not support the gpio mode!\n", func, 516);
1@DVP bus register is not hcomp_en << 31 with the bus word@writel(bus->hcomp_en << 31 | word, bank + 0x10);
1@DVP line register does not double the width for media-bus codes 0x5000..0x51ff@writel((bus->hblanking << 16) + (link->mbus_code - 0x5000 < 0x200 ? link->width << 1 : link->width),
1@DVP 8-bit YUV word is not 0xc0000 + 16 * order@*word = 0xc0000 | (mbus_code - 0x5100) << 4;
1@DVP SONY 10-bit word for gpio mode 1 is not 0x130000@*word = 0x130000;
1@DVP 12-bit word is not 0x50000 / 0x40000 by timing mode@*word = bus->timing_mode == 2 ? 0x50000 : 0x40000;
1@BT601 gpio mode 1 word is not 0x88060820@word = 0x88060820;
2@BT1120 / BT656 bus word is not 0x800c0000@writel(0x800c0000, bank + 0x10);
1@BT656 +0x1d0 is not written in bank 0@writel(0x200, regs + 0x1d0);    /* always bank 0 */
1@linear / wdr print is not tied to the wdr word@    if (bus->wdr_mode == 0)
1@tail 0x4444 condition differs from stock@        (dev->dual_ctrl_mirror == 1 || view->pair[0] == view->pair[1]))
1@tail does not write 0x4444 to +0x1a8@        writel(0x4444, bank + 0x1a8);
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'return -1;')" = 8 ] || { echo "check_t40_vic_start_1699: error tails do not return -1 (8 expected)"; r=1; }
	return $r
}
# srcm: source text on stdin -> 0 when the MIPI start has the stock steps of #1701
srcm() {
	body=$(awk '/^static int regtrace_t40_vic_start_mipi\(uintptr_t vic_dev, uint32_t channel\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_vic_start_1699: regtrace_t40_vic_start_mipi not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_vic_start_1699: MIPI: $what"; r=1; }
	done <<'LIST'
1@frame-sync step is not tied to attribute +0x13c == 1@    if (regtrace_get_u32(attr, 0x13c) == 1) {
1@frame-sync clock is not div_isp of the device at VIC +4@(struct device *)(uintptr_t)regtrace_get_u32(vic_dev, 4), "div_isp"));
1@+0x394 is not the signed rate / 8000@        writel(rate / 8000, base + 0x394);
1@+0x398 is not the signed rate / 16000@        writel(rate / 16000, base + 0x398);
1@+0x390 is not set to 1@        writel(1, base + 0x390);
1@tail 0x4444 condition differs from stock@         regtrace_get_u32(vic_dev, 0x240) == regtrace_get_u32(vic_dev, 0x244)))
1@tail does not write 0x4444 to +0x1a8@        writel(0x4444, base + 0x1a8);
1@linear / wdr print is not tied to attribute +0x94@    if (regtrace_get_u32(attr, 0x94) == 0)
1@unknown CSI format does not give width 0@        bits_per_pixel = 0;
1@mode words are written for an unknown frame mode@    if (frame_mode <= 2) {
1@unknown frame mode does not print stock line 269@isp_printf(2, "[%s %d] [ %s:%d ] Can not support this frame mode!!!\n", func, 269, func, 269);
LIST
	return $r
}
src < "$f" || exit 1
srcm < "$f" || exit 1
echo "check_t40_vic_start_1699: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_vic_start_1699: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_vic_start_1699: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
/^int64_t tx_isp_vic_start(uintptr_t a0, uint32_t a1)$/,/^}/s/^    return ret;$/    return bus->wdr_mode;/
s/^#define REGTRACE_VIC_CHANNEL_STRIDE 0x60U/#define REGTRACE_VIC_CHANNEL_STRIDE 0x58U/
s/control = mux\[index\] | 0x10;/control = mux[0] | 0x10;/
s/func, 498);/func, 470);/
s/func, 516);/func, 470);/
s/writel(0x200, regs + 0x1d0);/writel(0x200, bank + 0x1d0);/
s/bus->hcomp_en << 31 | word, bank + 0x10);/bus->hcomp_en << 30 | word, bank + 0x10);/
s/\*word = 0x130000;/*word = 0x120000;/
s/word = 0x88060820;/word = 0x800c8000;/
s/    if (bus->wdr_mode == 0)/    if (bus->wdr_mode != 0)/
s/(dev->dual_ctrl_mirror == 1 || view->pair\[0\] == view->pair\[1\]))/(dev->dual_ctrl_mirror == 1 \&\& view->pair[0] == view->pair[1]))/
s/ret = t40_vic_dvp_bus_word(link->mbus_code, bus, &word);/t40_vic_dvp_bus_word(link->mbus_code, bus, \&word);/
MUT
	echo "check_t40_vic_start_1699: $k/$k source mutations killed"
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_vic_start_1699: MIPI mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | srcm > /dev/null; then echo "check_t40_vic_start_1699: MIPI mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/    if (regtrace_get_u32(attr, 0x13c) == 1) {/    if (regtrace_get_u32(attr, 0x13c) != 0) {/
s/        writel(rate \/ 16000, base + 0x398);/        writel(rate \/ 16000, base + 0x394);/
s/        writel(1, base + 0x390);/        writel(0, base + 0x390);/
s/        writel(0x4444, base + 0x1a8);/        writel(0x4444, base + 0x1ac);/
s/    if (frame_mode <= 2) {/    if (frame_mode <= 3) {/
s/        bits_per_pixel = 0;/        bits_per_pixel = 10;/
MUT
	echo "check_t40_vic_start_1699: $k/$k MIPI source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_vic_start_1699: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_vic_start.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches "*) ;; *) echo "$out"; echo "check_t40_vic_start_1699: oracle FAIL"; exit 1;; esac
echo "check_t40_vic_start_1699: oracle ok (bus types 0,2..7, links 0..2: stock == ours)"
out=$(python3 "$H/../tools/ko_emu/oracle_t40_vic_start.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --mipi --n "${N:-600}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches "*) ;; *) echo "$out"; echo "check_t40_vic_start_1699: MIPI oracle FAIL"; exit 1;; esac
echo "check_t40_vic_start_1699: MIPI oracle ok (bus type 1, links 0..2: stock == ours, #1701)"
