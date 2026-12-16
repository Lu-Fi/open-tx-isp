/* T41 vendor defog chain (openimp #539 / #1480): prototypes of the register-form entries vae_<name>(a0..a3, caller
 * frame) and the C file.  This file started as the output of tools/t41_vae/gen_defog.sh (one C statement per
 * instruction of the H20250310a tx-isp-t41.ko); since 2026-12-16 all 30 functions are readable C in
 * tx_isp_t41_dfg_c.inc (list tools/t41_vae/c_functions_dfg.txt), each proven against the vendor module
 * (tools/ko_emu/oracle_t41_dfg_c.py, oracle_t41_vae_direct_1480.py --defog).  The generator is retired for this
 * file and must not overwrite it. */
u64 vae_tisp_defog_init(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_deinit(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_interrupt_static(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_ev_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_wdr_en(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_dn_params_refresh(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_param_array_get(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_param_array_set(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_api_set_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_api_get_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_strength_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_s_defog_ratio(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_get_regsize(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_suspend(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_resume(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_defog_count_weight35abc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_interp_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_update_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para1(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_Tiziano_defog_soft(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_update_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_get_data(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_dfg_array_cmp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_defog_wei_interpcot(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_img_filter25(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_img_filter9(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_max_filter(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
#include "tx_isp_t41_dfg_c.inc"

