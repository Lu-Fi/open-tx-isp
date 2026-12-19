#!/bin/sh
# check_t41_hldc_1370.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1370)
# The T41 HLDC block runs like the vendor (tx-isp-t41.ko 4bf4e6fb tisp_hldc_init 0x6eb5c, _write_reg 0x6ea3c):
# 1. source: init stores the state in hldc_info, points it at tparamsP + 0x17bc8, writes the record, TOP 0x360 =
#    0x20220721 and the PM hooks of tpm_cb entry 22; write_reg packs SIGNED 16-bit fields; the day/night worker
#    rewrites the record (step 21); get/set refuse a missing state; tisp_resume_all (0x2f784) writes back every
#    saved {address, value} pair (the lift skipped pair 0 and read one past the list).  --mutate: each broken variant must fail.
# 2. write_reg / param_array_get / _set / tisp_resume_all binary oracles vs the vendor module when T41_OEM_KO and the built
#    tx_isp_t41_recovered.o (T41_RECOVERED_O) exist, else SKIP.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(fn "$1" 'int32_t tisp_hldc_init(uint32_t channel, uintptr_t par_info)')
	echo "$b" | grep -q 'hldc_info\[channel\] = (uint32_t)(uintptr_t)st;' && echo "$b" | grep -q 'params + T41_HLDC_RECORD_OFF' &&
		echo "$b" | grep -q 'tisp_hldc_write_reg(channel);' && echo "$b" | grep -q 'system_reg_write(0x360, 0x20220721);' &&
		echo "$b" | grep -q 'tpm\[T41_HLDC_PM_SLOT + 2\] = (uint32_t)(uintptr_t)tisp_hldc_pm_resume;' ||
		{ echo "check_t41_hldc_1370: hldc init not vendor-equal"; return 1; }
	grep -q '^#define T41_HLDC_RECORD_OFF	0x17bc8U' "$1" || { echo "check_t41_hldc_1370: record offset"; return 1; }
	fn "$1" 'int32_t tisp_hldc_write_reg(uint32_t channel)' | grep -q 'const int16_t \*r;' ||
		{ echo "check_t41_hldc_1370: write_reg fields not signed"; return 1; }
	fn "$1" 'int32_t tisp_hldc_pm_get_regsize(uint32_t unused, uint32_t *regsize)' | grep -q '\*regsize += 17;' ||
		{ echo "check_t41_hldc_1370: pm regsize"; return 1; }
	fn "$1" 'int32_t tisp_hldc_param_array_get(uint32_t channel, void *out_buf, uint32_t *size_buf)' | grep -q 'if (!st || !st->record)' ||
		{ echo "check_t41_hldc_1370: get without state check"; return 1; }
	fn "$1" 'static void t41_dn_bank_workfn(struct work_struct *work)' | grep -q 'T41_DN_STEP(21, tisp_hldc_dn_params_refresh(0));' ||
		{ echo "check_t41_hldc_1370: day/night worker skips hldc"; return 1; }
	fn "$1" 'int32_t tisp_resume_all(uint32_t channel)' | grep -q 'system_reg_write(list\[i \* 2\], list\[i \* 2 + 1\]);' ||
		{ echo "check_t41_hldc_1370: resume_all does not write back every saved pair"; return 1; }
	grep -q 'hldc-init safe disabled' "$1" && { echo "check_t41_hldc_1370: safe-disabled stub back"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/    system_reg_write(0x360, 0x20220721);//' \
		's/    const int16_t \*r;/    const uint16_t *r;/' \
		's/^	T41_DN_STEP(21, tisp_hldc_dn_params_refresh(0));//' \
		's/    hldc_info\[channel\] = (uint32_t)(uintptr_t)st;/    (void)st;/' \
		's/    \*regsize += 17;/    *regsize += 16;/' \
		's/		system_reg_write(list\[i \* 2\], list\[i \* 2 + 1\]);/		system_reg_write(list[i * 2 + 2], list[i * 2 + 3]);/'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		cmp -s "$f" "$tmp/tx_isp_t41_recovered.c" && { echo "check_t41_hldc_1370: mutation did not apply: $m"; rm -rf "$tmp"; exit 1; }
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_hldc_1370: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
o=${T41_RECOVERED_O:-$d/tx_isp_t41_recovered.o}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	for sp in tisp_hldc_write_reg tisp_hldc_param_array tisp_resume_all; do
		python3 "$(dirname "$0")/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$(dirname "$0")/t41/oracle_specs_1370/$sp.spec" --n 1000 | tail -1 | grep -q ', 0 mismatches' || { echo "check_t41_hldc_1370: oracle mismatch $sp"; exit 1; }
	done
	echo "check_t41_hldc_1370: ok (source + mutations + oracles)"
else
	echo "check_t41_hldc_1370: ok (source; oracle SKIP: set T41_OEM_KO and build driver/t41)"
fi
