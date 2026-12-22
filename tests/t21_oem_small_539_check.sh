#!/bin/sh
# t21_oem_small_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator F 2026-12-22)
# 27 OEM-layer functions of driver/t21/tx_isp_t21_adr_oem.inc are readable C, rewritten from the vendor
# tx-isp-t21.ko: tisp_log2_int_to_fixed, tisp_ae_target, tiziano_adr_get_data, tiziano_adr_interrupt_static,
# tiziano_defog_interrupt_static, tiziano_deflicker_expt, tisp_set_ag_func, tisp_s_antiflick, tiziano_ae_init,
# tisp_ae_s_min, tisp_set_sensor_integration_time, system_reg_write_ae, tisp_lsc_gain_update,
# tiziano_ccm_lut_parameter, tisp_ae_ctrls_update, tisp_set_fps, tisp_g_Hilightdepress, func_zone_ct_weight,
# JZ_Isp_Get_Awb_Statistics, tisp_simple_intp, fix_point_div_32 and the six 15x15 weight map controls (apical_isp_*.isra.N bodies).
# Source guard (always): each body keeps its load-bearing stock lines and has no register-machine code (r_v0, goto,
# L_dispatch).  Oracle (T21_OEM_KO + T21_RECOVERED_O + unicorn/pyelftools, else SKIP):
# tools/ko_emu/oracle_t21_oem_small.py, 400 states per function, 0 mismatches, every vendor instruction run.
# --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_adr_oem.inc
ORA=$H/../tools/ko_emu/oracle_t21_oem_small.py
guard() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); bad = []
WANT = {
 "L_tisp_log2_int_to_fixed": ("val = msb < 16 ? val << (15 - msb) : val >> (msb - 15);", "for (i = 0; i < (precision & 0xff); i++) {",
                              "if (val & 0x80000000u) {", "(frac + (msb << (precision & 31))) << (out_precision & 31);"),
 "L_tisp_ae_target_stock": ("if (cur_ev_q <= ev[0] << q)", "if (cur_ev_q >= ev[9] << q)",
                            "if (cur_ev_q >= ev[seg] << q && cur_ev_q <= ev[seg + 1] << q)", "if (to < from)",
                            "return from - (ev_span ? ev_off * (from - to) / ev_span : 0);"),
 "L_fix_point_div_32": ("uint32_t whole = b ? a / b : 0, rem = a - whole * b, frac = 0, i;", "if (rem > b) {", "} else if (rem == b) {",
                        "frac = (frac | 1) << ((q - 1 - i) & 31);", "return (uint64_t)whole << (q & 63) | frac;"),
 "L_tiziano_adr_get_data": ("block_y[4 * col + row] = *(const uint32_t *)(const void *)rec & 0xffffff;",
                            "uint32_t *bins = block_hist + 20 * col + 5 * row;", "for (i = 0; i < 102; i++) {",
                            "hist[5 * i + 2] = (hi & 0xf) << 8 | lo >> 24;", "hist[511] = hi >> 4 & 0xfff;", "hist[510] = hi >> 16 & 0xfff;"),
 "L_tiziano_adr_interrupt_static": ("uint32_t filled = system_reg_read(0xe3c);", "if (filled != info[13] + 0x1000 * i)",
                                    "L_tiziano_adr_get_data(info[12] + 0x1000 * i, 0, 0, 0, caller_sp);", "event[2] = 2;", "return 1;"),
 "L_tiziano_defog_interrupt_static": ("uint32_t filled = system_reg_read(0x1500);", "if (filled != info[16] + 0x1000 * i)",
                                      "L_tiziano_defog_get_data(info[15] + 0x1000 * i, 0, 0, 0, caller_sp);", "event[2] = 3;", "return 1;"),
 "L_tiziano_deflicker_expt": ("frame_time = (uint32_t)L_fix_point_div_32(16, fps & 0xffff0000, fps << 16, 0, 0);",
                              "periods = (uint32_t)L_fix_point_div_32(16, hz << 17, frame_time, 0, 0) >> 16;",
                              "*nodes = periods > 120 ? 120 : periods ? periods : 1;", "for (i = 1; i <= *nodes; i++) {",
                              "for (i = *nodes; (int32_t)i < 120; i++)", "lut[i] = lut[*nodes - 1];", "*nodes = *nodes - 1;"),
 "L_tisp_set_ag_func": ("if (ACCESS_ONCE(ftune) == 1 || ag != last[3] || dg != last[1] || ctrls[0]) {", "ag = ctrls[1];",
                        "dg = (uint32_t)L_fix_point_mult2_32(q, ctrls[2], ctrls[4], 0, 0);", "*dg_new = dg_max < rest ? dg_max : rest;",
                        "ctrls[4] = *dg_new;", "reg[1] = *dg_new;", "reg[3] = *ag_new;"),
 "L_tisp_s_antiflick": ("enum { DEFLICK_EN = 26616, DEFLICK_PARA = 26628 };", "if (hz == 50 || hz == 60) {",
                        'isp_printf(2, oem_str_21cc, "tisp_s_antiflick", 392, hz);', "return (uint32_t)-1;",
                        "L_tiziano_deflicker_expt_tune(*cur_hz, para[1], para[2], para[3], 0);", "para[0] = *cur_hz;",
                        "memcpy(tparams_night + DEFLICK_PARA, para, para_len);"),
 "L_tiziano_ae_init": ("par[4 + i] = (width >> 1) / par[3];", "par[19 + i] = (height >> 1) / par[1];",
                       "if ((uint32_t)L_tisp_set_sensor_integration_time(res[2], 0, 0, 0, 0)) {", "system_irq_func_set(17, ae_interrupt_hist);",
                       "system_irq_func_set(16, ae_interrupt_static);", "if (!exp[2] || sensor[9] < exp[2])",
                       "if (!exp[3] || max_again < exp[3])", "ctrls->max_isp_dgain = exp[4];", "tisp_event_set_cb(1, (int32_t)(uintptr_t)tisp_ae_process);"),
 "L_tisp_ae_s_min": ("if (!min_integration_time || min_again < 1024) {", "*(uint32_t *)(void *)&trig_cal = 0;"),
 "L_tisp_set_sensor_integration_time": ("if (!ctrls[0] && !ctrls[13])", "ctrls[3] = integration_time;",
                                        "L_dispatch(sensor[23], ctrls[3] & 0xffff, 0, 0, 0, (uint32_t)(uintptr_t)stk);"),
 "L_system_reg_write_ae": ("system_reg_write(0x700, 1);", "system_reg_write(0x400, 1);", "system_reg_write(reg, value);"),
 "L_tisp_lsc_gain_update": ("if (old == ~0U) {", "diff = !force && gain <= old ? old - gain : gain - old;", "if (diff < 256)",
                            "gain_no_change = 0;", "gain_no_change = 1;"),
 "L_tiziano_ccm_lut_parameter": ("*reg_value = i == 8 ? coef[8] : coef[i + 1] << 16 | coef[i];", "system_reg_write((0x902 + i) * 2, *reg_value);"),
 "L_tisp_ae_ctrls_update": ("if (sensor[9] < ctrls->max_integration_time)", "exp[2] = ctrls->max_integration_time;",
                            "exp[3] = ctrls->max_sensor_again;", "exp[4] = ctrls->max_isp_dgain;"),
 "L_tisp_set_fps": ("int32_t rate = den ? ((int32_t)fps >> 16) / (int32_t)den : 0;", "if (sensor_fps < 0) {", "isp_printf(2, oem_str_216c);",
                    "*(uint32_t *)(void *)(info + 44) = (uint32_t)sensor_fps;", "total_h, total_w, 0);"),
 "L_tisp_g_Hilightdepress": ("if (len != 44) {", "*strength = par[0] ? par[6] - 1 : 0;"),
 "L_func_zone_ct_weight": ("if (x < th[3] && x > th[1]) {", "if (x > th[2])", "else if (x < th[0])", "weight = one;"),
 "L_JZ_Isp_Get_Awb_Statistics": ("uint32_t cols = cfg >> 28, rows = (cfg & 0xf000) >> 12, row, col;", "sum_r[15 * row + col] = rec[0] & 0x1fffff;",
                                 "pixels[15 * row + col] = (rec[2] & 0xfff) << 1 | rec[1] >> 31;"),
 "L_tisp_simple_intp": ("if (idx >= 8)", "step = (uint32_t)((int32_t)prod >> 16) + ((prod & 0x8000) >> 15);"),
 "L_apical_isp_ae_s_roi_isra_45__body": ('L_tisp_s_aeroi_weight,', 'oem_str_818, oem_str_840, "apical_isp_ae_s_roi", 1257, 1267);'),
 "L_apical_isp_ae_zone_weight_s_attr_isra_50__body": ('L_tisp_s_aezone_weight,', 'oem_str_860, oem_str_884, "apical_isp_ae_zone_weight_s_attr", 1328, 1338);'),
 "L_apical_isp_af_weight_s_attr_isra_54__body": ('L_tisp_s_af_weight,', 'oem_str_8a8, oem_str_840, "apical_isp_af_weight_s_attr", 1403, 1413);'),
 "L_apical_isp_ae_g_roi_isra_64__body": ('L_tisp_g_aeroi_weight,', 'oem_str_818, "apical_isp_ae_g_roi", 1289);'),
 "L_apical_isp_ae_zone_weight_g_attr_isra_70__body": ('L_tisp_g_aezone_weight,', 'oem_str_860, "apical_isp_ae_zone_weight_g_attr", 1362);'),
 "L_apical_isp_af_weight_g_attr_isra_74__body": ('L_tisp_g_af_weight,', 'oem_str_8a8, "apical_isp_af_weight_g_attr", 1435);'),
}
for t in ("for (i = 0; i < 225 && map[i] <= 8; i++)", "ret = (uint32_t)set((uint32_t)(uintptr_t)weights, 0, 0, 0, 0);",
          "map[i] = (uint8_t)weights[i];", "private_copy_to_user((void __user *)(uintptr_t)(uint32_t)ctrl->value, map, 225);"):
    if t not in s: bad.append("weight map helper lost: " + t)
for f, want in WANT.items():
    m = re.search(r"^static uint64_t %s\([^;{]*\)\n\{" % f, s, re.M)
    if not m: bad.append("missing: " + f); continue
    b = s[m.start():s.index("\n}\n", m.start())]
    for t in want:
        if t not in b: bad.append("%s lost: %s" % (f, t))
    # the two sensor callbacks (function pointers in sensor_ctrl) keep the checked L_dispatch call
    pat = r"\br_v0\b|\bgoto\b" if f in ("L_tisp_set_sensor_integration_time", "L_tisp_set_fps") else r"\br_v0\b|\bgoto\b|L_dispatch\w*\("
    if re.search(pat, b): bad.append(f + " has register-machine code again")
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	guard "$SRC"	# the unmodified source must pass, else a dead mutant proves nothing
	for e in 's/val = msb < 16 ? val << (15 - msb)/val = msb < 17 ? val << (15 - msb)/' 's/	if (cur_ev_q >= ev\[9\] << q)/	if (cur_ev_q > ev[9] << q)/' \
		's/	for (i = 0; i < 102; i++) {/	for (i = 0; i < 100; i++) {/' 's/uint32_t filled = system_reg_read(0xe3c);/uint32_t filled = system_reg_read(0xe38);/' \
		's/	event\[2\] = 3;/	event[2] = 2;/' 's/\*nodes = periods > 120 ? 120 : periods ? periods : 1;/*nodes = periods > 120 ? 120 : periods;/' \
		's/\*dg_new = dg_max < rest ? dg_max : rest;/*dg_new = rest;/' 's/	if (hz == 50 || hz == 60) {/	if (hz == 50) {/' \
		's/	if (!exp\[3\] || max_again < exp\[3\])/	if (!exp[3])/' 's/	reg\[3\] = \*ag_new;/	goto out;/' \
		's/	if (diff < 256)/	if (diff <= 256)/' 's/		for (i = 0; i < 225 \&\& map\[i\] <= 8; i++)/		for (i = 0; i < 225; i++)/' \
		's/	if (idx >= 8)$/	if (idx > 8)/' 's/"apical_isp_af_weight_g_attr", 1435);/"apical_isp_af_weight_g_attr", 1436);/' \
		's/		else if (x < th\[0\])/		else if (x <= th[0])/' 's/	if (sensor_fps < 0) {/	if (sensor_fps <= 0) {/' \
		's/		if (rem > b) {/		if (rem >= b) {/' 's/	if (to < from)$/	if (to <= from)/'; do
		k=$((k + 1)); sed "$e" "$SRC" > $T/m.inc
		cmp -s "$SRC" $T/m.inc && { echo "t21_oem_small_539_check: mutation $k not applied"; exit 1; }
		if guard $T/m.inc 2>/dev/null; then echo "t21_oem_small_539_check: FAIL (mutant $k survived)"; exit 1; fi
	done
	echo "t21_oem_small_539_check --mutate: ok ($k mutants killed)"; exit 0
fi
guard "$SRC"
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_oem_small_539_check: source guard ok; oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"; exit 0
fi
r=$(python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --n 400 --seed 539 | tail -1); echo "$r"
case "$r" in *"(INCOMPLETE)"*) echo "t21_oem_small_539_check: FAIL"; exit 1;; *" 0 mismatches; vendor stops 0;"*) ;; *) echo "t21_oem_small_539_check: FAIL"; exit 1;; esac
echo "t21_oem_small_539_check: ok"
