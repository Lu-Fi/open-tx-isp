#!/bin/sh
# check_t40_core_init_1222.sh [--mutate]   (openimp #539, #1737; bus words: cross-SoC check of #1727)
# T40 ispcore_core_ops_init is readable C rebuilt from the stock tx-isp-t40.ko.  Fixed on the way (#1737): three signed
# compares, the CP0 status word in the "cpu0_status" line.  The two bus words for sensors of 3000 columns and more
# (io base + 0x1301206c = 0, + 0x13012020 = 0x8840400f) are written as in stock.
# Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_core_init_1222.py --strict-print when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else
# only the source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_core_init_1222: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int64_t ispcore_core_ops_init\(uintptr_t a0, uintptr_t a1\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_core_init_1222: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_core_init_1222: $what"; r=1; }
	done <<'LIST'
1@init does not require input state 2@        if (state[input] != 2) {
1@bus words are not tied to 3000 columns@            if (*(uint32_t *)(in + 316) >= 3000) {
1@cpu0_status line does not print the CP0 status word (#1737)@                isp_printf(1, t40_1146_197, read_c0_status());
1@bus word io + 0x1301206c is not cleared (#1727 cross-SoC)@                *(volatile uint32_t *)(mips_io_port_base + 0x1301206c) = 0;
1@bus word io + 0x13012020 is not 0x8840400f (#1727 cross-SoC)@                *(volatile uint32_t *)(mips_io_port_base + 0x13012020) = 0x8840400f;
1@mbus error is not a signed test (#1737)@        if (blk.bayer < 0)
1@WDR field is not 1 sensor / 2 opened / 0@        blk.wdr = *(uint32_t *)(dev + 732 + 4 * input) ? 1 : (dev[1564 + input] ? 2 : 0);
1@tisp init result is not tested on the low word@            if ((uint32_t)(sensor_id ? tisp_sec_init((uintptr_t)&blk, path) : tisp_main_init((uintptr_t)&blk, path))) {
1@firmware threads are not isp_fw_process / isp_fw_process1@            thread[input] = (uint32_t)(uintptr_t)private_kthread_run(input ? isp_fw_process1 : isp_fw_process, NULL, input ? LC173 : LC171);
1@init does not end in state 3@        state[input] = 3;
1@pre-dequeue time is not a signed test (#1737)@    if (isp_ch0_pre_dequeue_time > 0) {
1@tuning is not disabled on three signed states below 3 (#1737)@    if ((int32_t)state[0] < 3 && (int32_t)state[1] < 3 && (int32_t)state[2] < 3)
2@core register 0x1700c is not written on both ways out@    system_reg_write(0x1700c, 1);
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_core_init_1222: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_core_init_1222: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_core_init_1222: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/            if (\*(uint32_t \*)(in + 316) >= 3000) {/            if (*(uint32_t *)(in + 316) >= 3001) {/
s/(mips_io_port_base + 0x13012020) = 0x8840400f;/(mips_io_port_base + 0x13012028) = 0x8840400f;/
s/(mips_io_port_base + 0x1301206c) = 0;/(mips_io_port_base + 0x1301206c) = 1;/
s/isp_printf(1, t40_1146_197, read_c0_status());/isp_printf(1, t40_1146_197, in);/
s/^        if (blk.bayer < 0)/        if (blk.bayer <= 0)/
s/^    if (isp_ch0_pre_dequeue_time > 0) {/    if (isp_ch0_pre_dequeue_time != 0) {/
s/(int32_t)state\[1\] < 3/(uint32_t)state[1] < 3/
s/^        state\[input\] = 3;/        state[input] = 4;/
MUT
	echo "check_t40_core_init_1222: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_core_init_1222: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_core_init_1222.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --strict-print --n "${N:-600}" 2>&1)
case "$out" in *" 0 mismatches; bus words written in "*"vendor insns run 635/635") ;; *) echo "$out" | tail -5; echo "check_t40_core_init_1222: oracle FAIL"; exit 1;; esac
echo "check_t40_core_init_1222: oracle ok (stock == ours)"
