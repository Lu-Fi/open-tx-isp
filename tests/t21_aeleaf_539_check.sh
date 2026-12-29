#!/bin/sh
# t21_aeleaf_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator tr-t21b-1222)
# The OEM-layer L_tisp_set_sensor_analog_gain / _digital_gain (one t21_set_sensor_gain), L_tiziano_ae_s_max_again,
# L_tisp_s_Hilightdepress, L_AePweightCalculate, L_awb_interrupt_static, L_tisp_ae_tune and the weight-table
# getters / setters (t21_g_weight / t21_s_weight), the AE histogram / zone / min record copies,
# L_JZ_Isp_Awb_Awbg2reg, L_tisp_ccm_ct_update, L_tisp_log2_fixed_to_fixed and L_jz_isp_ccm_reg2par are readable C (vendor tx-isp-t21.ko 0x29520 / 0x295a4 / 0x2c610 /
# 0x30208 / 0x2a0bc / 0xf454 / 0x2a640 / 0x304ec ...). Source guard (always): the stock callback slots and register half, the max-again bound, its
# warning (#1677) and the beyond-vendor clamp (#775), the highlight block words, the weight formula. Oracle
# (T21_OEM_KO + T21_RECOVERED_O + unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t21_aeleaf.py, 0 mismatches,
# all vendor instructions of the 21 functions run. --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_aeleaf.py
guard() {
	python3 - "$1" <<'PY'
import sys
s = open(sys.argv[1]).read(); bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.index(sig); return s[a:s.index("\n}\n", a)]
need = {
 "static uint64_t t21_set_sensor_gain(uint32_t gain, uint32_t a3, uint32_t alloc_fn, uint32_t set_fn, uint32_t high_half)\n{": (
   "lg = (uint32_t)L_tisp_log2_fixed_to_fixed(gain << 6, 16, 16, a3, T21_VA(frame));",
   "lg = (uint32_t)L_dispatch(alloc_fn, lg, T21_VA(&frame[4]), 16, a3, T21_VA(frame));",
   "step = (uint32_t)L_tisp_math_exp2(lg, 16, 16, a3, T21_VA(frame));",
   "r = L_dispatch(set_fn, high_half ? frame[4] >> 16 : frame[4] & 0xffff, 0, 16, a3, T21_VA(frame));",
   "return (r & ~0xffffffffull) | step >> 6;"),
 "static uint64_t L_tisp_set_sensor_analog_gain(uint32_t gain, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_set_sensor_gain(gain, a3, T21_VA(sc->alloc_analog_gain), T21_VA(sc->set_analog_gain), 0);",),
 "static uint64_t L_tisp_set_sensor_digital_gain(uint32_t gain, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_set_sensor_gain(gain, a3, T21_VA(sc->alloc_digital_gain), T21_VA(sc->set_digital_gain), 1);",),
 "static uint64_t L_tiziano_ae_s_max_again(uint32_t cap_log2, uint32_t unused_a1, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "uint32_t max = ((const uint32_t *)(void *)sensor_ctrl)[6] << 11;", "if (max < cap_log2) {", "isp_printf(2, oem_str_2048, cap_log2, max);",
   "return 0xffffffffu;", "cap = (uint32_t)L_tisp_math_exp2(cap_log2, 5, 10, max, 0);", "uint32_t *cap_ = &((uint32_t *)(void *)tisp_ae_ctrls)[5];",
   "if (t21_cap_lowered(old_, cap)) {", "if (t21_cap_clamp_needed(ACCESS_ONCE(aec_->sensor_again), cap)) {"),
 "static uint64_t L_tisp_s_Hilightdepress(uint32_t strength, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "uint32_t *blk = (uint32_t *)(void *)&tparams[0x681c];", "memcpy(buf, blk, 44);", "buf[0] = 1;", "buf[6] = strength + 1;",
   "memcpy(blk, buf, 44);", "frame[15] = 44;", "L_tisp_ae_param_array_set(12, T21_VA(buf), T21_VA(&frame[15]), a3, T21_VA(frame));"),
 "static uint64_t L_awb_interrupt_static(uint32_t unused_a0, uint32_t unused_a1, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "uint32_t slot = ((const uint32_t *)(void *)tispinfo)[9] + ((uint32_t)system_reg_read(0x850) << 12);",
   "dma_cache_sync(NULL, (void *)(uintptr_t)slot, 4096, DMA_BIDIRECTIONAL);",
   "L_JZ_Isp_Get_Awb_Statistics(slot, 0xf001f001u, 0, 0, 0);", "event[2] = 9;", "tisp_event_push(event);", "return 1;"),
 "static uint64_t L_tisp_ae_tune(uint32_t range_va, uint32_t it_va, uint32_t gain_va, uint32_t factor, uint32_t caller_sp)\n{": (
   "uint32_t q = arg[4], limit = arg[5];", "uint32_t f = factor << (q & 31), step = 128u << (q & 31);",
   "if (limit < it0 + d_it)", "d_it = limit - it0;", "if (limit < *gain + d_gain)", "d_gain = limit - *gain;",
   "*it = (uint32_t)L_fix_point_div_32(q, (uint32_t)L_fix_point_mult3_32(q, f, d_it, d_it, 0), step, d_it, 0) + it0;",
   "g = *gain;", "new_gain = (uint32_t)r + g;"),
 "static uint64_t t21_g_weight(uint32_t af, uint32_t id, uint32_t dst, uint32_t a3, const char *fmt, const char *name, uint32_t line)\n{": (
   "L_tisp_af_param_array_get(id, dst, T21_VA(&frame[4]), a3, T21_VA(frame));",
   "L_tisp_ae_param_array_get(id, dst, T21_VA(&frame[4]), a3, T21_VA(frame));", "if (frame[4] == 900)",
   "isp_printf(2, fmt, name, line);"),
 "static uint64_t t21_s_weight(uint32_t af, uint32_t id, uint32_t blk_off, uint32_t src, uint32_t a3)\n{": (
   "frame[4] = 900;", "memcpy(&tparams[blk_off], (const void *)(uintptr_t)src, 900);",
   "r = L_tisp_af_param_array_set(id, src, T21_VA(&frame[4]), a3, T21_VA(frame));",
   "r = L_tisp_ae_param_array_set(id, src, T21_VA(&frame[4]), a3, T21_VA(frame));"),
 "static uint64_t L_tisp_g_af_weight(uint32_t dst, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_g_weight(1, 408, dst, a3, oem_str_2280, \"tisp_g_af_weight\", 564);",),
 "static uint64_t L_tisp_g_aezone_weight(uint32_t dst, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_g_weight(0, 16, dst, a3, oem_str_2258, \"tisp_g_aezone_weight\", 539);",),
 "static uint64_t L_tisp_g_aeroi_weight(uint32_t dst, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_g_weight(0, 18, dst, a3, oem_str_2238, \"tisp_g_aeroi_weight\", 514);",),
 "static uint64_t L_tisp_s_af_weight(uint32_t src, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_s_weight(1, 408, 86012, src, a3);",),
 "static uint64_t L_tisp_s_aezone_weight(uint32_t src, uint32_t unused_a1, uint32_t unused_a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "return t21_s_weight(0, 16, 26872, src, a3);",),
 "static uint64_t L_tisp_ae_set_hist_custome(uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3, uint32_t caller_sp)\n{": (
   "memcpy(&tisp_ae_hist_last[1044], &rec[261], 16);", "spin_lock_irqsave(&lift_lock, flags);"),
 "static uint64_t L_tisp_ae_get_hist_custome(uint32_t dst, uint32_t unused_a1, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "memcpy((void *)(uintptr_t)dst, tisp_ae_hist_last, 1068);",),
 "static uint64_t L_tisp_ae_get_y_zone(uint32_t dst, uint32_t unused_a1, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "memcpy((void *)(uintptr_t)dst, y_zone_last, 900);",),
 "static uint64_t L_tisp_ae_g_min(uint32_t dst_va, uint32_t unused_a1, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "dst[0] = *(const uint32_t *)(const void *)min_it;", "dst[1] = *(const uint32_t *)(const void *)min_ag;"),
 "static uint64_t L_JZ_Isp_Awb_Awbg2reg(uint32_t gain_va, uint32_t reg_va, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "uint32_t g0 = gain[0] << 2, g1 = gain[1] << 2;", "if (g0 >= 4096)", "g0 = 4095;", "reg[0] = g0 | 0x4000000;", "reg[1] = g1 | 0x4000000;"),
 "static uint64_t L_tisp_ccm_ct_update(uint32_t ct, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t unused_csp)\n{": (
   "_ct = ct;", "if (ccm[4] < (ref < ct ? ct - ref : ref - ct)) {", "L_jz_isp_ccm(ref < ct, a1, a2, a3, 0);", "ccm[3] = ct;"),
 "static uint64_t L_tisp_log2_fixed_to_fixed(uint32_t x, uint32_t q_in, uint32_t q_out_in, uint32_t a3, uint32_t unused_csp)\n{": (
   "uint32_t q_out = q_out_in & 0xff;", "uint64_t r = L_tisp_log2_int_to_fixed(x, q_out, 0, a3, 0);",
   "return (r & ~0xffffffffull) | (uint32_t)((uint32_t)r - (q_in << (q_out & 31)));"),
 "static uint64_t L_jz_isp_ccm_reg2par(uint32_t par_va, uint32_t reg_va, uint32_t unused_a2, uint32_t unused_a3, uint32_t unused_csp)\n{": (
   "for (i = 0; i < 9; i++) {", "if (v >= 8192)", "v -= 16384;", "par[i] = v;"),
 "static uint64_t L_AePweightCalculate(uint32_t q, uint32_t count, uint32_t total, uint32_t n, uint32_t csp)\n{": (
   "if (count == 0)", "count_q = count << (q & 31);",
   "inv_share = (uint32_t)L_fix_point_div_32(q, (n * total) << (q & 31), count_q, n, 0);",
   "lg = (uint32_t)L_tisp_log2_fixed_to_fixed(inv_share, q, q & 0xff, n, 0);",
   "weighted = (uint32_t)L_fix_point_mult2_32(q, count_q, lg, n, 0);",
   "return L_fix_point_div_32(q, weighted, total << (q & 31), n, csp);"),
}
for sig, toks in need.items():
    b = body(sig)
    for t in toks:
        if b and t not in b: bad.append("%s lost: %s" % (sig.split("(")[0], t))
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/high_half ? frame\[4\] >> 16 : frame\[4\] \& 0xffff/high_half ? frame[4] \& 0xffff : frame[4] >> 16/' \
		's/T21_VA(sc->alloc_digital_gain), T21_VA(sc->set_digital_gain), 1);/T21_VA(sc->alloc_analog_gain), T21_VA(sc->set_digital_gain), 1);/' \
		's/\tif (max < cap_log2) {/\tif (max <= cap_log2) {/' \
		's/\t\tisp_printf(2, oem_str_2048, cap_log2, max);/\t\t;/' \
		's/\tbuf\[6\] = strength + 1;/\tbuf[5] = strength + 1;/' \
		's/system_reg_read(0x850) << 12);/system_reg_read(0x850) << 10);/' \
		's/\tif (limit < it0 + d_it)/\tif (limit <= it0 + d_it)/' \
		's/return t21_s_weight(0, 16, 26872, src, a3);/return t21_s_weight(0, 16, 26876, src, a3);/' \
		's/\tif (frame\[4\] == 900)/\tif (frame[4] >= 900)/' \
		's/memcpy(\&tisp_ae_hist_last\[1044\], \&rec\[261\], 16);/memcpy(\&tisp_ae_hist_last[1040], \&rec[260], 16);/' \
		's/\tif (ccm\[4\] < (ref < ct ? ct - ref : ref - ct)) {/\tif (ccm[4] <= (ref < ct ? ct - ref : ref - ct)) {/' \
		's/\t\tif (v >= 8192)/\t\tif (v > 8192)/' \
		's/lg = (uint32_t)L_tisp_log2_fixed_to_fixed(inv_share, q, q \& 0xff, n, 0);/lg = (uint32_t)L_tisp_log2_fixed_to_fixed(inv_share, q, 16, n, 0);/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_aeleaf_539_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "t21_aeleaf_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_aeleaf_539_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_aeleaf_539_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"; exit 0
fi
r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --n 200 --seed 539 | tail -1); echo "$r"
case "$r" in *" 0 mismatches;"*"tisp_set_sensor_analog_gain 33/33, tisp_set_sensor_digital_gain 33/33, tiziano_ae_s_max_again 27/27, tisp_s_Hilightdepress 36/36, AePweightCalculate 42/42, awb_interrupt_static 38/38, tisp_ae_tune 68/68, tisp_g_aeroi_weight 26/26, tisp_g_aezone_weight 26/26, tisp_g_af_weight 26/26, tisp_s_aezone_weight 24/24, tisp_s_af_weight 24/24, tisp_ae_set_hist_custome 30/30, tisp_ae_get_hist_custome 29/29, tisp_ae_get_y_zone 30/30, tisp_ae_g_min 8/8, tisp_g_ae_min 17/17, JZ_Isp_Awb_Awbg2reg 15/15, tisp_ccm_ct_update 28/28, tisp_log2_fixed_to_fixed 18/18, jz_isp_ccm_reg2par 13/13"*) ;; *) echo "t21_aeleaf_539_check: FAIL"; exit 1;; esac
echo "t21_aeleaf_539_check: ok"
