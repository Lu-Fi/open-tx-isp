/* T41 vendor AE chain, hand-maintained since 2026-12-15 (openimp #539 / #1480).
 * Started as the output of tools/t41_vae/gen.sh (one C statement per instruction of the H20250310a
 * tx-isp-t41.ko, SDK build with symbols); the generator is retired for this file and must not
 * overwrite it.  All 71 functions are rewritten into readable C since 2026-12-16
 * (tx_isp_t41_ae_c.inc, each proven against the vendor module with tools/ko_emu/oracle_t41_ae_c.py);
 * what is left here: the prototypes of the register-form entries (the vendor .rodata copy went with openimp #2505). */
u64 vae_tisp_ae_calc_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_roi_point(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_set_integration_time(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_alloc_analog_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_set_analog_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_alloc_integration_time(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_start_changes(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_end_changes(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_alloc_digital_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_set_digital_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_set_integration_time_short(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_alloc_analog_gain_short(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_set_analog_gain_short(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_sensor_alloc_integration_time_short(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_clm_write_csc_para(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_clm_ct_interp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_clm_write_lut(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_algo_init(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_algo_handle(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_algo_deinit_internal(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_api_ae_long_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_algorithm(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_long_ev_alloc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_par_update_trig(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_short_ev_alloc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_round_int64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_clm_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_div_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult2_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult3_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_system_reg_set_ae_trig(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_blc_ae_write_dgain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_gib_ae_write_dgain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_log2_fixed_to_fixed(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_math_exp2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_div(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_tune(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_weight_mean(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult3_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_long_set_sensor_integration_time(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_set_ae_long_ag(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_clac_deflicker_cfg(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_par_calc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_sensor_par_ctrls_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_short_sensor_par_ctrls_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_set_ae_sensor_fps(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_short_expt(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_short_set_sensor_integration_time(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_set_ae_short_ag(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_max(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_log2_int_to_fixed(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_div_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult2_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_calc_convergence_speed(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_ev_alloc_calc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_ev_list_alloc_calc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_long_target(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_fliker_detect(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_get_bv(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_set_sensor_analog_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_fps_calc_max_exp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_lib_bilinear_intp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_short_ev_alloc_calc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_set_sensor_short_analog_gain(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_max_exp_calc_fps(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_sort_H2L(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_fix_point_mult3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_log2_fixed_to_fixed_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_ae_lib_div_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_log2_int_to_fixed_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
#include "tx_isp_t41_ae_c.inc"

