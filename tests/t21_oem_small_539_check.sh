#!/bin/sh
# t21_oem_small_539_check.sh   (Lu-Fi/openimp#539, T21 de-lift translator F 2026-12-22)
# Nine OEM-layer functions of driver/t21/tx_isp_t21_adr_oem.inc are readable C, rewritten from the vendor
# tx-isp-t21.ko: tisp_log2_int_to_fixed, tisp_ae_target, tiziano_adr_get_data, tiziano_adr_interrupt_static,
# tiziano_defog_interrupt_static, tiziano_deflicker_expt, tisp_set_ag_func, tisp_s_antiflick, tiziano_ae_init.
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
                            "if (cur_ev_q >= ev[seg] << q && cur_ev_q <= ev[seg + 1] << q)", "if (t1 < t0)",
                            "return t0 - (ev_span ? ev_off * (t0 - t1) / ev_span : 0);"),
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
}
for f, want in WANT.items():
    m = re.search(r"^static uint64_t %s\([^;{]*\)\n\{" % f, s, re.M)
    if not m: bad.append("missing: " + f); continue
    b = s[m.start():s.index("\n}\n", m.start())]
    for t in want:
        if t not in b: bad.append("%s lost: %s" % (f, t))
    if re.search(r"\br_v0\b|\bgoto\b|L_dispatch\w*\(", b): bad.append(f + " has register-machine code again")
if bad: sys.exit("FAIL: " + "; ".join(bad))
PY
}
if [ "${1:-}" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; k=0
	for e in 's/val = msb < 16 ? val << (15 - msb)/val = msb < 17 ? val << (15 - msb)/' 's/	if (cur_ev_q >= ev\[9\] << q)/	if (cur_ev_q > ev[9] << q)/' \
		's/	for (i = 0; i < 102; i++) {/	for (i = 0; i < 100; i++) {/' 's/uint32_t filled = system_reg_read(0xe3c);/uint32_t filled = system_reg_read(0xe38);/' \
		's/	event\[2\] = 3;/	event[2] = 2;/' 's/\*nodes = periods > 120 ? 120 : periods ? periods : 1;/*nodes = periods > 120 ? 120 : periods;/' \
		's/\*dg_new = dg_max < rest ? dg_max : rest;/*dg_new = rest;/' 's/	if (hz == 50 || hz == 60) {/	if (hz == 50) {/' \
		's/	if (!exp\[3\] || max_again < exp\[3\])/	if (!exp[3])/' 's/	reg\[3\] = \*ag_new;/	goto out;/'; do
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
