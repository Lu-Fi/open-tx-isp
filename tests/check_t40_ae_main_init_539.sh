#!/bin/sh
# check_t40_ae_main_init_539.sh [--mutate]   (openimp #539)
# T40 tisp_ae_main_init is readable C, equal to the stock tx-isp-t40.ko 0x23bc4 except for the listed differences on
# purpose (#749 auto flags, open AE pass on event 1, by-reference sensor blocks, no start-frame bytes in ae_cache).
# Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_ae_main_init_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the
# source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_ae_main_init_539: $f not readable"; exit 1; }
src() {
	body=$(awk '/^#define T40_AE_INTER_BYTES /{print} /^static void t40_ae_ctrls_auto\(uint32_t \*c\)$/{p=1}
		/^int64_t tisp_ae_main_init\(uint32_t width, uint32_t height\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_ae_main_init_539: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_ae_main_init_539: $what"; r=1; }
	done <<'LIST'
1@AE state buffer is not 17772 bytes@#define T40_AE_INTER_BYTES   17772U
1@manual flag list changed (#749)@    static const uint8_t flag[] = { 0, 13, 14, 15, 36, 24, 16, 17, 26, 37 };
1@main ctrl flags are not cleared (#749)@    t40_ae_ctrls_auto(tisp_ae_main_ctrls_storage);
1@sec ctrl flags are not cleared (#749)@    t40_ae_ctrls_auto(tisp_ae_sec_ctrls_storage);
1@outer block: first word is not cleared@    memset((void *)(uintptr_t)stMainAeOuter, 0, 4);
1@AE state is not seeded from stMainAeInterOri@    memcpy((void *)(uintptr_t)stMainAeInter, stMainAeInterOri, T40_AE_INTER_BYTES);
1@frame width is not stored@    frame_size[0] = width;
1@frame height is not stored@    frame_size[1] = height;
1@deflicker parameters changed@    para[3] = 5;
1@deflicker parameters changed@    para[2] = 14;
1@context is not refreshed from bank 0 + 128@    tisp_ae_params_refresh((uintptr_t)ctx, 0, (uint32_t)tparamsN[0] + 128);
1@histogram interrupt is not slot 5@    system_irq_func_set(5, (int32_t)(uintptr_t)&tisp_ae_main_interrupt_hist);
1@statistics interrupt is not slot 4@    system_irq_func_set(4, (int32_t)(uintptr_t)&tisp_ae_main_interrupt_static);
1@event 1 is not the open AE pass@    tisp_event_set_cb(0, 1, (int32_t)(uintptr_t)&t40_ae_main_process_open);
1@histogram lock is not initialised@    private_spin_lock_init(&main_slock_hist);
0@AECHK bring-up prints are back@AECHK
LIST
	# stock order of the setup calls
	[ "$(printf '%s\n' "$body" | grep -oE '^    (tisp_ae_params_transmit|tisp_ae_params_refresh|tisp_ae_sensor_inform|tisp_deflicker_expt|tisp_ae_init_par_calc|tisp_ae_par_calc|tisp_ae_set_hardware_param|system_irq_func_set|tisp_event_set_cb)\(' | tr -d ' (\n')" = \
		"tisp_ae_params_transmittisp_ae_params_refreshtisp_ae_sensor_informtisp_deflicker_expttisp_ae_init_par_calctisp_ae_par_calctisp_ae_set_hardware_paramsystem_irq_func_setsystem_irq_func_settisp_event_set_cb" ] ||
		{ echo "check_t40_ae_main_init_539: setup calls are not in the stock order"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t40_ae_main_init_539: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_ae_main_init_539: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_ae_main_init_539: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^#define T40_AE_INTER_BYTES   17772U/#define T40_AE_INTER_BYTES   17768U/
s/^    frame_size\[0\] = width;/    frame_size[0] = height;/
s/^    para\[3\] = 5;/    para[3] = 6;/
s/(uint32_t)tparamsN\[0\] + 128);/(uint32_t)tparamsN[0] + 124);/
s/^    system_irq_func_set(5, (int32_t)(uintptr_t)&tisp_ae_main_interrupt_hist);/    system_irq_func_set(6, (int32_t)(uintptr_t)\&tisp_ae_main_interrupt_hist);/
s/^    tisp_event_set_cb(0, 1, (int32_t)(uintptr_t)&t40_ae_main_process_open);/    tisp_event_set_cb(0, 2, (int32_t)(uintptr_t)\&t40_ae_main_process_open);/
s/^    tisp_deflicker_expt(0, (uintptr_t)ctx);/    tisp_ae_par_calc(0, (uintptr_t)ctx);/
s/{ 0, 13, 14, 15, 36, 24, 16, 17, 26, 37 };/{ 0, 13, 14, 15, 36, 24, 16, 17, 26 };/
MUT
	echo "check_t40_ae_main_init_539: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ae_main_init_539: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ae_main_init_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_ae_main_init_539: oracle FAIL"; exit 1; }
for h in t40_vmalloc t40_ae_evlist_diag; do       # our helpers must have run inside the compared calls
	echo "$out" | grep -q "^helper $h: .* instructions run: ok$" || { echo "check_t40_ae_main_init_539: oracle FAIL (helper $h did not run)"; exit 1; }
done
echo "check_t40_ae_main_init_539: oracle ok (stock == ours)"
