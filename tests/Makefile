CC ?= cc
.DEFAULT_GOAL := all
CFLAGS ?= -O2
CFLAGS += -std=c99 -Wall -Wextra -Werror

.PHONY: all check ae_speed_apical_host awb_apical_host t41_wso_oracle_host t41_vic_err_check check-oracles clean t2x_ae_set2_host t23_ae_speed_host t21_ae_speed_host t4x_ae_speed_host t2x_audit_1201_check t32_ipc_dma_check t32_frame_ts_check t40_frame_ts_check t40_dn_gib_1198_check t40_lift_fixes_check t23_frame_ts_check t32_defog_trace_host t33_defogpf_host t23_hvflip_route_host t32_last_close_check t32_ldc_guards_check t32_ldc_reset_check t32_gc4653_port_check t33_calgo_host t23_lost_words_check t23_ivmisc_host t23_ivdc_direct_host t23_clk_host t23_param_own_check t32_real_audit t33_proof_audit t32_dma_zero_check t32_defog_lifetime_check t31_bcsh_c_check t31_ae_ctrls_check t32_binoracle_mscafifo t33_lcepf_host t33_binoracle_leaf t33_binoracle_afalgo t33_binoracle_blocks t33_binoracle_lceev t33_binoracle_mdnspar t33_binoracle_dnspar t33_binoracle_bcshsw t33_binoracle_bcshct t33_binoracle_bcshlist t33_binoracle_clmct t33_binoracle_ctup t33_binoracle_gammaev t10_binoracle_helpers t10_binoracle_disfilt t10_binoracle_api t10_binoracle_fix631 t10_binoracle_system t10_binoracle_apictx t10_binoracle_p539a t10_binoracle_p539b t10_binoracle_p539c t10_binoracle_p539d t10_binoracle_p539e t10_binoracle_p539f t10_binoracle_gen10 t10_binoracle_gen20 t31_binoracle_ctev t31_binoracle_bcshtr t31_binoracle_intp t31_binoracle_ccm t31_binoracle_bcshup t31_binoracle_bcshlut t31_binoracle_adralgo t31_binoracle_fixpt t30_ae_fsm_check t30_ae_balanced_check t30_ae_init_check t40_vic_layout_check t40_lost_tail_host t41_lift_1312_host lifted_ptr_scale_check t40_hardcoded_anchor_check t30_storage_audit t30_fw_irq_gate t30_isr_451_check t30_fmt5c_check t30_awb_preset_check t30_temper_check t30_core_slake_oracle t30_tuning_ctl_check t30_system_items_check t30_sdk_oracle t30_symval_check t30_callarg_check t40_af_stats_host t40_bcsh_dn_host t40_tstp_host t40_ccm_conv_host t40_ccm_chain_host t40_ct_chain_host t40_dmsc_chain_host t40_mdns_chain_host t40_ysp_chain_host t40_ydns_host t40_gib_host t40_lsc_host t40_blc_host t40_vawb_oracle t40_clm_host t40_ae_leaf_host t40_bitexact_host t40_callarg_check t41_callarg_check t41_vic_err_check t41_wso_oracle_host t41_sensor_barrier_check t40_hardcoded_anchor_check t40_clk_teardown_check t40_tstp_init_check t40_custom_algo_wake_check t40_awb_ct_check t41_custom_ae_check t41_custom_awb_check t41_awb_algo_host t41_af_gate_check t41_raw_teardown_check t41_ivdc_reqbufs_check t41_dma_free_1151_check t41_wdr_event_1152_check t41_wdr_unpack_1132_check t41_wdr_process_1165_check t41_jalr_1131_check t41_procfs_1103_check t21_procfs_1103_check t40_procfs_1103_check t23_vfp_oracle t23_sctrl_1294_oracle t23_zrt_oracle t41_anchor_1167_check lifted_ptr_scale_check t40_algo_handle_host t40_wdr_log2_host t40_gamma_ev_host t40_defog_host t40_ae_target_host t40_ko_libgcc_check t23_bypass_host t31_defog_bank_host t23_awb_lum_oracle t20_fw_check t30_lift_oracle t32_ccm_oracle t32_ccmx_oracle t32_ccmd_oracle t32_top_oracle t32_topx_oracle t32_iq_oracle t32_csc_oracle t32_cscx_oracle t32_csccr_oracle t32_csccrx_oracle t32_gib_oracle t32_gibf_oracle t32_dpc_oracle t32_dpcx_oracle t32_dpcp_oracle t32_dpcf_oracle t32_ydns_oracle t32_ydnsp_oracle t32_ydnsf_oracle t32_cdns_oracle t32_cdnsp_oracle t32_cdnsf_oracle t32_sdns_oracle t32_defog_oracle t32_ldc_oracle t32_af_oracle t32_rdns_oracle t32_decmp_oracle t32_gsm_oracle t32_sdnsp_oracle t32_sdnsf_oracle t32_dmsc_oracle t32_dmscp_oracle t32_dmscf_oracle t32_gamma_oracle t32_gammax_oracle t32_gammad_oracle t32_clm_oracle t32_clmp_oracle t32_clmf_oracle t32_ysp_oracle t32_yspp_oracle t32_yspf_oracle t32_bcsh_oracle t32_bcshx_oracle t32_bcshd_oracle t32_mdns_oracle t32_mdnsx_oracle t32_mdnsf_oracle t32_msca_oracle t32_mscaq_oracle t32_mscap_oracle t32_mscao_oracle t32_mscan_oracle t32_mscam_oracle t32_mscal_oracle t32_mscak_oracle t32_mscaj_oracle t32_mscai_oracle t32_mscah_oracle t32_mscag_oracle t32_mscaf_oracle t32_mscae_oracle t32_mscad_oracle t32_mscac_oracle t32_awb_oracle t32_awbin_oracle t32_awbac_oracle t32_awbi_oracle t32_ae_oracle t32_aeu_oracle t32_aef_oracle t32_aev3_oracle t32_aev2_oracle t32_aev_oracle t32_aew_oracle t32_aes_oracle t32_aee_oracle t32_aeb_oracle t32_lsc_oracle t32_lscx_oracle t32_lscd_oracle t32_bcsh_oracle t32_ccmf_oracle t32_gammaf_oracle t32_bcshf_oracle t32_mxu2 t32_lce_oracle t32_lcet_oracle t32_lcet41_oracle t32_lcet41_5_oracle t32_lcet41_4_oracle t32_lcet41_3_oracle t32_lcet41_2_oracle t32_lcet41_1_oracle t32_lces9_oracle t32_lces8_oracle t32_lces7_oracle t32_lces6_oracle t32_lces5_oracle t32_lces4_oracle t32_lces3_oracle t32_lces2_oracle t32_lces_oracle t32_lceh_oracle t32_awbg_oracle t32_awbs_oracle t32_awbl_oracle t32_awbp_oracle t32_awbm_oracle t32_awbi_oracle t32_awbt_oracle t32_awbw_oracle t32_awbd_oracle t32_awbz_oracle t32_awbr_oracle t32_awbn_oracle t32_awbc_oracle t32_awbf_oracle t32_awbk_oracle t32_awbq_oracle t32_awbv_oracle t32_awbx_oracle t32_awby_oracle t32_awbu_oracle t32_awbe_oracle t32_awbh_oracle t32_awbj_oracle t32_awbo_oracle t32_awba_oracle t32_awbb_oracle t32_awb2_oracle t32_awbct_oracle t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_awbaa_oracle t32_aeaa_oracle t32_aeab_oracle t32_aeac_oracle t32_aead_oracle t32_aeae_oracle t32_aeroi_oracle t32_aeaf_oracle t32_aeag_oracle t32_awbab_oracle t32_aeah_oracle t32_awbad_oracle t32_aeai_oracle t32_aeaj_oracle t32_aeak_oracle t32_aeal_oracle t32_aeam_oracle t32_gibx_oracle t32_getp_oracle t32_dbgi_oracle t32_info1_oracle t32_info2_oracle t32_info3_oracle t32_info4_oracle t32_pshow_oracle t32_dbg_oracle t32_dbgp_oracle t32_getd_oracle t32_geth_oracle t32_priv_oracle t32_privx_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_fixp_oracle t32_log2_oracle t32_bayer_oracle t32_regapi_oracle t32_libwrap_oracle t32_libst_oracle t32_lcehs_oracle t32_lcecv_oracle t32_lcest_oracle t32_libtr_oracle t32_libms_oracle t32_dnst_oracle t32_libvic_oracle t32_ldcops_oracle t32_libsa_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_sysreg_oracle t32_sensop_oracle t32_ivdc_oracle t32_txcore6_oracle t32_fch_oracle t32_sreg_oracle t32_ivclk_oracle t32_vicstr_oracle t32_fsaov_oracle t32_fsioc_oracle t32_srel_oracle t32_ivmisc_oracle t32_sinp_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_txriscv_oracle t32_txirq_oracle t32_txattr_oracle t32_txcore_oracle t32_txvin_oracle t32_txcsi_oracle t32_txvic_oracle t32_txremove_oracle t32_txsinfo_oracle t32_txioctl_oracle t32_txlink_oracle t32_txmisc_oracle t32_txprobe_oracle t32_txinit_oracle t32_txbin_oracle t32_txtick_oracle t32_txgraph_oracle t32_txframe_oracle t32_txivdc_oracle t32_txfs_oracle t32_txsubdev_oracle t32_txisp_oracle t32_txcprobe_oracle t32_txgctrl_oracle t32_txsctrl_oracle t32_txuio_oracle t32_misc_oracle t32_wdr1_oracle t32_wdr2_oracle t32_fops_oracle t32_wdr3_oracle t32_tuning_oracle t32_aov_oracle t32_wdr4_oracle t32_ldcattr_oracle t32_corefd_oracle t32_kmod_oracle t32_binfile_oracle t32_ctrl_oracle t32_tabcpy_oracle t32_defogw_oracle t32_lsf_oracle t32_creset_oracle t32_treset_oracle t32_vincmd_oracle t32_mipi_oracle t32_vicmd_oracle t32_defogcw_oracle t32_loadpar_oracle t32_lce41l_oracle t32_lce41_oracle t32_defogs_oracle t32_wdrfpga1_oracle t32_wdr8_oracle t32_wdrfpga2_oracle t32_lcev4_oracle t32_lcev4_5_oracle t32_lcev4_4_oracle t32_lcev4_3_oracle t32_lcev4_2_oracle t32_lcev4_1_oracle t32_tmo1_oracle t32_tmo2_oracle t32_tmo2b_oracle t32_tmo3a_oracle t32_tmo3b_oracle t32_tmo3c_oracle t32_tmo4_oracle t32_tmo5a_oracle t32_tmo5b_oracle t32_tmo5c_oracle t32_tmo6a_oracle t32_tmo7a_oracle t32_tmo8a_oracle t32_tmo9a_oracle t32_tmo9b_oracle t32_tmo9c_oracle t32_tmo10a_oracle t32_tmo10b_oracle t32_tmo11a_oracle t32_tmo11b_oracle t32_tmo12a_oracle t32_tmo13a_oracle t32_tmo13b_oracle t32_tmo13c_oracle t32_tmo14_oracle t32_tmo14a_oracle t32_tmo14b_oracle t32_tmo14c_oracle t32_tmo14d_oracle t32_tmo14e_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_fchdq_oracle t32_ivdcc_oracle t32_ivdci_oracle t32_fchio_oracle t32_fchrq_oracle t32_fchqb_oracle t32_fchev_oracle t32_ivdcp_oracle t32_vicio_oracle t32_ssio_oracle t32_ssior_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t32_ldcirq_oracle t32_libmisc_oracle t32_libvicg_oracle t32_libintp_oracle t32_ldcioctl_oracle t32_libset_oracle t32_libreset_oracle t32_libfile_oracle t32_libipc_oracle t32_libstream_oracle t32_libaov_oracle t32_librcfg_oracle t32_libvicp_oracle t32_libcore_oracle t32_librefresh_oracle t32_libvici_oracle t32_libvicf_oracle t32_librestart_oracle t32_libdeinit_oracle t32_libinit_oracle t32_libviccfg_oracle t32_aedein_oracle t32_intpclr_oracle t32_sfraw_oracle t32_swdr_oracle t32_lcetg_oracle t32_lceinit_oracle t32_tmotab_check t32_rdnstab_check t32_aeinit_oracle t32_aemath_oracle t32_aechain_oracle t32_aesns_oracle t32_blkirq_oracle t32_awbinit_oracle t32_awbchain_oracle t32_tmoblk_oracle t32_mscafd_oracle t32_awbtg_oracle t32_clmct_oracle t32_afgsm_oracle t32_lscct_oracle t32_sh1_oracle t32_tpr1_oracle t32_tpr2_oracle t32_tpr3_oracle t32_sh2_oracle t32_sh3_oracle lifted_ptr_class_check t30_optdiff t40_expo_fs_host t31_binoracle_adrfpga t31_binoracle_wmean2 t32_binoracle_sharp t32_binoracle_modctl t32_binoracle_lcetcs t32_binoracle_bcshapi t32_binoracle_lscmf t32_binoracle_ldcdma t33_binoracle_lscmf t33_ivdc_timeout_host t32_binoracle_topipc t31_large_host crosssdk_x1x4_check t40_wdr_interplate_oracle t31_selforacle_ae0tune t31_binoracle_p539ta t31_binoracle_p539tb t31_binoracle_p539tc t31_binoracle_p1051a t31_binoracle_p1051b t31_binoracle_p1051c t31_binoracle_p1051d t31_binoracle_p1051e t31_binoracle_p1051f t33_ldc_lut_1c_check t31_awb_fpga_oracle printf_args_1129_check t31_binoracle_p533a t31_binoracle_p533b t31_selforacle_aesp1126 t41_printf_1139_check t41_wdr_en_host t41_lc_1144_check t31_memopt_1154_check awb_grayworld_host awb_ext_host t40_printf_1146_check ae_speed_guard_host t2x_ae_speed_snapshot_host awb_hold_hygiene_host t23_awb_ct_prior_1136_check t31_ko_libgcc_check flicker_plus_host flicker_plus_oracle check_flicker_plus_1161 gamma_plus_oracle check_gamma_plus_1163 dn_vis_host check_dn_vis_1162 t31_selforacle_flk1161 lifted_delay_slot_check awb_gwfb_t2x_host check_awb_gwfb_t21_t23 dn_vis_mod_host check_dn_vis_t2x dn_vis_apical_host check_dn_vis_7soc t40_pipe_park_1207_host t23_msca_staged_1182_host t40_flip_session_1210_check t41_suspend_all_1213_check t41_msca_irsca_1214_check t40_isp_info_1218_check t41_isp_info_1243_check oracle_fix_1205_check oracle_fix_1205b_check t41_ispmem_1235_check t41_ivdc_1237_check ae_speed_set4_1231_host t41_awb_plus_host check_t41_oimp_plus t41_awb_replay_host t41_antiflick_1259_check t41_vicmdma_1264_check t41_ivdc_reset_1262_check snapraw_timeout_1308_check t23_lift_1315_host t21_lift_1315_check t41_lsc_flip_open_1323_check t32_ydns_thr_1321_check t32_expo_fs_1327_check t32_ae_speed_1335_host t32_ae_speed_1335_check t32_lcemx_1322_check t32_lcev4mx_oracle gamma_plus_apical_host check_gamma_plus_apical_1337 t32_csc_api_1321_check t32_tmo_ev_1332_check t32_awb_plus_1341_host t32_awb_plus_1341_check t32_awbmx_1342_check t32_awbfmx_oracle t32_awbctmx_oracle t32_gamma_plus_1341_host t32_gamma_ev_1341_check t30_sbus_1304_check t32_ae_speed_1351_check t32_ispinfo_1345_check t40_wdr_minmax_1302_check t40_ioctl_enoioctlcmd_1305_check t23_info_show_1298_check t23_ccm_1294_check t32_pf_aec_lock_1352_check t32_antiflick_1355_check antiflick_xsoc_1357_check ae_presets_1358_check faceawb_getters_1359_check ae_presets_xsoc_1360_check t41_tmo_fpga_1268_check t41_link_destroy_1363_host t40_fs_slake_1366_host t21_ccm_z_check t21_ccm_leaf_check t21_lsc_ct_check t21_awb_check t21_ae_hw_check t21_ae_refresh_check t21_ae_param_check t21_af_param_check t21_af_regs_check t21_regw_check t21_submap_check t40_obj_size_1375_check t40_oob_1375b_check t40_oob_1375_oracle t21_oob_1371_check t40_set_fps_1365_check t40_set_fps_1365_oracle t40_bcsh_ev_1383_check t40_bcsh_ev_1383_oracle t40_bcsh_transit_check t40_bcsh_transit_oracle t40_s_ctrl_check t40_s_ctrl_oracle t40_ae_refresh_check t40_ae_refresh_oracle
# Every host test binary.  A new test is registered with "TESTS += name"
# (plus its build rule); `check` builds and runs all of them, keeps going
# past failures and fails at the end if anything failed.  `check` also
# fails for a tests/*_test.c that is neither in TESTS nor in TARGET_TESTS,
# so a test cannot be added and then silently never run.
TESTS :=
# Further check steps, run as "$(MAKE) <target>" after the binaries.
CHECK_TARGETS := t2x_ae_set2_host t23_ae_speed_host t21_ae_speed_host t4x_ae_speed_host t2x_audit_1201_check t32_ipc_dma_check t32_frame_ts_check t40_frame_ts_check t40_dn_gib_1198_check t40_lift_fixes_check t23_frame_ts_check t32_defog_trace_host t33_defogpf_host t23_hvflip_route_host t32_last_close_check t32_ldc_guards_check t32_ldc_reset_check t32_gc4653_port_check t33_calgo_host t23_clk_host t23_param_own_check t23_lost_words_check t33_proof_audit t33_ivdc_timeout_host t33_ivdc_mode_host t32_flip_lock_check t32_sdns_ratio_host t33_mem_slots_check t33_tmo_hvflip_host t33_tmo_flip_check t32_clk_defaults_check t32_sensor_flip_abi_check t32_vic_err_check t23_ivmisc_host t23_ivdc_direct_host t32_dma_zero_check t32_defog_lifetime_check t31_bcsh_c_check t31_ae_ctrls_check t40_vic_layout_check t30_ae_fsm_check t30_ae_balanced_check t30_ae_init_check t30_storage_audit t30_fw_irq_gate t30_isr_451_check t30_fmt5c_check t30_awb_preset_check t30_temper_check t30_core_slake_oracle t30_lift_oracle t30_tuning_ctl_check t30_system_items_check t30_sdk_oracle t30_symval_check t30_callarg_check t41_dfg_host t40_af_stats_host t40_bcsh_dn_host t40_tstp_host t40_ccm_conv_host t40_ccm_chain_host t40_ct_chain_host t40_dmsc_chain_host t40_mdns_chain_host t40_ysp_chain_host t40_ydns_host t40_gib_host t40_lsc_host t40_blc_host t40_vawb_oracle t40_clm_host t40_ae_leaf_host t40_bitexact_host t40_callarg_check t41_callarg_check t41_vic_err_check t41_wso_oracle_host t41_sensor_barrier_check t40_hardcoded_anchor_check t40_clk_teardown_check t40_tstp_init_check t40_custom_algo_wake_check t40_awb_ct_check t41_custom_ae_check t41_custom_awb_check t41_awb_algo_host t41_af_gate_check t41_raw_teardown_check t41_ivdc_reqbufs_check t41_dma_free_1151_check t41_wdr_event_1152_check t41_wdr_unpack_1132_check t41_wdr_process_1165_check t41_jalr_1131_check t41_procfs_1103_check t21_procfs_1103_check t40_procfs_1103_check t23_vfp_oracle t23_sctrl_1294_oracle t23_zrt_oracle t41_anchor_1167_check lifted_ptr_scale_check lifted_ptr_class_check t40_lost_tail_host t41_lift_1312_host t40_algo_handle_host t40_wdr_log2_host t40_gamma_ev_host t40_defog_host t40_ae_target_host t40_ko_libgcc_check t23_bypass_host t31_defog_bank_host t23_awb_lum_oracle t32_ccm_oracle t32_ccmx_oracle t32_ccmd_oracle t32_top_oracle t32_topx_oracle t32_iq_oracle t32_csc_oracle t32_cscx_oracle t32_csccr_oracle t32_csccrx_oracle t32_gib_oracle t32_gibf_oracle t32_dpc_oracle t32_dpcx_oracle t32_dpcp_oracle t32_dpcf_oracle t32_ydns_oracle t32_ydnsp_oracle t32_ydnsf_oracle t32_cdns_oracle t32_cdnsp_oracle t32_cdnsf_oracle t32_sdns_oracle t32_defog_oracle t32_ldc_oracle t32_af_oracle t32_rdns_oracle t32_decmp_oracle t32_gsm_oracle t32_sdnsp_oracle t32_sdnsf_oracle t32_dmsc_oracle t32_dmscp_oracle t32_dmscf_oracle t32_gamma_oracle t32_gammax_oracle t32_gammad_oracle t32_clm_oracle t32_clmp_oracle t32_clmf_oracle t32_ysp_oracle t32_yspp_oracle t32_yspf_oracle t32_bcsh_oracle t32_bcshx_oracle t32_bcshd_oracle t32_mdns_oracle t32_mdnsx_oracle t32_mdnsf_oracle t32_msca_oracle t32_mscaq_oracle t32_mscap_oracle t32_mscao_oracle t32_mscan_oracle t32_mscam_oracle t32_mscal_oracle t32_mscak_oracle t32_mscaj_oracle t32_mscai_oracle t32_mscah_oracle t32_mscag_oracle t32_mscaf_oracle t32_mscae_oracle t32_mscad_oracle t32_mscac_oracle t32_awb_oracle t32_awbin_oracle t32_awbac_oracle t32_awbi_oracle t32_ae_oracle t32_aeu_oracle t32_aef_oracle t32_aev3_oracle t32_aev2_oracle t32_aev_oracle t32_aew_oracle t32_aes_oracle t32_aee_oracle t32_aeb_oracle t32_lsc_oracle t32_lscx_oracle t32_lscd_oracle t32_ccmf_oracle t32_gammaf_oracle t32_bcshf_oracle t32_mxu2 t32_lce_oracle t32_lcet_oracle t32_lcet41_oracle t32_lcet41_5_oracle t32_lcet41_4_oracle t32_lcet41_3_oracle t32_lcet41_2_oracle t32_lcet41_1_oracle t32_lces9_oracle t32_lces8_oracle t32_lces7_oracle t32_lces6_oracle t32_lces5_oracle t32_lces4_oracle t32_lces3_oracle t32_lces2_oracle t32_lces_oracle t32_lceh_oracle t32_awbg_oracle t32_awbs_oracle t32_awbl_oracle t32_awbp_oracle t32_awbm_oracle t32_awbi_oracle t32_awbt_oracle t32_awbw_oracle t32_awbd_oracle t32_awbz_oracle t32_awbr_oracle t32_awbn_oracle t32_awbc_oracle t32_awbf_oracle t32_awbk_oracle t32_awbq_oracle t32_awbv_oracle t32_awbx_oracle t32_awby_oracle t32_awbu_oracle t32_awbe_oracle t32_awbh_oracle t32_awbj_oracle t32_awbo_oracle t32_awba_oracle t32_awbb_oracle t32_awb2_oracle t32_awbct_oracle t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_awbaa_oracle t32_aeaa_oracle t32_aeab_oracle t32_aeac_oracle t32_aead_oracle t32_aeae_oracle t32_aeroi_oracle t32_aeaf_oracle t32_aeag_oracle t32_awbab_oracle t32_aeah_oracle t32_awbad_oracle t32_aeai_oracle t32_aeaj_oracle t32_aeak_oracle t32_aeal_oracle t32_aeam_oracle t32_gibx_oracle t32_getp_oracle t32_dbgi_oracle t32_info1_oracle t32_info2_oracle t32_info3_oracle t32_info4_oracle t32_pshow_oracle t32_dbg_oracle t32_dbgp_oracle t32_getd_oracle t32_geth_oracle t32_priv_oracle t32_privx_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_fixp_oracle t32_log2_oracle t32_bayer_oracle t32_regapi_oracle t32_libwrap_oracle t32_libst_oracle t32_lcehs_oracle t32_lcecv_oracle t32_lcest_oracle t32_libtr_oracle t32_libms_oracle t32_dnst_oracle t32_libvic_oracle t32_ldcops_oracle t32_libsa_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_sysreg_oracle t32_sensop_oracle t32_ivdc_oracle t32_txcore6_oracle t32_fch_oracle t32_sreg_oracle t32_ivclk_oracle t32_vicstr_oracle t32_fsaov_oracle t32_fsioc_oracle t32_srel_oracle t32_ivmisc_oracle t32_sinp_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_txriscv_oracle t32_txirq_oracle t32_txattr_oracle t32_txcore_oracle t32_txvin_oracle t32_txcsi_oracle t32_txvic_oracle t32_txremove_oracle t32_txsinfo_oracle t32_txioctl_oracle t32_txlink_oracle t32_txmisc_oracle t32_txprobe_oracle t32_txinit_oracle t32_txbin_oracle t32_txtick_oracle t32_txgraph_oracle t32_txframe_oracle t32_txivdc_oracle t32_txfs_oracle t32_txsubdev_oracle t32_txisp_oracle t32_txcprobe_oracle t32_txgctrl_oracle t32_txsctrl_oracle t32_txuio_oracle t32_misc_oracle t32_wdr1_oracle t32_wdr2_oracle t32_fops_oracle t32_wdr3_oracle t32_tuning_oracle t32_aov_oracle t32_wdr4_oracle t32_ldcattr_oracle t32_corefd_oracle t32_kmod_oracle t32_binfile_oracle t32_ctrl_oracle t32_tabcpy_oracle t32_defogw_oracle t32_lsf_oracle t32_creset_oracle t32_treset_oracle t32_vincmd_oracle t32_mipi_oracle t32_vicmd_oracle t32_defogcw_oracle t32_loadpar_oracle t32_lce41l_oracle t32_lce41_oracle t32_defogs_oracle t32_wdrfpga1_oracle t32_wdr8_oracle t32_wdrfpga2_oracle t32_lcev4_oracle t32_lcev4_5_oracle t32_lcev4_4_oracle t32_lcev4_3_oracle t32_lcev4_2_oracle t32_lcev4_1_oracle t32_tmo1_oracle t32_tmo2_oracle t32_tmo2b_oracle t32_tmo3a_oracle t32_tmo3b_oracle t32_tmo3c_oracle t32_tmo4_oracle t32_tmo5a_oracle t32_tmo5b_oracle t32_tmo5c_oracle t32_tmo6a_oracle t32_tmo7a_oracle t32_tmo8a_oracle t32_tmo9a_oracle t32_tmo9b_oracle t32_tmo9c_oracle t32_tmo10a_oracle t32_tmo10b_oracle t32_tmo11a_oracle t32_tmo11b_oracle t32_tmo12a_oracle t32_tmo13a_oracle t32_tmo13b_oracle t32_tmo13c_oracle t32_tmo14_oracle t32_tmo14a_oracle t32_tmo14b_oracle t32_tmo14c_oracle t32_tmo14d_oracle t32_tmo14e_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_fchdq_oracle t32_ivdcc_oracle t32_ivdci_oracle t32_fchio_oracle t32_fchrq_oracle t32_fchqb_oracle t32_fchev_oracle t32_ivdcp_oracle t32_vicio_oracle t32_ssio_oracle t32_ssior_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t32_ldcirq_oracle t32_libmisc_oracle t32_libvicg_oracle t32_libintp_oracle t32_ldcioctl_oracle t32_libset_oracle t32_libreset_oracle t32_libfile_oracle t32_libipc_oracle t32_libstream_oracle t32_libaov_oracle t32_librcfg_oracle t32_libvicp_oracle t32_libcore_oracle t32_librefresh_oracle t32_libvici_oracle t32_libvicf_oracle t32_librestart_oracle t32_libdeinit_oracle t32_libinit_oracle t32_libviccfg_oracle t32_aedein_oracle t32_intpclr_oracle t32_sfraw_oracle t32_swdr_oracle t32_lcetg_oracle t32_lceinit_oracle t32_tmotab_check t32_rdnstab_check t32_aeinit_oracle t32_aemath_oracle t32_aechain_oracle t32_aesns_oracle t32_blkirq_oracle t32_awbinit_oracle t32_awbchain_oracle t32_tmoblk_oracle t32_mscafd_oracle t32_awbtg_oracle t32_clmct_oracle t32_afgsm_oracle t32_lscct_oracle t32_sh1_oracle t32_tpr1_oracle t32_tpr2_oracle t32_tpr3_oracle t32_sh2_oracle t32_sh3_oracle t40_expo_fs_host t31_large_host crosssdk_x1x4_check t33_ldc_lut_1c_check t31_awb_fpga_oracle printf_args_1129_check t41_printf_1139_check t41_wdr_en_host t41_lc_1144_check t31_memopt_1154_check awb_grayworld_host awb_ext_host t40_printf_1146_check ae_speed_guard_host t2x_ae_speed_snapshot_host awb_hold_hygiene_host t23_awb_ct_prior_1136_check t31_ko_libgcc_check flicker_plus_host flicker_plus_oracle check_flicker_plus_1161 gamma_plus_oracle check_gamma_plus_1163 dn_vis_host check_dn_vis_1162 check_ae_plus_review2 ae_speed_apical_host awb_apical_host lifted_delay_slot_check awb_gwfb_t2x_host check_awb_gwfb_t21_t23 dn_vis_mod_host check_dn_vis_t2x dn_vis_apical_host check_dn_vis_7soc t40_pipe_park_1207_host t23_msca_staged_1182_host t40_flip_session_1210_check t41_suspend_all_1213_check t41_msca_irsca_1214_check t40_isp_info_1218_check t41_isp_info_1243_check oracle_fix_1205_check oracle_fix_1205b_check t41_ispmem_1235_check t41_ivdc_1237_check ae_speed_set4_1231_host t41_awb_plus_host check_t41_oimp_plus t41_awb_replay_host t41_antiflick_1259_check t41_vicmdma_1264_check t41_ivdc_reset_1262_check snapraw_timeout_1308_check t23_lift_1315_host t21_lift_1315_check t41_lsc_flip_open_1323_check t32_ydns_thr_1321_check t32_expo_fs_1327_check t32_ae_speed_1335_host t32_ae_speed_1335_check t32_lcemx_1322_check t32_lcev4mx_oracle gamma_plus_apical_host check_gamma_plus_apical_1337 t32_csc_api_1321_check t32_tmo_ev_1332_check t32_awb_plus_1341_host t32_awb_plus_1341_check t32_awbmx_1342_check t32_awbfmx_oracle t32_awbctmx_oracle t32_gamma_plus_1341_host t32_gamma_ev_1341_check t30_sbus_1304_check t32_ae_speed_1351_check t32_ispinfo_1345_check t40_wdr_minmax_1302_check t40_ioctl_enoioctlcmd_1305_check t23_info_show_1298_check t23_ccm_1294_check t32_pf_aec_lock_1352_check t32_antiflick_1355_check antiflick_xsoc_1357_check ae_presets_1358_check faceawb_getters_1359_check ae_presets_xsoc_1360_check t41_tmo_fpga_1268_check t41_link_destroy_1363_host t40_fs_slake_1366_host t21_ccm_z_check t21_ccm_leaf_check t21_lsc_ct_check t21_awb_check t21_ae_hw_check t21_ae_refresh_check t21_ae_param_check t21_af_param_check t21_af_regs_check t21_regw_check t21_submap_check t40_obj_size_1375_check t40_oob_1375b_check t40_oob_1375_oracle t21_oob_1371_check t40_set_fps_1365_check t40_set_fps_1365_oracle t40_bcsh_ev_1383_check t40_bcsh_ev_1383_oracle t40_bcsh_transit_check t40_bcsh_transit_oracle t40_s_ctrl_check t40_s_ctrl_oracle t40_ae_refresh_check t40_ae_refresh_oracle
# Sources that only run on the camera (not built on the host).
TARGET_TESTS := $(basename $(wildcard t41_v4l2_*_test.c)) t41_antiflicker_ioctl_test
TEST_TIMEOUT ?= 600

TESTS += tx_isp_t41_ysp_test
TESTS += tx_isp_t41_switchbin_test
TESTS += tx_isp_t41_tuning_open_test
TESTS += tx_isp_tuning_buf_test
TESTS += tx_isp_t41_devioctl_test
TESTS += tx_isp_t41_vic_bypass_test

tx_isp_t41_vic_bypass_test: tx_isp_t41_vic_bypass_test.c ../driver/t41/tx_isp_t41_vic_bypass.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_devioctl_test: tx_isp_t41_devioctl_test.c ../driver/t41/tx_isp_t41_devioctl.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_tuning_buf_test: tx_isp_tuning_buf_test.c ../driver/include/tx_isp/tx_isp_tuning_buf.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_tuning_open_test: tx_isp_t41_tuning_open_test.c ../driver/t41/tx_isp_t41_tuning_open.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_switchbin_test: tx_isp_t41_switchbin_test.c ../driver/t41/tx_isp_t41_switchbin.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t41_tuning_ctl_test
TESTS += tx_isp_t41_msca_shadow_test
TESTS += tx_isp_t41_msca_start_test
TESTS += tx_isp_t41_msca_ctl_test
TESTS += tx_isp_t41_osd_test
TESTS += tx_isp_t41_isp_extra_test

tx_isp_t41_osd_test: tx_isp_t41_osd_test.c ../driver/t41/tx_isp_t41_osd.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_isp_extra_test: tx_isp_t41_isp_extra_test.c ../driver/t41/tx_isp_t41_isp_extra.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_msca_ctl_test: tx_isp_t41_msca_ctl_test.c ../driver/t41/tx_isp_t41_msca_ctl.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_msca_shadow_test: tx_isp_t41_msca_shadow_test.c ../driver/t41/tx_isp_t41_msca_shadow.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_msca_start_test: tx_isp_t41_msca_start_test.c ../driver/t41/tx_isp_t41_msca_shadow.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_tuning_ctl_test: tx_isp_t41_tuning_ctl_test.c ../driver/t41/tx_isp_t41_tuning_ctl.h ../driver/t41/tx_isp_t41_tmo.h ../driver/t41/tx_isp_t41_ae.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t31_wdr_test tx_isp_t31_wdr_runtime_test
TESTS += tx_isp_t21_open_test
TESTS += tx_isp_t23_tuning_ext_test
TESTS += tx_isp_t23_osd_test

tx_isp_t23_osd_test: tx_isp_t23_osd_test.c ../driver/t23/tx_isp_t23_osd.h ../driver/t23/tx_isp_t23_tuning_ext.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t23_awb_cluster_test
TESTS += tx_isp_t31_autozoom_test
TESTS += tx_isp_t31_af_test
TESTS += tx_isp_t31_framedrop_test
TESTS += tx_isp_t40_ae_api_test
TESTS += tx_isp_t40_ae_step_test
TESTS += tx_isp_t40_osd_slot_test
TESTS += tx_isp_t40_draw_test

tx_isp_t40_draw_test: tx_isp_t40_draw_test.c ../driver/t40/tx_isp_t40_draw.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t40_osd_slot_test: tx_isp_t40_osd_slot_test.c ../driver/t40/tx_isp_t40_osd_slot.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t40_ae_api_test: tx_isp_t40_ae_api_test.c ../driver/t40/tx_isp_t40_ae_api.h
	$(CC) $(CFLAGS) -o $@ $< -lm

# #410 / #412: OEM AE exposure step + allocation on a plant model (sensor 2 / ISP 1-2 frames late)
tx_isp_t40_ae_step_test: tx_isp_t40_ae_step_test.c ../driver/t40/tx_isp_t40_ae_api.h ../driver/t40/tx_isp_t40_ae_target.h
	$(CC) $(CFLAGS) -o $@ $< -lm

tx_isp_t31_framedrop_test: tx_isp_t31_framedrop_test.c ../driver/t31/tx_isp_t31_framedrop.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t31_fcrop_test
TESTS += tx_isp_t31_linetime_test

tx_isp_t31_linetime_test: tx_isp_t31_linetime_test.c ../driver/t31/tx_isp_t31_linetime.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t31_gpio_test

tx_isp_t31_gpio_test: tx_isp_t31_gpio_test.c ../driver/t31/tx_isp_t31_gpio.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t31_fcrop_test: tx_isp_t31_fcrop_test.c ../driver/t31/tx_isp_t31_fcrop.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t23_af_test
TESTS += tx_isp_t23_crumbs_test
TESTS += tx_isp_t23_scratch_test
TESTS += tx_isp_t23_bypass_test
TESTS += tx_isp_t23_mdns_hold_test
TESTS += tx_isp_t20_param_validate_test
TESTS += tx_isp_t32_mem_rcfg_test
TESTS += tx_isp_t32_msca_curve_test
TESTS += tx_isp_t32_lsc_test
TESTS += tx_isp_t33_ldc_test
TESTS += tx_isp_t32_stats_test
TESTS += tx_isp_t32_front_test
TESTS += tx_isp_t32_tisp_test

tx_isp_t32_tisp_test: tx_isp_t32_tisp_test.c t32_trace.h $(wildcard ../driver/t32/tx_isp_t32_*.h)
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_stats_test: tx_isp_t32_stats_test.c ../driver/t32/tx_isp_t32_stats.h ../driver/t32/tx_isp_t32_iq.h ../driver/t32/tx_isp_t32_lsc.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_front_test: tx_isp_t32_front_test.c ../driver/t32/tx_isp_t32_front.h ../driver/t32/tx_isp_t32_iq.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t33_ldc_test: tx_isp_t33_ldc_test.c ../driver/t32/tx_isp_t33_ldc.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_lsc_test: tx_isp_t32_lsc_test.c ../driver/t32/tx_isp_t32_lsc.h ../driver/t32/tx_isp_t32_rcfg.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_msca_curve_test: tx_isp_t32_msca_curve_test.c ../driver/t32/tx_isp_t32_msca_curve.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += tx_isp_t32_vic_test
TESTS += tx_isp_t33_rcfg_test
TESTS += tx_isp_t33_awb_test
TESTS += tx_isp_t33_bst_test
TESTS += tx_isp_t33_rinit_bounds_test

tx_isp_t33_rcfg_test: tx_isp_t33_rcfg_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t33_rinit_bounds_test: tx_isp_t33_rinit_bounds_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t33_awb_test: tx_isp_t33_awb_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t33_bst_test: tx_isp_t33_bst_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<

TESTS += tx_isp_t33_dpcpar_test
tx_isp_t33_dpcpar_test: tx_isp_t33_dpcpar_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -no-pie -o $@ $<

TESTS += tx_isp_t33_lscv_test
tx_isp_t33_lscv_test: tx_isp_t33_lscv_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -no-pie -o $@ $<

TESTS += tx_isp_t33_ae_test

TESTS += tx_isp_t33_osd_test

TESTS += tx_isp_t33_afattr_test
tx_isp_t33_afattr_test: tx_isp_t33_afattr_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<
tx_isp_t33_osd_test: tx_isp_t33_osd_test.c ../driver/t32/tx_isp_t33_osd.h
	$(CC) $(CFLAGS) -o $@ $<
tx_isp_t33_ae_test: tx_isp_t33_ae_test.c $(wildcard ../driver/t32/tx_isp_t3*.h)
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_mem_rcfg_test: tx_isp_t32_mem_rcfg_test.c ../driver/t32/tx_isp_t32_mem.h ../driver/t32/tx_isp_t32_rcfg.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t32_vic_test: tx_isp_t32_vic_test.c ../driver/t32/tx_isp_t32_vic.h ../driver/t32/tx_isp_t32_abi_attr.h ../driver/t32/tx_isp_t32_msca.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += tx_isp_t23_msca_geom_test
TESTS += tx_isp_t23_core_ioctl_test

tx_isp_t23_core_ioctl_test: tx_isp_t23_core_ioctl_test.c ../driver/t23/tx_isp_t23_core_ioctl.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_msca_geom_test: tx_isp_t23_msca_geom_test.c ../driver/t23/tx_isp_t23_msca_geom.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_scratch_test: tx_isp_t23_scratch_test.c ../driver/t23/tx_isp_t23_scratch.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_bypass_test: tx_isp_t23_bypass_test.c ../driver/t23/tx_isp_t23_bypass.h
	$(CC) $(CFLAGS) -o $@ $<

# T23 module parameters in their own storage, MSCA flip waits for a pending update (Lu-Fi/openimp#770, #787)
t23_lost_words_check:
	python3 ./check_t23_lost_words.py ../driver/t23

t23_param_own_check:
	sh ./check_t23_param_own.sh ../driver/t23
	sh ./check_t23_ae_max_route.sh ../driver/t23
	sh ./check_t23_qc3_1123.sh ../driver/t23
	sh ./check_t33_streamon_wait.sh ../driver/t32
	sh ./check_t23_framedrop_wrap.sh ../driver/t23
	sh ./check_t23_ivdc_irq.sh ../driver/t23
	sh ./check_t23_isp_block_reset.sh ../driver/t23
	sh ./check_t23_ivdc_ring.sh ../driver/t23
	sh ./check_t23_ivdc_proc.sh ../driver/t23
	sh ./check_t23_ae_fs_expo.sh ../driver/t23
	sh ./check_t31_ae_fs_expo.sh ../driver/t31
	sh ./check_t31_ae_it_pin.sh ../driver/t31
	sh ./check_t31_raw_stamp_888.sh ../driver/t31
	sh ./check_t31_raw_stamp_888.sh ../driver/t31 --mutate
	sh ./check_v4l2_exp_limit_1099.sh ../driver
	sh ./check_v4l2_exp_limit_1099.sh ../driver --mutate
	sh ./check_t31_ae_comp_hold.sh ../driver/t31
	sh ./check_t23_ae_it_max.sh ../driver/t23
	sh ./check_t41_rawinject_noprealloc.sh ../driver/t41
	sh ./check_t23_adr_ring.sh ../driver/t23
	sh ./check_t23_awb_ccm_gates.sh ../driver/t23
	sh ./check_t23_lsc_ct_judge.sh ../driver/t23
	sh ./check_t21_crop_scaler_attr.sh ../driver/t21
	sh ./check_t21_t23_printf_args.sh --mutate ..
	sh ./check_t23_sensor_ioctl.sh --mutate ../driver/t23
	sh ./check_t21_t23_jalr.sh --mutate ..
	sh ./check_t40_t30_jalr.sh --mutate .. ./check_t23_isp_fs.sh ../driver/t23
	sh ./check_t23_ae_session_init.sh ../driver/t23
	sh ./check_t23_749_session_clear.sh --mutate ../driver/t23
	sh ./check_t23_sensor_session_reinit.sh ../driver/t23
	sh ./check_t23_af_hw_param.sh ../driver/t23
	sh ./check_t23_tparams_slots.sh ../driver/t23
	sh ./check_919_lows.sh ../driver

# T23 bypass graph VIC bank ring: mutation check (Lu-Fi/openimp#129)
t23_bypass_host:
	sh ./t23_bypass_host.sh

# T23 AWB luminance threshold 0xb038 per AWB interrupt vs the vendor (MIPS emulator, needs T23_OEM_KO + T23_OBJ, else SKIP; #231)
t23_awb_lum_oracle:
	./t23_awb_lum_oracle.sh

# T23 vendor frame path lifts (openimp #1173) vs the vendor ko with channel-state specs (needs T23_VFP_KO + T23_VFP_OBJ, else SKIP)
t23_vfp_oracle:
	./t23_vfp_oracle.sh
# T23 s_ctrl image controls (openimp #1294): static guard always; Unicorn vs the vendor ko with T23_VFP_KO + T23_VFP_OBJ, else SKIP
t23_sctrl_1294_oracle:
	./t23_sctrl_1294_oracle.sh


t23_zrt_oracle:
	./t23_zrt_oracle.sh

# T31 defog tables from the tuning bank vs the vendor refresh (static always; Unicorn needs T31_OEM_KO + T31_TUNING_BINS, else SKIP)
t31_defog_bank_host:
	./t31_defog_bank_host.sh

# openimp #1125: stock T31 AWB frame chain vs ours (static part always, Unicorn oracle with T31_OEM_KO / T31_TUNING_BINS / T31_KCC)
t31_awb_fpga_oracle:
	./t31_awb_fpga_oracle.sh

tx_isp_t20_param_validate_test: tx_isp_t20_param_validate_test.c ../driver/t20/sdk/source/apical-isp/tx-isp-param-validate.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_mdns_hold_test: tx_isp_t23_mdns_hold_test.c ../driver/t23/tx_isp_t23_mdns_hold.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_crumbs_test: tx_isp_t23_crumbs_test.c ../driver/t23/tx_isp_t23_crumbs.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_af_test: tx_isp_t23_af_test.c ../driver/t23/tx_isp_t23_af.h ../driver/t31/tx_isp_t31_af.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t31_af_test: tx_isp_t31_af_test.c ../driver/t31/tx_isp_t31_af.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t31_autozoom_test: tx_isp_t31_autozoom_test.c ../driver/t31/tx_isp_t31_autozoom.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_tuning_ext_test: tx_isp_t23_tuning_ext_test.c ../driver/t23/tx_isp_t23_tuning_ext.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t23_awb_cluster_test: tx_isp_t23_awb_cluster_test.c ../driver/t23/tx_isp_t23_awb_cluster.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t21_open_test: tx_isp_t21_open_test.c ../driver/t21/tx_isp_t21_open.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t31_wdr_test: tx_isp_t31_wdr_test.c ../driver/t31/tx_isp_t31_wdr.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t31_wdr_runtime_test: tx_isp_t31_wdr_runtime_test.c t31_wdr_fixture.h t31_wdr_oracle_expected.h \
	../driver/t31/tx_isp_t31_wdr_runtime.inc ../driver/t31/tx_isp_t31_wdr_params.inc \
	../driver/t31/tx_isp_t31_wdr_control.h ../driver/t31/tx_isp_t31_wdr_math.h ../driver/t31/tx_isp_t31_wdr.h
	$(CC) $(CFLAGS) -o $@ $<
TESTS += tx_isp_t41_cdns_test
TESTS += tx_isp_t41_mdns_test
TESTS += tx_isp_t41_lce_test
TESTS += tx_isp_t41_adr_test
TESTS += tx_isp_t41_lsc_test
TESTS += tx_isp_t41_lsc_runtime_test
TESTS += tx_isp_t41_awb_stats_test
TESTS += tx_isp_t41_awb_long_test
TESTS += tx_isp_t41_awb_detect_test
TESTS += tx_isp_t41_awb_frame_test
TESTS += tx_isp_t41_awb_control_test
TESTS += tx_isp_t41_awb_runtime_test
tx_isp_t41_awb_runtime_test: tx_isp_t41_awb_runtime_test.c ../driver/t41/tx_isp_t41_awb_runtime.inc ../driver/t41/tx_isp_t41_awb_frame.h ../driver/t41/tx_isp_t41_awb_control.h ../driver/t41/tx_isp_t41_awb.h ../driver/t41/tx_isp_t41_awb_detect.h ../driver/t41/tx_isp_t41_awb_cluster.h ../driver/t41/tx_isp_t41_awb_gray.h ../driver/t41/tx_isp_t41_awb_long.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_special.h ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_awb_ct.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -no-pie -o $@ $<

tx_isp_t41_awb_frame_test: ../driver/t41/tx_isp_t41_awb_frame.h ../driver/t41/tx_isp_t41_awb_control.h ../driver/t41/tx_isp_t41_awb.h
tx_isp_t41_awb_control_test: tx_isp_t41_awb_control_test.c t41_awb_control_oracle_check.c ../driver/t41/tx_isp_t41_awb_control.h ../driver/t41/tx_isp_t41_awb.h ../driver/t41/tx_isp_t41_awb_gray.h ../driver/t41/tx_isp_t41_awb_ct.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_frame_test: tx_isp_t41_awb_frame_test.c t41_awb_frame_oracle_check.c ../driver/t41/tx_isp_t41_awb_long.h ../driver/t41/tx_isp_t41_awb_special.h ../driver/t41/tx_isp_t41_awb_detect.h ../driver/t41/tx_isp_t41_awb_cluster.h ../driver/t41/tx_isp_t41_awb_gray.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_awb_ct.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_detect_test: tx_isp_t41_awb_detect_test.c t41_awb_detect_oracle_check.c ../driver/t41/tx_isp_t41_awb_detect.h ../driver/t41/tx_isp_t41_awb_cluster.h ../driver/t41/tx_isp_t41_awb_gray.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_awb_ct.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_long_test: tx_isp_t41_awb_long_test.c ../driver/t41/tx_isp_t41_awb_long.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_stats_test: ../driver/t41/tx_isp_t41_awb_gray.h

tx_isp_t41_awb_stats_test: tx_isp_t41_awb_stats_test.c ../driver/t41/tx_isp_t41_awb_stats.h ../driver/t41/tx_isp_t41_awb_prior.h ../driver/t41/tx_isp_t41_awb_special.h ../driver/t41/tx_isp_t41_awb_ct.h ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_lsc_runtime_test: tx_isp_t41_lsc_runtime_test.c ../driver/t41/tx_isp_t41_lsc_runtime.inc ../driver/t41/tx_isp_t41_lsc.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -no-pie -o $@ $<

tx_isp_t41_lsc_test: tx_isp_t41_lsc_test.c ../driver/t41/tx_isp_t41_lsc.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_adr_test: tx_isp_t41_adr_test.c ../driver/t41/tx_isp_t41_adr.h ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_lce_test: tx_isp_t41_lce_test.c ../driver/t41/tx_isp_t41_lce.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_mdns_test: tx_isp_t41_mdns_test.c ../driver/t41/tx_isp_t41_mdns.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_cdns_test: tx_isp_t41_cdns_test.c ../driver/t41/tx_isp_t41_cdns.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_ysp_test: tx_isp_t41_ysp_test.c ../driver/t41/tx_isp_t41_ysp.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += tx_isp_t41_modctl_test tx_isp_t41_drc_ratio_test tx_isp_t41_dpc_ratio_test tx_isp_t41_csc_ctl_test tx_isp_t41_ccm_manual_test tx_isp_t41_gamma_ctl_test tx_isp_t41_gib_test tx_isp_t41_awb_gain_test tx_isp_t41_sensor_gain_test tx_isp_t41_gamma_test tx_isp_t41_dpc_test tx_isp_t41_dmsc_test tx_isp_t41_sdns_test tx_isp_t41_ydns_test

tx_isp_t41_ydns_test: tx_isp_t41_ydns_test.c ../driver/t41/tx_isp_t41_ydns.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_sdns_test: tx_isp_t41_sdns_test.c ../driver/t41/tx_isp_t41_sdns.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_dmsc_test: tx_isp_t41_dmsc_test.c ../driver/t41/tx_isp_t41_dmsc.h ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_dpc_test: tx_isp_t41_dpc_test.c ../driver/t41/tx_isp_t41_dpc.h ../driver/t41/tx_isp_t41_tmo.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_gamma_test: tx_isp_t41_gamma_test.c ../driver/t41/tx_isp_t41_gamma.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_sensor_gain_test: tx_isp_t41_sensor_gain_test.c ../driver/t41/tx_isp_t41_sensor_gain.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_gain_test: tx_isp_t41_awb_gain_test.c ../driver/t41/tx_isp_t41_awb_gain.h ../driver/t41/tx_isp_t41_ae.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_gib_test: tx_isp_t41_gib_test.c ../driver/t41/tx_isp_t41_gib.h
	$(CC) $(CFLAGS) -o $@ $<

# T41 AF block (#179): header vs OEM decompile oracle
TESTS += tx_isp_t41_af_test
tx_isp_t41_af_test: tx_isp_t41_af_test.c ../driver/t41/tx_isp_t41_af.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_color_route_test: tx_isp_t41_color_route_test.c ../driver/t41/tx_isp_t41_exposure.c ../driver/t41/tx_isp_t41_exposure.h ../driver/include/tx_isp/tx_isp_top.h
	$(CC) $(CFLAGS) -o $@ $< ../driver/t41/tx_isp_t41_exposure.c

TESTS += tx_isp_math_test tx_isp_modulation_test tx_isp_daynight_test tx_isp_awb_mesh_test tx_isp_t41_tmo_test tx_isp_t41_awb_test tx_isp_t41_tmo_map_test tx_isp_t41_ccm_test tx_isp_t41_bcsh_test tx_isp_t41_ae_test tx_isp_t41_color_route_test \
	tx_isp_subdev_abi_test tx_isp_subdev_test \
	tx_isp_remote_event_test \
	tx_isp_state_test \
	tx_isp_sinfo_abi_test \
	tx_isp_sensor_format_test \
	tx_isp_reg_profile_test \
	tx_isp_callback_plan_test tx_isp_tuning_abi_test \
	tx_isp_frame_abi_test tx_isp_frame_channel_test \
	tx_isp_frame_format_test \
		tx_isp_frame_layout_test \
		tx_isp_video_queue_test \
		tx_isp_region_allocator_test \
	tx_isp_exposure_test tx_isp_t31_adr_test tx_isp_t31_mdns_test \
	tx_isp_t31_sensor_policy_test \
	tx_isp_scaler_test tx_isp_t41_capture_gate_test

tx_isp_t41_capture_gate_test: tx_isp_t41_capture_gate_test.c \
		../driver/t41/tx_isp_t41_capture_gate.c \
		../driver/t41/tx_isp_t41_capture_gate.h
	$(CC) $(CFLAGS) -pthread -o $@ $< ../driver/t41/tx_isp_t41_capture_gate.c

tx_isp_t31_mdns_test: tx_isp_t31_mdns_test.c \
		../driver/t31/tx_isp_t31_mdns.c \
		../driver/t31/tx_isp_t31_mdns.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_t31_mdns_test.c ../driver/t31/tx_isp_t31_mdns.c

tx_isp_t31_sensor_policy_test: tx_isp_t31_sensor_policy_test.c \
		../driver/t31/tx_isp_t31_sensor_policy.c \
		../driver/t31/tx_isp_t31_sensor_policy.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_t31_sensor_policy_test.c \
		../driver/t31/tx_isp_t31_sensor_policy.c

tx_isp_math_test: tx_isp_math_test.c ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_t41_tmo_test: tx_isp_t41_tmo_test.c ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_gamma_ctl_test: tx_isp_t41_gamma_ctl_test.c ../driver/t41/tx_isp_t41_gamma_ctl.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_csc_ctl_test: tx_isp_t41_csc_ctl_test.c ../driver/t41/tx_isp_t41_csc_ctl.h ../driver/t41/tx_isp_t41_ccm.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_ccm_manual_test: tx_isp_t41_ccm_manual_test.c ../driver/t41/tx_isp_t41_ccm_manual.h ../driver/t41/tx_isp_t41_ccm.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_dpc_ratio_test: tx_isp_t41_dpc_ratio_test.c ../driver/t41/tx_isp_t41_dpc_ratio.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_drc_ratio_test: tx_isp_t41_drc_ratio_test.c ../driver/t41/tx_isp_t41_drc_ratio.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_modctl_test: tx_isp_t41_modctl_test.c ../driver/t41/tx_isp_t41_modctl.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_ccm_test: tx_isp_t41_ccm_test.c ../driver/t41/tx_isp_t41_ccm.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += tx_isp_t41_hvflip_test
tx_isp_t41_hvflip_test: tx_isp_t41_hvflip_test.c ../driver/t41/tx_isp_t41_hvflip.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_bcsh_test: tx_isp_t41_bcsh_test.c ../driver/t41/tx_isp_t41_bcsh.h ../driver/t41/tx_isp_t41_ccm.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_ae_test: tx_isp_t41_ae_test.c ../driver/t41/tx_isp_t41_ae.h ../driver/t41/tx_isp_t41_ae_alloc.h ../driver/t41/tx_isp_t41_tmo.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_tmo_map_test: tx_isp_t41_tmo_map_test.c ../driver/t41/tx_isp_t41_tmo_map.h \
		../driver/t41/tx_isp_t41_tmo.h ../driver/t41/tx_isp_t41_tmo_kernels.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_t41_awb_test: tx_isp_t41_awb_test.c ../driver/t41/tx_isp_t41_awb.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $<

tx_isp_awb_mesh_test: tx_isp_awb_mesh_test.c ../driver/common/tx_isp_awb_mesh.c \
		../driver/include/tx_isp/tx_isp_awb_mesh.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_awb_mesh_test.c ../driver/common/tx_isp_awb_mesh.c

tx_isp_modulation_test: tx_isp_modulation_test.c \
		../driver/include/tx_isp/tx_isp_modulation.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_daynight_test: tx_isp_daynight_test.c \
		../driver/common/tx_isp_daynight.c \
		../driver/include/tx_isp/tx_isp_daynight.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_daynight_test.c ../driver/common/tx_isp_daynight.c

tx_isp_subdev_abi_test: tx_isp_subdev_abi_test.c \
		../driver/common/tx_isp_subdev.c \
		../driver/include/tx_isp/tx_isp_subdev_abi.h \
		../driver/include/tx_isp/tx_isp_subdev.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_subdev_abi_test.c ../driver/common/tx_isp_subdev.c

tx_isp_subdev_test: tx_isp_subdev_test.c \
		../driver/common/tx_isp_subdev.c \
		../driver/include/tx_isp/tx_isp_subdev.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_subdev_test.c ../driver/common/tx_isp_subdev.c

tx_isp_remote_event_test: tx_isp_remote_event_test.c \
		../driver/common/tx_isp_remote_event.c \
		../driver/include/tx_isp/tx_isp_remote_event.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_remote_event_test.c ../driver/common/tx_isp_remote_event.c

tx_isp_state_test: tx_isp_state_test.c \
		../driver/common/tx_isp_state.c \
		../driver/include/tx_isp/tx_isp_state.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_state_test.c ../driver/common/tx_isp_state.c

tx_isp_sinfo_abi_test: tx_isp_sinfo_abi_test.c \
		../driver/include/tx_isp/tx_isp_sinfo.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_sensor_format_test: tx_isp_sensor_format_test.c \
		../driver/include/tx_isp/tx_isp_sensor_format.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_reg_profile_test: tx_isp_reg_profile_test.c \
		../driver/common/tx_isp_reg_profile.c \
		../driver/include/tx_isp/tx_isp_reg_profile.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_reg_profile_test.c ../driver/common/tx_isp_reg_profile.c

tx_isp_callback_plan_test: tx_isp_callback_plan_test.c \
		../driver/common/tx_isp_callback_plan.c \
		../driver/include/tx_isp/tx_isp_callback_plan.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_callback_plan_test.c ../driver/common/tx_isp_callback_plan.c

tx_isp_tuning_abi_test: tx_isp_tuning_abi_test.c \
		../driver/common/tx_isp_tuning_abi.c \
		../driver/include/tx_isp/tx_isp_tuning_abi.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_tuning_abi_test.c ../driver/common/tx_isp_tuning_abi.c

tx_isp_frame_abi_test: tx_isp_frame_abi_test.c \
		../driver/include/tx_isp/tx_isp_frame_abi.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_frame_channel_test: tx_isp_frame_channel_test.c \
		../driver/include/tx_isp/tx_isp_frame_channel.h \
		../driver/include/tx_isp/tx_isp_frame_abi.h \
		../driver/include/tx_isp/tx_isp_frame_format.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_frame_format_test: tx_isp_frame_format_test.c \
		../driver/include/tx_isp/tx_isp_frame_format.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<

tx_isp_frame_layout_test: tx_isp_frame_layout_test.c \
		../driver/common/tx_isp_frame_layout.c \
		../driver/include/tx_isp/tx_isp_frame_layout.h \
		../driver/include/tx_isp/tx_isp_frame_abi.h \
		../driver/include/tx_isp/tx_isp_frame_format.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_frame_layout_test.c ../driver/common/tx_isp_frame_layout.c

tx_isp_video_queue_test: tx_isp_video_queue_test.c \
		../driver/common/tx_isp_video_queue.c \
		../driver/include/tx_isp/tx_isp_video_queue.h \
		../driver/include/tx_isp/tx_isp_frame_channel.h \
		../driver/include/tx_isp/tx_isp_frame_abi.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_video_queue_test.c ../driver/common/tx_isp_video_queue.c

tx_isp_region_allocator_test: tx_isp_region_allocator_test.c \
		../driver/common/tx_isp_region_allocator.c \
		../driver/include/tx_isp/tx_isp_region_allocator.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_region_allocator_test.c \
		../driver/common/tx_isp_region_allocator.c

tx_isp_exposure_test: tx_isp_exposure_test.c \
		../driver/t31/tx_isp_t31_exposure.c \
		../driver/t31/tx_isp_t31_exposure.h \
		../driver/common/tx_isp_exposure.c \
		../driver/include/tx_isp/tx_isp_exposure.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_exposure_test.c ../driver/common/tx_isp_exposure.c \
		../driver/t31/tx_isp_t31_exposure.c

tx_isp_t31_adr_test: tx_isp_t31_adr_test.c \
		../driver/t31/tx_isp_t31_adr.c \
		../driver/t31/tx_isp_t31_adr.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_t31_adr_test.c ../driver/t31/tx_isp_t31_adr.c

tx_isp_scaler_test: tx_isp_scaler_test.c \
		../driver/t23/tx_isp_t23_scaler.c \
		../driver/t23/tx_isp_t23_scaler.h \
		../driver/t41/tx_isp_t41_scaler.c \
		../driver/t41/tx_isp_t41_scaler.h \
		../driver/common/tx_isp_scaler.c \
		../driver/include/tx_isp/tx_isp_scaler.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ \
		tx_isp_scaler_test.c ../driver/common/tx_isp_scaler.c \
		../driver/t23/tx_isp_t23_scaler.c \
		../driver/t41/tx_isp_t41_scaler.c

TESTS += tx_isp_isr_enable_test

tx_isp_isr_enable_test: tx_isp_isr_enable_test.c ../driver/common/tx_isp_isr_enable.h
	$(CC) $(CFLAGS) -I../driver/common -o $@ $<

TESTS += tx_isp_csc_test

tx_isp_csc_test: tx_isp_csc_test.c ../driver/common/tx_isp_csc.h
	$(CC) $(CFLAGS) -I../driver/common -o $@ $<

TESTS += scene_colorfx_host_test

scene_colorfx_host_test: scene_colorfx_host_test.c ../driver/common/tx_isp_scene_colorfx.h
	$(CC) $(CFLAGS) -I../driver/common -o $@ $<

TESTS += t31_sharpness_host_test

t31_sharpness_host_test: t31_sharpness_host_test.c ../driver/t31/tx_isp_t31_sharpness.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t21_sepia_host_test

t21_sepia_host_test: t21_sepia_host_test.c ../driver/t21/tx_isp_t21_tuning_ctl.h ../driver/common/tx_isp_csc.h
	$(CC) $(CFLAGS) -Wno-unused-variable -I../driver/common -o $@ $<

TESTS += t30_stab_host_test

TESTS += t30_gctrl_host_test

t30_gctrl_host_test: t30_gctrl_host_test.c ../driver/t30/tx_isp_t30_gctrl.h
	$(CC) $(CFLAGS) -o $@ $<

t30_stab_host_test: t30_stab_host_test.c ../driver/t30/tx_isp_t30_stab.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_fmt5c_host_test

t30_fmt5c_host_test: t30_fmt5c_host_test.c ../driver/t30/tx_isp_t30_fmt5c.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_tuning_ctl_host_test

t30_tuning_ctl_host_test: t30_tuning_ctl_host_test.c ../driver/t30/tx_isp_t30_tuning_math.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_ae_manual_host_test

t30_ae_manual_host_test: t30_ae_manual_host_test.c ../driver/t30/tx_isp_t30_ae_manual.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_ae_gain_host_test

t30_ae_gain_host_test: t30_ae_gain_host_test.c t30_ae_item16_oracle.h ../driver/t30/tx_isp_t30_ae_manual.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_fps_cnt_host_test

t30_fps_cnt_host_test: t30_fps_cnt_host_test.c ../driver/t30/tx_isp_t30_fps_cnt.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_temper_host_test

t30_temper_host_test: t30_temper_host_test.c ../driver/t30/tx_isp_t30_temper.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_awb_preset_host_test

t30_awb_preset_host_test: t30_awb_preset_host_test.c t30_awb_mode_oracle.h ../driver/t30/tx_isp_t30_awb_preset.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t30_system_item_host_test

t30_system_item_host_test: t30_system_item_host_test.c ../driver/t30/tx_isp_t30_system_item.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t20_expr_time_host_test
TESTS += t20_fifo_467_host_test

t20_fifo_467_host_test: t20_fifo_467_host_test.c ../driver/t20/sdk/source/tx-isp-t2x-fifo.h t20_fifo_shim/linux/list.h
	$(CC) $(CFLAGS) -Wno-unused-function -It20_fifo_shim -o $@ $<


t20_expr_time_host_test: t20_expr_time_host_test.c ../driver/t20/sdk/tx-isp-expr-time.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t21_it_block_host_test

t21_it_block_host_test: t21_it_block_host_test.c ../driver/t21/tx_isp_t21_tuning_ctl.h ../driver/common/tx_isp_csc.h
	$(CC) $(CFLAGS) -Wno-unused-variable -Wno-unused-function -I../driver/common -o $@ $<

TESTS += t21_night_reinit_host_test

t21_night_reinit_host_test: t21_night_reinit_host_test.c ../driver/t21/tx_isp_t21_recovered.c
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t21_ae_comp_host_test

t21_ae_comp_host_test: t21_ae_comp_host_test.c ../driver/t21/tx_isp_t21_ae_comp.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += sinfo_vendor_host_test

sinfo_vendor_host_test: sinfo_vendor_host_test.c ../driver/common/tx_isp_sinfo_vendor.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t31_ae_step_host_test

t31_ae_step_host_test: t31_ae_step_host_test.c ../driver/t31/tx_isp_t31_ae_step.h
	$(CC) $(CFLAGS) -o $@ $<

TESTS += t20_ae_max_host_test

t20_ae_max_host_test: t20_ae_max_host_test.c ../driver/t20/tx_isp_t20_ae_max.h ../driver/include/tx_isp/tx_isp_math.h
	$(CC) $(CFLAGS) -o $@ $< -lm

TESTS += t31_awb_simd_host_test

# the detection code is taken from the real driver source, not copied
t31_awb_defs.inc: ../driver/t31/tx_isp_tuning.c
	sed -n '/T31_AWB_HOST_DEFS_BEGIN/,/T31_AWB_HOST_DEFS_END/p' $< > $@

t31_awb_region.inc: ../driver/t31/tx_isp_tuning.c
	{ sed -n '/^static uint32_t ISPAWBInterpolation1/,/^static uint32_t __maybe_unused awb_ratio_u8/p' $< | sed '$$d'; \
	  sed -n '/^\/\* OEM func_zone_ct_weight/,/T31_AWB_HOST_END/p' $< ; } > $@

t31_awb_simd_host_test: t31_awb_simd_host_test.c t31_awb_defs.inc t31_awb_region.inc ../driver/t31/tx_isp_t31_awb_simd.h
	$(CC) $(CFLAGS) -O2 -Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable -o $@ $<

all: $(TESTS)

# "all check: foo_test" (old style, e.g. on older branches) still works:
# such prerequisites of check are run as well.
CHECK_TESTS = $(sort $(TESTS) $(filter %_test,$^))

check:
	@$(MAKE) --no-print-directory -k $(CHECK_TESTS) >/dev/null 2>&1; \
	to=; command -v timeout >/dev/null && to="timeout $(TEST_TIMEOUT)"; \
	pass=; fail=; \
	for t in $(CHECK_TESTS); do \
		if ! $(MAKE) --no-print-directory -q $$t 2>/dev/null; then \
			echo "=== $$t: BUILD FAILED"; \
			$(MAKE) --no-print-directory $$t 2>&1 | tail -n 20; \
			fail="$$fail $$t(build)"; continue; \
		fi; \
		echo "=== $$t"; \
		$$to ./$$t; rc=$$?; \
		if [ $$rc -eq 0 ]; then pass="$$pass $$t"; \
		else echo "=== $$t: FAILED rc=$$rc"; fail="$$fail $$t(rc=$$rc)"; fi; \
	done; \
	skip=; so=$$(mktemp); \
	for c in $(CHECK_TARGETS); do \
		echo "=== $$c"; \
		if $(MAKE) --no-print-directory $$c >$$so 2>&1; then pass="$$pass $$c"; cat $$so; \
		else cat $$so; echo "=== $$c: FAILED"; fail="$$fail $$c"; fi; \
		if grep -q ': SKIP (' $$so; then skip="$$skip $$c"; fi; \
	done; rm -f $$so; \
	for f in *_test.c; do \
		b=$${f%.c}; \
		case " $(CHECK_TESTS) $(TARGET_TESTS) " in *" $$b "*) ;; \
		*) echo "=== $$b: NOT REGISTERED (add TESTS += $$b)"; \
		   fail="$$fail $$b(unregistered)";; esac; \
	done; \
	np=$$(echo $$pass | wc -w); nf=$$(echo $$fail | wc -w); \
	echo; echo "==== check summary: $$np passed, $$nf failed"; \
	echo "passed:$$pass" | fold -s -w 100; \
	ns=$$(echo $$skip | wc -w); \
	if [ $$ns -ne 0 ]; then \
		echo; echo "!!!! $$ns oracles SKIPPED (set T40_OEM_KO/T40_CC, T40_TUNING_BIN; they count as passed above but did NOT run):"; \
		echo "skipped:$$skip" | fold -s -w 100; \
		echo "!!!! run them with: make -C tests check-oracles (see tests/README.oracles.md)"; \
	fi; \
	if [ $$nf -ne 0 ]; then echo "FAILED:$$fail" | fold -s -w 100; exit 1; fi

# The Unicorn / vendor-data oracles.  They SKIP (exit 0) in a plain `make check` when the vendor inputs are not
# configured; here a SKIP is a failure, so a green `check-oracles` means every oracle really ran.
# Inputs (see README.oracles.md): T40_OEM_KO, T40_CC, T40_TUNING_BIN, T40_OEM_DATA.
ORACLES := t23_vfp_oracle t23_sctrl_1294_oracle t23_zrt_oracle t40_wdr_interplate_oracle t31_awb_fpga_oracle t30_lift_oracle t32_binoracle_mscafifo t32_binoracle_sharp t32_binoracle_modctl t32_binoracle_lcetcs t32_binoracle_bcshapi t32_binoracle_lscmf t32_binoracle_ldcdma t33_binoracle_lscmf t33_lcepf_host t33_binoracle_leaf t33_binoracle_afalgo t33_binoracle_blocks t33_binoracle_lceev t33_binoracle_mdnspar t33_binoracle_dnspar t33_binoracle_bcshsw t33_binoracle_bcshct t33_binoracle_bcshlist t33_binoracle_clmct t33_binoracle_ctup t33_binoracle_gammaev t10_binoracle_helpers t10_binoracle_disfilt t10_binoracle_api t10_binoracle_fix631 t10_binoracle_system t10_binoracle_apictx t10_binoracle_p539a t10_binoracle_p539b t10_binoracle_p539c t10_binoracle_p539d t10_binoracle_p539e t10_binoracle_p539f t10_binoracle_gen10 t10_binoracle_gen20 t31_binoracle_ctev t31_binoracle_bcshtr t31_binoracle_intp t31_binoracle_ccm t31_binoracle_bcshup t31_binoracle_bcshlut t31_binoracle_adralgo t31_binoracle_fixpt t40_clm_host t40_bcsh_dn_host t40_ccm_conv_host t40_ccm_chain_host t40_ct_chain_host t40_dmsc_chain_host t40_mdns_chain_host t40_ysp_chain_host t40_ydns_host t40_gib_host t40_lsc_host t40_blc_host t40_vawb_oracle t40_ae_leaf_host t40_wdr_log2_host t40_gamma_ev_host t40_ae_target_host t31_defog_bank_host t23_awb_lum_oracle t30_core_slake_oracle t32_ccm_oracle t32_ccmx_oracle t32_ccmd_oracle t32_top_oracle t32_topx_oracle t32_iq_oracle t32_csc_oracle t32_cscx_oracle t32_csccr_oracle t32_csccrx_oracle t32_gib_oracle t32_gibf_oracle t32_dpc_oracle t32_dpcx_oracle t32_dpcp_oracle t32_dpcf_oracle t32_ydns_oracle t32_ydnsp_oracle t32_ydnsf_oracle t32_cdns_oracle t32_cdnsp_oracle t32_cdnsf_oracle t32_sdns_oracle t32_defog_oracle t32_ldc_oracle t32_af_oracle t32_rdns_oracle t32_decmp_oracle t32_gsm_oracle t32_sdnsp_oracle t32_sdnsf_oracle t32_dmsc_oracle t32_dmscp_oracle t32_dmscf_oracle t32_gamma_oracle t32_gammax_oracle t32_gammad_oracle t32_clm_oracle t32_clmp_oracle t32_clmf_oracle t32_ysp_oracle t32_yspp_oracle t32_yspf_oracle t32_bcsh_oracle t32_bcshx_oracle t32_bcshd_oracle t32_mdns_oracle t32_mdnsx_oracle t32_mdnsf_oracle t32_msca_oracle t32_mscaq_oracle t32_mscap_oracle t32_mscao_oracle t32_mscan_oracle t32_mscam_oracle t32_mscal_oracle t32_mscak_oracle t32_mscaj_oracle t32_mscai_oracle t32_mscah_oracle t32_mscag_oracle t32_mscaf_oracle t32_mscae_oracle t32_mscad_oracle t32_mscac_oracle t32_awb_oracle t32_awbin_oracle t32_awbac_oracle t32_awbi_oracle t32_ae_oracle t32_aeu_oracle t32_aef_oracle t32_aev3_oracle t32_aev2_oracle t32_aev_oracle t32_aew_oracle t32_aes_oracle t32_aee_oracle t32_aeb_oracle t32_lsc_oracle t32_lscx_oracle t32_lscd_oracle t32_ccmf_oracle t32_gammaf_oracle t32_bcshf_oracle t32_mxu2 t32_lce_oracle t32_lcet_oracle t32_lcet41_oracle t32_lcet41_5_oracle t32_lcet41_4_oracle t32_lcet41_3_oracle t32_lcet41_2_oracle t32_lcet41_1_oracle t32_lces9_oracle t32_lces8_oracle t32_lces7_oracle t32_lces6_oracle t32_lces5_oracle t32_lces4_oracle t32_lces3_oracle t32_lces2_oracle t32_lces_oracle t32_lceh_oracle t32_awbg_oracle t32_awbs_oracle t32_awbl_oracle t32_awbp_oracle t32_awbm_oracle t32_awbi_oracle t32_awbt_oracle t32_awbw_oracle t32_awbd_oracle t32_awbz_oracle t32_awbr_oracle t32_awbn_oracle t32_awbc_oracle t32_awbf_oracle t32_awbk_oracle t32_awbq_oracle t32_awbv_oracle t32_awbx_oracle t32_awby_oracle t32_awbu_oracle t32_awbe_oracle t32_awbh_oracle t32_awbj_oracle t32_awbo_oracle t32_awba_oracle t32_awbb_oracle t32_awb2_oracle t32_awbct_oracle t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_awbaa_oracle t32_aeaa_oracle t32_aeab_oracle t32_aeac_oracle t32_aead_oracle t32_aeae_oracle t32_aeroi_oracle t32_aeaf_oracle t32_aeag_oracle t32_awbab_oracle t32_aeah_oracle t32_awbad_oracle t32_aeai_oracle t32_aeaj_oracle t32_aeak_oracle t32_aeal_oracle t32_aeam_oracle t32_gibx_oracle t32_getp_oracle t32_dbgi_oracle t32_info1_oracle t32_info2_oracle t32_info3_oracle t32_info4_oracle t32_pshow_oracle t32_dbg_oracle t32_dbgp_oracle t32_getd_oracle t32_geth_oracle t32_priv_oracle t32_privx_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_fixp_oracle t32_log2_oracle t32_bayer_oracle t32_regapi_oracle t32_libwrap_oracle t32_libst_oracle t32_lcehs_oracle t32_lcecv_oracle t32_lcest_oracle t32_libtr_oracle t32_libms_oracle t32_dnst_oracle t32_libvic_oracle t32_ldcops_oracle t32_libsa_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_sysreg_oracle t32_sensop_oracle t32_ivdc_oracle t32_txcore6_oracle t32_fch_oracle t32_sreg_oracle t32_ivclk_oracle t32_vicstr_oracle t32_fsaov_oracle t32_fsioc_oracle t32_srel_oracle t32_ivmisc_oracle t32_sinp_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_txriscv_oracle t32_txirq_oracle t32_txattr_oracle t32_txcore_oracle t32_txvin_oracle t32_txcsi_oracle t32_txvic_oracle t32_txremove_oracle t32_txsinfo_oracle t32_txioctl_oracle t32_txlink_oracle t32_txmisc_oracle t32_txprobe_oracle t32_txinit_oracle t32_txbin_oracle t32_txtick_oracle t32_txgraph_oracle t32_txframe_oracle t32_txivdc_oracle t32_txfs_oracle t32_txsubdev_oracle t32_txisp_oracle t32_txcprobe_oracle t32_txgctrl_oracle t32_txsctrl_oracle t32_txuio_oracle t32_misc_oracle t32_wdr1_oracle t32_wdr2_oracle t32_fops_oracle t32_wdr3_oracle t32_tuning_oracle t32_aov_oracle t32_wdr4_oracle t32_ldcattr_oracle t32_corefd_oracle t32_kmod_oracle t32_binfile_oracle t32_ctrl_oracle t32_tabcpy_oracle t32_defogw_oracle t32_lsf_oracle t32_creset_oracle t32_treset_oracle t32_vincmd_oracle t32_mipi_oracle t32_vicmd_oracle t32_defogcw_oracle t32_loadpar_oracle t32_lce41l_oracle t32_lce41_oracle t32_defogs_oracle t32_wdrfpga1_oracle t32_wdr8_oracle t32_wdrfpga2_oracle t32_lcev4_oracle t32_lcev4_5_oracle t32_lcev4_4_oracle t32_lcev4_3_oracle t32_lcev4_2_oracle t32_lcev4_1_oracle t32_tmo1_oracle t32_tmo2_oracle t32_tmo2b_oracle t32_tmo3a_oracle t32_tmo3b_oracle t32_tmo3c_oracle t32_tmo4_oracle t32_tmo5a_oracle t32_tmo5b_oracle t32_tmo5c_oracle t32_tmo6a_oracle t32_tmo7a_oracle t32_tmo8a_oracle t32_tmo9a_oracle t32_tmo9b_oracle t32_tmo9c_oracle t32_tmo10a_oracle t32_tmo10b_oracle t32_tmo11a_oracle t32_tmo11b_oracle t32_tmo12a_oracle t32_tmo13a_oracle t32_tmo13b_oracle t32_tmo13c_oracle t32_tmo14_oracle t32_tmo14a_oracle t32_tmo14b_oracle t32_tmo14c_oracle t32_tmo14d_oracle t32_tmo14e_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_fchdq_oracle t32_ivdcc_oracle t32_ivdci_oracle t32_fchio_oracle t32_fchrq_oracle t32_fchqb_oracle t32_fchev_oracle t32_ivdcp_oracle t32_vicio_oracle t32_ssio_oracle t32_ssior_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t32_ldcirq_oracle t32_libmisc_oracle t32_libvicg_oracle t32_libintp_oracle t32_ldcioctl_oracle t32_libset_oracle t32_libreset_oracle t32_libfile_oracle t32_libipc_oracle t32_libstream_oracle t32_libaov_oracle t32_librcfg_oracle t32_libvicp_oracle t32_libcore_oracle t32_librefresh_oracle t32_libvici_oracle t32_libvicf_oracle t32_librestart_oracle t32_libdeinit_oracle t32_libinit_oracle t32_libviccfg_oracle t32_aedein_oracle t32_intpclr_oracle t32_sfraw_oracle t32_swdr_oracle t32_lcetg_oracle t32_lceinit_oracle t32_aeinit_oracle t32_aemath_oracle t32_aechain_oracle t32_aesns_oracle t32_blkirq_oracle t32_awbinit_oracle t32_awbchain_oracle t32_tmoblk_oracle t32_mscafd_oracle t32_awbtg_oracle t32_clmct_oracle t32_afgsm_oracle t32_lscct_oracle t32_sh1_oracle t32_tpr1_oracle t32_tpr2_oracle t32_tpr3_oracle t32_sh2_oracle t32_sh3_oracle t40_defog_host t40_expo_fs_host t31_binoracle_adrfpga t31_binoracle_wmean2 t32_binoracle_topipc t31_selforacle_ae0tune t31_binoracle_p539ta t31_binoracle_p539tb t31_binoracle_p539tc t31_binoracle_p1051a t31_binoracle_p1051b t31_binoracle_p1051c t31_binoracle_p1051d t31_binoracle_p1051e t31_binoracle_p1051f t31_binoracle_p533a t31_binoracle_p533b t31_selforacle_aesp1126 t31_selforacle_flk1161
check-oracles:
	@fail=; for c in $(ORACLES); do \
		echo "=== $$c"; \
		if T40_ORACLE_STRICT=1 $(MAKE) --no-print-directory $$c; then :; else echo "=== $$c: FAILED or SKIPPED (strict)"; fail="$$fail $$c"; fi; \
	done; \
	n=$$(echo $(ORACLES) | wc -w); nf=$$(echo $$fail | wc -w); \
	echo; echo "==== oracle summary: $$((n-nf)) of $$n ran and passed, $$nf failed/skipped"; \
	if [ $$nf -ne 0 ]; then echo "FAILED/SKIPPED:$$fail"; exit 1; fi

# T32 host oracle: Matt Davis' recovered C (PR #15) vs our readable driver/t32, bit-exact + mutations.
# Random inputs always run; the IQ-bin part needs T32_IQ_DIR (T32 sensor-iq/*.bin), see README.oracles.md.
t32_ccmd_oracle:
	sh ./t32_oracle/run.sh t32_ccmd_oracle

t32_ccmx_oracle:
	sh ./t32_oracle/run.sh t32_ccmx_oracle

t32_ccm_oracle:
	sh ./t32_oracle/run.sh t32_ccm_oracle

t32_topx_oracle:
	sh ./t32_oracle/run.sh t32_topx_oracle

t32_top_oracle:
	sh ./t32_oracle/run.sh t32_top_oracle

t32_iq_oracle:
	sh ./t32_oracle/run.sh t32_iq_oracle

t32_cscx_oracle:
	sh ./t32_oracle/run.sh t32_cscx_oracle

t32_csc_oracle:
	sh ./t32_oracle/run.sh t32_csc_oracle

t32_csccrx_oracle:
	sh ./t32_oracle/run.sh t32_csccrx_oracle

t32_csccr_oracle:
	sh ./t32_oracle/run.sh t32_csccr_oracle

t32_gibf_oracle:
	sh ./t32_oracle/run.sh t32_gibf_oracle

t32_gibx_oracle:
	sh ./t32_oracle/run.sh t32_gibx_oracle
t32_fixp_oracle:
	sh ./t32_oracle/run.sh t32_fixp_oracle
t32_log2_oracle:
	sh ./t32_oracle/run.sh t32_log2_oracle
t32_bayer_oracle:
	sh ./t32_oracle/run.sh t32_bayer_oracle

t32_getp_oracle:
	sh ./t32_oracle/run.sh t32_getp_oracle

t32_getd_oracle:
	sh ./t32_oracle/run.sh t32_getd_oracle

t32_geth_oracle:
	sh ./t32_oracle/run.sh t32_geth_oracle
t32_regapi_oracle:
	sh ./t32_oracle/run.sh t32_regapi_oracle

t32_libwrap_oracle:
	sh ./t32_oracle/run.sh t32_libwrap_oracle

t32_libst_oracle:
	sh ./t32_oracle/run.sh t32_libst_oracle

t32_lcehs_oracle:
	sh ./t32_oracle/run.sh t32_lcehs_oracle

t32_lcecv_oracle:
	sh ./t32_oracle/run.sh t32_lcecv_oracle

t32_lcest_oracle:
	sh ./t32_oracle/run.sh t32_lcest_oracle

t32_libtr_oracle:
	sh ./t32_oracle/run.sh t32_libtr_oracle

t32_libms_oracle:
	sh ./t32_oracle/run.sh t32_libms_oracle

t32_dnst_oracle:
	sh ./t32_oracle/run.sh t32_dnst_oracle

t32_libvic_oracle:
	sh ./t32_oracle/run.sh t32_libvic_oracle

t32_ldcops_oracle:
	sh ./t32_oracle/run.sh t32_ldcops_oracle

t32_libsa_oracle:
	sh ./t32_oracle/run.sh t32_libsa_oracle
t32_ldcirq_oracle:
	sh ./t32_oracle/run.sh t32_ldcirq_oracle
t32_libmisc_oracle:
	sh ./t32_oracle/run.sh t32_libmisc_oracle
t32_libvicg_oracle:
	sh ./t32_oracle/run.sh t32_libvicg_oracle
t32_libintp_oracle:
	sh ./t32_oracle/run.sh t32_libintp_oracle
t32_ldcioctl_oracle:
	sh ./t32_oracle/run.sh t32_ldcioctl_oracle
t32_libset_oracle:
	sh ./t32_oracle/run.sh t32_libset_oracle
t32_libreset_oracle:
	sh ./t32_oracle/run.sh t32_libreset_oracle
t32_libfile_oracle:
	sh ./t32_oracle/run.sh t32_libfile_oracle
t32_libipc_oracle:
	sh ./t32_oracle/run.sh t32_libipc_oracle
t32_libstream_oracle:
	sh ./t32_oracle/run.sh t32_libstream_oracle
t32_libaov_oracle:
	sh ./t32_oracle/run.sh t32_libaov_oracle
t32_librcfg_oracle:
	sh ./t32_oracle/run.sh t32_librcfg_oracle

t32_libvicp_oracle:
	sh ./t32_oracle/run.sh t32_libvicp_oracle

t32_libcore_oracle:
	sh ./t32_oracle/run.sh t32_libcore_oracle

t32_librefresh_oracle:
	sh ./t32_oracle/run.sh t32_librefresh_oracle

t32_libvici_oracle:
	sh ./t32_oracle/run.sh t32_libvici_oracle

t32_libvicf_oracle:
	sh ./t32_oracle/run.sh t32_libvicf_oracle

t32_librestart_oracle:
	sh ./t32_oracle/run.sh t32_librestart_oracle

t32_libdeinit_oracle:
	sh ./t32_oracle/run.sh t32_libdeinit_oracle
t32_libinit_oracle:
	sh ./t32_oracle/run.sh t32_libinit_oracle
t32_libviccfg_oracle:
	sh ./t32_oracle/run.sh t32_libviccfg_oracle

t32_gib_oracle:
	sh ./t32_oracle/run.sh t32_gib_oracle

t32_dpcf_oracle:
	sh ./t32_oracle/run.sh t32_dpcf_oracle

t32_dpcp_oracle:
	sh ./t32_oracle/run.sh t32_dpcp_oracle

t32_dpcx_oracle:
	sh ./t32_oracle/run.sh t32_dpcx_oracle

t32_dpc_oracle:
	sh ./t32_oracle/run.sh t32_dpc_oracle

t32_ydnsf_oracle:
	sh ./t32_oracle/run.sh t32_ydnsf_oracle

t32_ydnsp_oracle:
	sh ./t32_oracle/run.sh t32_ydnsp_oracle

t32_ydns_oracle:
	sh ./t32_oracle/run.sh t32_ydns_oracle

t32_cdnsf_oracle:
	sh ./t32_oracle/run.sh t32_cdnsf_oracle

t32_cdnsp_oracle:
	sh ./t32_oracle/run.sh t32_cdnsp_oracle

t32_cdns_oracle:
	sh ./t32_oracle/run.sh t32_cdns_oracle

t32_sdnsf_oracle:
	sh ./t32_oracle/run.sh t32_sdnsf_oracle

t32_sdnsp_oracle:
	sh ./t32_oracle/run.sh t32_sdnsp_oracle

t32_gsm_oracle:
	sh ./t32_oracle/run.sh t32_gsm_oracle

t32_decmp_oracle:
	sh ./t32_oracle/run.sh t32_decmp_oracle

t32_rdns_oracle:
	sh ./t32_oracle/run.sh t32_rdns_oracle

t32_af_oracle:
	sh ./t32_oracle/run.sh t32_af_oracle

t32_afgsm_oracle:
	sh ./t32_oracle/run.sh t32_afgsm_oracle

t32_lscct_oracle:
	sh ./t32_oracle/run.sh t32_lscct_oracle

t32_ldc_oracle:
	sh ./t32_oracle/run.sh t32_ldc_oracle

t32_defog_oracle:
	sh ./t32_oracle/run.sh t32_defog_oracle
t32_tmo1_oracle:
	sh ./t32_oracle/run.sh t32_tmo1_oracle

t32_tmo2_oracle:
	sh ./t32_oracle/run.sh t32_tmo2_oracle

t32_tmo2b_oracle:
	sh ./t32_oracle/run.sh t32_tmo2b_oracle

t32_tmo3a_oracle:
	sh ./t32_oracle/run.sh t32_tmo3a_oracle

t32_tmo3b_oracle:
	sh ./t32_oracle/run.sh t32_tmo3b_oracle

t32_tmo3c_oracle:
	sh ./t32_oracle/run.sh t32_tmo3c_oracle

t32_tmo4_oracle:
	sh ./t32_oracle/run.sh t32_tmo4_oracle

t32_tmo5a_oracle:
	sh ./t32_oracle/run.sh t32_tmo5a_oracle

t32_tmo5b_oracle:
	sh ./t32_oracle/run.sh t32_tmo5b_oracle

t32_tmo5c_oracle:
	sh ./t32_oracle/run.sh t32_tmo5c_oracle

t32_tmo6a_oracle:
	sh ./t32_oracle/run.sh t32_tmo6a_oracle

t32_tmo7a_oracle:
	sh ./t32_oracle/run.sh t32_tmo7a_oracle

t32_tmo8a_oracle:
	sh ./t32_oracle/run.sh t32_tmo8a_oracle

t32_tmo9a_oracle:
	sh ./t32_oracle/run.sh t32_tmo9a_oracle

t32_tmo9b_oracle:
	sh ./t32_oracle/run.sh t32_tmo9b_oracle

t32_tmo9c_oracle:
	sh ./t32_oracle/run.sh t32_tmo9c_oracle

t32_tmo10a_oracle:
	sh ./t32_oracle/run.sh t32_tmo10a_oracle

t32_tmo10b_oracle:
	sh ./t32_oracle/run.sh t32_tmo10b_oracle

t32_tmo11a_oracle:
	sh ./t32_oracle/run.sh t32_tmo11a_oracle

t32_tmo11b_oracle:
	sh ./t32_oracle/run.sh t32_tmo11b_oracle

t32_tmo12a_oracle:
	sh ./t32_oracle/run.sh t32_tmo12a_oracle

t32_tmo13a_oracle:
	sh ./t32_oracle/run.sh t32_tmo13a_oracle

t32_tmo13b_oracle:
	sh ./t32_oracle/run.sh t32_tmo13b_oracle

t32_tmo13c_oracle:
	sh ./t32_oracle/run.sh t32_tmo13c_oracle

t32_sdns_oracle:
	sh ./t32_oracle/run.sh t32_sdns_oracle

t32_dmscf_oracle:
	sh ./t32_oracle/run.sh t32_dmscf_oracle

t32_dmscp_oracle:
	sh ./t32_oracle/run.sh t32_dmscp_oracle

t32_dmsc_oracle:
	sh ./t32_oracle/run.sh t32_dmsc_oracle

t32_gammad_oracle:
	sh ./t32_oracle/run.sh t32_gammad_oracle

t32_gammax_oracle:
	sh ./t32_oracle/run.sh t32_gammax_oracle

t32_gamma_oracle:
	sh ./t32_oracle/run.sh t32_gamma_oracle

t32_clmf_oracle:
	sh ./t32_oracle/run.sh t32_clmf_oracle

t32_clmp_oracle:
	sh ./t32_oracle/run.sh t32_clmp_oracle

t32_clm_oracle:
	sh ./t32_oracle/run.sh t32_clm_oracle

t32_yspf_oracle:
	sh ./t32_oracle/run.sh t32_yspf_oracle

t32_yspp_oracle:
	sh ./t32_oracle/run.sh t32_yspp_oracle

t32_ysp_oracle:
	sh ./t32_oracle/run.sh t32_ysp_oracle

t32_bcshd_oracle:
	sh ./t32_oracle/run.sh t32_bcshd_oracle

t32_bcshx_oracle:
	sh ./t32_oracle/run.sh t32_bcshx_oracle

t32_bcsh_oracle:
	sh ./t32_oracle/run.sh t32_bcsh_oracle

t32_mdnsf_oracle:
	sh ./t32_oracle/run.sh t32_mdnsf_oracle

t32_mdnsx_oracle:
	sh ./t32_oracle/run.sh t32_mdnsx_oracle

t32_mdns_oracle:
	sh ./t32_oracle/run.sh t32_mdns_oracle

t32_mscac_oracle:
	sh ./t32_oracle/run.sh t32_mscac_oracle

t32_mscad_oracle:
	sh ./t32_oracle/run.sh t32_mscad_oracle

t32_mscae_oracle:
	sh ./t32_oracle/run.sh t32_mscae_oracle

t32_mscaf_oracle:
	sh ./t32_oracle/run.sh t32_mscaf_oracle

t32_mscag_oracle:
	sh ./t32_oracle/run.sh t32_mscag_oracle

t32_mscah_oracle:
	sh ./t32_oracle/run.sh t32_mscah_oracle

t32_mscai_oracle:
	sh ./t32_oracle/run.sh t32_mscai_oracle

t32_mscaj_oracle:
	sh ./t32_oracle/run.sh t32_mscaj_oracle

t32_mscak_oracle:
	sh ./t32_oracle/run.sh t32_mscak_oracle

t32_mscal_oracle:
	sh ./t32_oracle/run.sh t32_mscal_oracle

t32_mscam_oracle:
	sh ./t32_oracle/run.sh t32_mscam_oracle

t32_mscan_oracle:
	sh ./t32_oracle/run.sh t32_mscan_oracle

t32_mscao_oracle:
	sh ./t32_oracle/run.sh t32_mscao_oracle

t32_mscap_oracle:
	sh ./t32_oracle/run.sh t32_mscap_oracle

t32_mscafd_oracle:
	sh ./t32_oracle/run.sh t32_mscafd_oracle

t32_mscaq_oracle:
	sh ./t32_oracle/run.sh t32_mscaq_oracle

t32_msca_oracle:
	sh ./t32_oracle/run.sh t32_msca_oracle

t32_awbi_oracle:
	sh ./t32_oracle/run.sh t32_awbi_oracle

t32_awbac_oracle:
	sh ./t32_oracle/run.sh t32_awbac_oracle

t32_awbin_oracle:
	sh ./t32_oracle/run.sh t32_awbin_oracle

t32_awb_oracle:
	sh ./t32_oracle/run.sh t32_awb_oracle
t32_awbinit_oracle:
	sh ./t32_oracle/run.sh t32_awbinit_oracle
t32_awbchain_oracle:
	sh ./t32_oracle/run.sh t32_awbchain_oracle

t32_awbtg_oracle:
	sh ./t32_oracle/run.sh t32_awbtg_oracle

t32_clmct_oracle:
	sh ./t32_oracle/run.sh t32_clmct_oracle

t32_lscd_oracle:
	sh ./t32_oracle/run.sh t32_lscd_oracle

t32_lscx_oracle:
	sh ./t32_oracle/run.sh t32_lscx_oracle

t32_lsc_oracle:
	sh ./t32_oracle/run.sh t32_lsc_oracle

t32_ccmf_oracle:
	sh ./t32_oracle/run.sh t32_ccmf_oracle

t32_gammaf_oracle:
	sh ./t32_oracle/run.sh t32_gammaf_oracle

t32_bcshf_oracle:
	sh ./t32_oracle/run.sh t32_bcshf_oracle

t32_mxu2:
	sh ./t32_oracle/mxu2/run.sh

t32_lceh_oracle:
	sh ./t32_oracle/run.sh t32_lceh_oracle

t32_lces_oracle:
	sh ./t32_oracle/run.sh t32_lces_oracle

t32_lces2_oracle:
	sh ./t32_oracle/run.sh t32_lces2_oracle

t32_lces3_oracle:
	sh ./t32_oracle/run.sh t32_lces3_oracle

t32_lces4_oracle:
	sh ./t32_oracle/run.sh t32_lces4_oracle

t32_lces5_oracle:
	sh ./t32_oracle/run.sh t32_lces5_oracle

t32_lces6_oracle:
	sh ./t32_oracle/run.sh t32_lces6_oracle

t32_lces7_oracle:
	sh ./t32_oracle/run.sh t32_lces7_oracle

t32_lces8_oracle:
	sh ./t32_oracle/run.sh t32_lces8_oracle

t32_lces9_oracle:
	sh ./t32_oracle/run.sh t32_lces9_oracle

t32_lcet_oracle:
	sh ./t32_oracle/run.sh t32_lcet_oracle

t32_lcet41_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_oracle

t32_lcet41_5_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_5_oracle

t32_lcet41_4_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_4_oracle

t32_lcet41_3_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_3_oracle

t32_lcet41_2_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_2_oracle

t32_lcet41_1_oracle:
	sh ./t32_oracle/run.sh t32_lcet41_1_oracle

t32_lcev4_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_oracle

# LCE v4 groups with MXU2 against the vendor (openimp #1322)
t32_lcev4mx_oracle:
	sh ./t32_oracle/run.sh t32_lcev4mx_oracle

# LCE v4 groups with MXU2 against the scalar groups + mutations (openimp #1322)
t32_lcemx_1322_check:
	sh ./check_t32_lcemx_1322.sh

# AWB ct detection phase 5 with MXU2 against the scalar port + mutations (openimp #1342)
t32_awbmx_1342_check:
	sh ./check_t32_awbmx_1342.sh

# the same with the vendor C: phases 0 .. 5 and the whole chain (openimp #1342)
t32_awbfmx_oracle:
	sh ./t32_oracle/run.sh t32_awbfmx_oracle

t32_awbctmx_oracle:
	sh ./t32_oracle/run.sh t32_awbctmx_oracle

t32_lcev4_5_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_5_oracle

t32_lcev4_4_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_4_oracle

t32_lcev4_3_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_3_oracle

t32_lcev4_2_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_2_oracle

t32_lcev4_1_oracle:
	sh ./t32_oracle/run.sh t32_lcev4_1_oracle
t32_awbaa_oracle:
	sh ./t32_oracle/run.sh t32_awbaa_oracle

t32_aeaa_oracle:
	sh ./t32_oracle/run.sh t32_aeaa_oracle

t32_aeab_oracle:
	sh ./t32_oracle/run.sh t32_aeab_oracle

t32_aeac_oracle:
	sh ./t32_oracle/run.sh t32_aeac_oracle

t32_aead_oracle:
	sh ./t32_oracle/run.sh t32_aead_oracle

t32_aeae_oracle:
	sh ./t32_oracle/run.sh t32_aeae_oracle

t32_aeroi_oracle:
	sh ./t32_oracle/run.sh t32_aeroi_oracle

t32_aeaf_oracle:
	sh ./t32_oracle/run.sh t32_aeaf_oracle

t32_aeag_oracle:
	sh ./t32_oracle/run.sh t32_aeag_oracle

t32_awbab_oracle:
	sh ./t32_oracle/run.sh t32_awbab_oracle

t32_aeah_oracle:
	sh ./t32_oracle/run.sh t32_aeah_oracle

t32_awbad_oracle:
	sh ./t32_oracle/run.sh t32_awbad_oracle

t32_aeai_oracle:
	sh ./t32_oracle/run.sh t32_aeai_oracle

t32_aeaj_oracle:
	sh ./t32_oracle/run.sh t32_aeaj_oracle

t32_aeak_oracle:
	sh ./t32_oracle/run.sh t32_aeak_oracle

t32_aeal_oracle:
	sh ./t32_oracle/run.sh t32_aeal_oracle

t32_aeam_oracle:
	sh ./t32_oracle/run.sh t32_aeam_oracle

t32_lce_oracle:
	sh ./t32_oracle/run.sh t32_lce_oracle

t32_aes_oracle:
	sh ./t32_oracle/run.sh t32_aes_oracle
t32_aee_oracle:
	sh ./t32_oracle/run.sh t32_aee_oracle

t32_aeb_oracle:
	sh ./t32_oracle/run.sh t32_aeb_oracle

t32_aew_oracle:
	sh ./t32_oracle/run.sh t32_aew_oracle

t32_aev_oracle:
	sh ./t32_oracle/run.sh t32_aev_oracle

t32_aev2_oracle:
	sh ./t32_oracle/run.sh t32_aev2_oracle

t32_aev3_oracle:
	sh ./t32_oracle/run.sh t32_aev3_oracle

t32_aef_oracle:
	sh ./t32_oracle/run.sh t32_aef_oracle

t32_aeu_oracle:
	sh ./t32_oracle/run.sh t32_aeu_oracle

t32_ae_oracle:
	sh ./t32_oracle/run.sh t32_ae_oracle
t32_aeinit_oracle:
	sh ./t32_oracle/run.sh t32_aeinit_oracle
t32_aemath_oracle:
	sh ./t32_oracle/run.sh t32_aemath_oracle
t32_aechain_oracle:
	sh ./t32_oracle/run.sh t32_aechain_oracle
t32_aesns_oracle:
	sh ./t32_oracle/run.sh t32_aesns_oracle

t32_awbg_oracle:
	sh ./t32_oracle/run.sh t32_awbg_oracle

t32_awbs_oracle:
	sh ./t32_oracle/run.sh t32_awbs_oracle

t32_awbl_oracle:
	sh ./t32_oracle/run.sh t32_awbl_oracle

t32_awbp_oracle:
	sh ./t32_oracle/run.sh t32_awbp_oracle

t32_awbm_oracle:
	sh ./t32_oracle/run.sh t32_awbm_oracle

t32_awbt_oracle:
	sh ./t32_oracle/run.sh t32_awbt_oracle

t32_awbw_oracle:
	sh ./t32_oracle/run.sh t32_awbw_oracle

t32_awbd_oracle:
	sh ./t32_oracle/run.sh t32_awbd_oracle

t32_awbz_oracle:
	sh ./t32_oracle/run.sh t32_awbz_oracle

t32_awbr_oracle:
	sh ./t32_oracle/run.sh t32_awbr_oracle

t32_awbn_oracle:
	sh ./t32_oracle/run.sh t32_awbn_oracle

t32_awbu_oracle:
	sh ./t32_oracle/run.sh t32_awbu_oracle

t32_awbe_oracle:
	sh ./t32_oracle/run.sh t32_awbe_oracle

t32_awbh_oracle:
	sh ./t32_oracle/run.sh t32_awbh_oracle

t32_awbj_oracle:
	sh ./t32_oracle/run.sh t32_awbj_oracle

t32_awbo_oracle:
	sh ./t32_oracle/run.sh t32_awbo_oracle

t32_awba_oracle:
	sh ./t32_oracle/run.sh t32_awba_oracle

t32_awbb_oracle:
	sh ./t32_oracle/run.sh t32_awbb_oracle

t32_awb2_oracle:
	sh ./t32_oracle/run.sh t32_awb2_oracle

t32_awbct_oracle:
	sh ./t32_oracle/run.sh t32_awbct_oracle

t32_awbdv_oracle:
	sh ./t32_oracle/run.sh t32_awbdv_oracle

t32_awblg1_oracle:
	sh ./t32_oracle/run.sh t32_awblg1_oracle

t32_awblg2_oracle:
	sh ./t32_oracle/run.sh t32_awblg2_oracle

t32_awblg3_oracle:
	sh ./t32_oracle/run.sh t32_awblg3_oracle

t32_awblg4_oracle:
	sh ./t32_oracle/run.sh t32_awblg4_oracle

t32_awblg5_oracle:
	sh ./t32_oracle/run.sh t32_awblg5_oracle

t32_awblg6_oracle:
	sh ./t32_oracle/run.sh t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle

t32_awby_oracle:
	sh ./t32_oracle/run.sh t32_awby_oracle

t32_awbx_oracle:
	sh ./t32_oracle/run.sh t32_awbx_oracle

t32_awbv_oracle:
	sh ./t32_oracle/run.sh t32_awbv_oracle

t32_awbq_oracle:
	sh ./t32_oracle/run.sh t32_awbq_oracle

t32_awbk_oracle:
	sh ./t32_oracle/run.sh t32_awbk_oracle

t32_awbf_oracle:
	sh ./t32_oracle/run.sh t32_awbf_oracle

t32_awbc_oracle:
	sh ./t32_oracle/run.sh t32_awbc_oracle

t32_awbpr1_oracle:
	sh ./t32_oracle/run.sh t32_awbpr1_oracle

t32_awbpr2_oracle:
	sh ./t32_oracle/run.sh t32_awbpr2_oracle

t32_awbpr3_oracle:
	sh ./t32_oracle/run.sh t32_awbpr3_oracle
t32_wdrfpga1_oracle:
	sh ./t32_oracle/run.sh t32_wdrfpga1_oracle
t32_wdrfpga2_oracle:
	sh ./t32_oracle/run.sh t32_wdrfpga2_oracle
t32_wdr1_oracle:
	sh ./t32_oracle/run.sh t32_wdr1_oracle
t32_wdr2_oracle:
	sh ./t32_oracle/run.sh t32_wdr2_oracle
t32_wdr3_oracle:
	sh ./t32_oracle/run.sh t32_wdr3_oracle
t32_wdr4_oracle:
	sh ./t32_oracle/run.sh t32_wdr4_oracle
t32_wdr5_oracle:
	sh ./t32_oracle/run.sh t32_wdr5_oracle
t32_wdr6_oracle:
	sh ./t32_oracle/run.sh t32_wdr6_oracle
t32_wdr7_oracle:
	sh ./t32_oracle/run.sh t32_wdr7_oracle
t32_wdr8_oracle:
	sh ./t32_oracle/run.sh t32_wdr8_oracle

t30_storage_audit:
	../driver/t30/check_storage.sh

# T10/T20 audit fixes 2026-12-01 (openimp #1089-#1092, #1097, #1098): source guards
t2x_audit_1201_check:
	sh ./check_t2x_audit_1201.sh ../driver/t20

t30_fw_irq_gate:
	sh ./check_t30_fw_irq_gate.sh ../driver/t30

t30_isr_451_check:
	sh ./check_t30_isr_451.sh ../driver/t30

# T30 AE FSM (switch/process state/event) call sequence vs the OEM ae_balanced_fsm (Lu-Fi/openimp#283)
t30_ae_fsm_check:
	sh ./t30_ae_fsm_host_test.sh ../driver/t30

# T30 AE target/exposure/ratio/histogram (FSM states 4/5) vs the SDK vendor ko in Unicorn (Lu-Fi/openimp#283)
t30_ae_balanced_check:
	sh ./t30_ae_balanced_host_test.sh ../driver/t30

# T30 AE inputs at ISP init (AE_fsm_clear, cmos_fsm_clear ISP gain limit, adjust_exposure) vs the SDK vendor ko (Lu-Fi/openimp#338)
t30_ae_init_check:
	sh ./t30_ae_init_host_test.sh ../driver/t30

# T30 compact AE -> sensor gain path, anti-flicker item 13, item 29/26 caps (Lu-Fi/openimp#202)
t30_ae_gain_check:
	sh ./check_t30_ae_gain.sh ../driver/t30

# T30 ispcore_slake_module (fd close releases core/vin/sensor, #2) vs the vendor ko (Unicorn; needs T30_OEM_KO + built module, else SKIP)
t30_core_slake_oracle:
	sh ./t30_core_slake_oracle.sh

# T30 -Os lift defects (#274) vs the vendor ko instructions (Unicorn, needs T30_OEM_KO, else SKIP)
t30_lift_oracle:
	sh ./t30_lift_oracle.sh

# T30 -O0 (TX_ISP_T30_OS=n) vs -Os (default TX_ISP_T30_OS=y) of the same source: YUV matrix sequence + differential fuzz of every function (#274, #478).
# Gate for the -Os default (#274); slow (~15 min at JOBS=4), NOT in `check`.  Needs T30_O0_O / T30_OS_O, else SKIP.
t30_optdiff:
	sh ./t30_optdiff.sh

# T30 Temper attribute system-table items (SDK s/g_attr), with mutation check (Lu-Fi/openimp#202)
t30_temper_check:
	sh ./check_t30_temper.sh ../driver/t30

# T30 AWB scene presets vs the vendor ko (Unicorn oracle header), with mutation check (Lu-Fi/openimp#202)
t30_awb_preset_check:
	sh ./check_t30_awb_preset.sh ../driver/t30

# T30 0x5c-byte format ioctl of the vendor libimp: conversion host test with mutation check (Lu-Fi/openimp#178)
t30_fmt5c_check:
	sh ./check_t30_fmt5c.sh ../driver/t30

# T30 tuning controls the lifted switch had lost: host test + mutations + arm/dispatch guard (Lu-Fi/openimp#177)
t30_tuning_ctl_check:
	sh ./check_t30_tuning_ctl.sh ../driver/t30

t30_system_items_check:
	sh ./check_t30_system_items.sh ../driver/t30

# T30 day/night tables, system table layout and customer register fields vs the Ingenic T30 SDK source (else SKIP)
t30_sdk_oracle:
	sh ./t30/sdk_oracle/run.sh
# T30 symbol address / label used as a value, shadowed system table (Lu-Fi/openimp#202)
t30_symval_check:
	sh ./check_t30_symval.sh ../driver/t30

# T30 lifted calls with dropped arguments (gamma s_ctrl wrote its status through NULL): only new findings fail
t30_callarg_check:
	python3 ../tools/check_ioctl_ptr_scale.py ../driver/t30/tx_isp_t30_recovered.c --call-args --baseline t30_callarg_baseline.txt

t41_dfg_host:
	./t41_dfg_host.sh

# AF statistics unpack + metrics (driver/t40/tx_isp_t40_af.h)
t40_af_stats_host:
	./t40/af_stats_host/run.sh

# T40 BCSH day -> night -> day (C chain, needs a T40 tuning bin, else SKIP)
t40_bcsh_dn_host:
	./t40/bcsh_dn_host/run.sh

# T40 tisp_tstp_reg_cfg (driver/t40/tx_isp_t40_tstp.h) vs the OEM register writes (#142)
t40_tstp_host:
	./t40/tstp_host/run.sh

# T33 LCE / LSF per-frame path vs the vendor instructions (Unicorn, needs T33_OEM_KO and T33_CC / T40_CC, else SKIP; #444)
t33_lcepf_host:
	./t33_lcepf_host.sh

# T33 MSCA attribute block race (openimp #578): stream-on with a size change in one thread, OSD / mask / flip
# tuning calls in another, on an allocator that unmaps every kfree'd block (t33_osd_race_shim).  The port stores
# pointers in 32-bit words: mipsel only (T33_CC or T40_CC, else SKIP); run the binary in the T33 QEMU guest
# (PASS line, rc 0; the pre-#578 osd.c faults).
t33_osd_race_mips:
	./t33_osd_race.sh

# T33 binary oracle, block "leaf": small T33-only helpers vs the vendor tx-isp-t33.ko instructions (Unicorn, needs
# T33_OEM_KO and T33_CC / T40_CC, else SKIP; openimp #99).  Other blocks: tests/t33_binoracle/<block>.conf
t33_binoracle_leaf:
	./t33_binoracle/run.sh leaf

# T33 binary oracle, block "afalgo": the AF per-frame algorithm (tisp_af_alogrithm) vs the vendor (openimp #437)
t33_binoracle_afalgo:
	./t33_binoracle/run.sh afalgo

# T33 binary oracle, block "lceev": the LCE / LSF EV update (tisp_lce_ev_update, func_lce_para_update) vs the vendor
# instructions, init + EV chains and poked lceInfo blocks (Unicorn, needs T33_OEM_KO and T33_CC / T40_CC, else SKIP; #500)
t33_binoracle_lceev:
	./t33_binoracle/run.sh lceev

# T33 binary oracle, blocks "mdnspar" (func_mdns_para_update and its y / cdns / cur_* / ref_* parts) and "dnspar"
# (func_dmsc_para_update) on random block states vs the vendor instructions (needs T33_OEM_KO and T33_CC / T40_CC,
# else SKIP; openimp #99); "mdnspr" the MDNS init -> refresh -> par_refresh / switch chain (tisp_mdns_par_refresh is
# too big for one FUNCS block: tools/ko_emu/diff_t33_mdnspr.py, real IQ bin sections from T33_IQ_BINS and QEMU gain
# traces from T33_GAIN_LOGS when given, else random)
t33_binoracle_mdnspar:
	./t33_binoracle/run.sh mdnspar
	./t33_binoracle/run.sh mdnspr

t33_binoracle_dnspar:
	./t33_binoracle/run.sh dnspar

t33_binoracle_bcshsw:
	./t33_binoracle/run.sh bcshsw

# T33 CT updates (openimp #507): "bcshct" tisp_bcsh_ct_update, "clmct" tisp_clm_ct_interp not forced (CLM CT
# update), "ctup" tisp_ct_update (the top bypass gates) vs the vendor instructions (SKIP without T33_OEM_KO / T33_CC)
t33_binoracle_bcshct:
	./t33_binoracle/run.sh bcshct

# T33 BCSH list 18 writers (openimp #507): "bcshlist" the switch writes no list word, the next EV / CT update
# stores the whole switched state (idle or through the frame done) vs the vendor instructions (SKIP as above)
t33_binoracle_bcshlist:
	./t33_binoracle/run.sh bcshlist

t33_binoracle_clmct:
	./t33_binoracle/run.sh clmct

t33_binoracle_ctup:
	./t33_binoracle/run.sh ctup

# T31 binary oracles (openimp #533, harness of t33_binoracle, tests/t31_binoracle/run.sh): "ctev" tisp_ct_update /
# tisp_ev_update (top bypass gates, unchanged-EV skip, order; #532), "bcshtr" tisp_bcsh_ev_update / _ct_update
# triggers, both vs the vendor tx-isp-t31.ko instructions (SKIP without T31_OEM_KO / T31_CC or T33_CC / T40_CC)
t31_binoracle_ctev:
	./t31_binoracle/run.sh ctev

t31_binoracle_bcshtr:
	./t31_binoracle/run.sh bcshtr

# "intp" tisp_simple_intp / tisp_dmsc_intp, "ccm" tiziano_ct_ccm_interpolation / tiziano_ct_bcsh_interpolation,
# "bcshup" tiziano_bcsh_update (openimp #533)
t31_binoracle_intp:
	./t31_binoracle/run.sh intp

t31_binoracle_ccm:
	./t31_binoracle/run.sh ccm

# T10/T20 binary oracle (#539 vendor proof): firmware helpers of driver/t20/tx_isp_t20_firmware.c vs the vendor tx-isp-t10.ko
# (tests/t10_binoracle; needs T10_OEM_KO + T10_CC, else SKIP)
t10_binoracle_helpers:
	./t10_binoracle/run.sh helpers

t10_binoracle_disfilt:
	./t10_binoracle/run.sh disfilt

t10_binoracle_api:
	./t10_binoracle/run.sh api

t10_binoracle_fix631:
	./t10_binoracle/run.sh fix631

t10_binoracle_system:
	./t10_binoracle/run.sh system

t10_binoracle_apictx:
	./t10_binoracle/run.sh apictx

t10_binoracle_p539a:
	./t10_binoracle/run.sh p539a

t10_binoracle_p539b:
	./t10_binoracle/run.sh p539b

t10_binoracle_p539c:
	./t10_binoracle/run.sh p539c

t10_binoracle_p539d:
	./t10_binoracle/run.sh p539d

t10_binoracle_p539e:
	./t10_binoracle/run.sh p539e

t10_binoracle_p539f:
	./t10_binoracle/run.sh p539f

# generated blocks (tools/ko_emu/oracle_specgen.py, openimp #539 step 5): gen10 against T10_OEM_KO, gen20 against T20_OEM_KO
t10_binoracle_gen10:
	./t10_binoracle/run_gen.sh gen10

t10_binoracle_gen20:
	./t10_binoracle/run_gen.sh gen20


t31_binoracle_bcshup:
	./t31_binoracle/run.sh bcshup

t31_binoracle_bcshlut:
	./t31_binoracle/run.sh bcshlut

t31_binoracle_adralgo:
	./t31_binoracle/run.sh adralgo

t31_binoracle_fixpt:
	./t31_binoracle/run.sh fixpt

t31_binoracle_adrfpga:
	./t31_binoracle/run.sh adrfpga

# T31 self oracle (openimp #539): ae0_tune2 phase split vs the tree before it (selfrun.sh; SKIP without T31_CC)
t31_selforacle_ae0tune:
	./t31_binoracle/selfrun.sh ae0tune

# T31 ae_speed set-2 change (openimp #1126): ae0_tune2 with ae_speed 0 / 1 / 3 bit-identical to the tree before
t31_selforacle_aesp1126:
	./t31_binoracle/selfrun.sh aesp1126

# T31 antiflicker AUTO hook (openimp #1161): ae0_tune2 with AUTO off bit-identical to next before the hook
t31_selforacle_flk1161:
	./t31_binoracle/selfrun.sh flk1161

# oimp_flicker_plus (openimp #1161): detector byte-exact vs the T41 vendor translation + synthetic scenes; adapter logic;
# off = vendor source guard
flicker_plus_oracle:
	./flicker_plus_oracle.sh
flicker_plus_host:
	$(CC) -O1 -Wall -Wextra -Werror flicker_plus_host.c -o /tmp/flicker_plus_host.$$$$ && /tmp/flicker_plus_host.$$$$; r=$$?; rm -f /tmp/flicker_plus_host.$$$$; exit $$r
check_flicker_plus_1161:
	sh ./check_flicker_plus_1161.sh ..
# oimp_gamma_plus (openimp #1163): core vs the T41 gamma functions (22 000 cases) + default identity / adapter rules;
# guard: defaults 255, hooks in place on T31 / T23 / T21.
gamma_plus_oracle:
	$(CC) -O1 -Wall -Wextra -Werror gamma_plus/gamma_plus_oracle.c -o /tmp/gamma_plus_oracle.$$$$ && /tmp/gamma_plus_oracle.$$$$; r=$$?; rm -f /tmp/gamma_plus_oracle.$$$$; exit $$r
check_gamma_plus_1163:
	sh ./check_gamma_plus_1163.sh ..
# oimp_dn_plus (openimp #1162): visible-light figure on synthetic AWB zones; guard: default off, observer only.
dn_vis_host:
	$(CC) -O1 -Wall -Wextra -Werror dn_vis_host.c -o /tmp/dn_vis_host.$$$$ && /tmp/dn_vis_host.$$$$; r=$$?; rm -f /tmp/dn_vis_host.$$$$; exit $$r
check_dn_vis_1162:
	sh ./check_dn_vis_1162.sh ..

check_ae_plus_review2:
	sh ./check_ae_plus_review2.sh ..

# "wmean2" ae0_weight_mean2 of tx_isp_tuning.c (extracted at build time, run.sh EXTRACT) vs the vendor (openimp #553/#748)
t31_binoracle_wmean2:
	./t31_binoracle/run.sh wmean2

t31_binoracle_p539ta:
	./t31_binoracle/run.sh p539ta

t31_binoracle_p539tb:
	./t31_binoracle/run.sh p539tb

t31_binoracle_p539tc:
	./t31_binoracle/run.sh p539tc

t31_binoracle_p1051a:
	./t31_binoracle/run.sh p1051a

t31_binoracle_p1051b:
	./t31_binoracle/run.sh p1051b

t31_binoracle_p1051c:
	./t31_binoracle/run.sh p1051c

t31_binoracle_p1051d:
	./t31_binoracle/run.sh p1051d

t31_binoracle_p1051e:
	./t31_binoracle/run.sh p1051e

t31_binoracle_p1051f:
	./t31_binoracle/run.sh p1051f

# T31 tuning maths (openimp #533): "p533a" log2 / min-max / fix_point_intp / table_intp, "p533b" BCSH user setters + tisp_s_ev_start
t31_binoracle_p533a:
	./t31_binoracle/run.sh p533a

t31_binoracle_p533b:
	./t31_binoracle/run.sh p533b

# T33 gamma EV update (openimp #507): "gammaev" tisp_gamma_ev_update vs the vendor instructions (SKIP without
# T33_OEM_KO / T33_CC)
t33_binoracle_gammaev:
	./t33_binoracle/run.sh gammaev

# The port-loop T33 binary-oracle blocks (openimp #99): intp, math, rcfg1..10, msca-api1..4, top, ldc, irq, fd-*, dnglue, rdnspar
# (tests/t33_binoracle/<block>.conf; SKIP without T33_OEM_KO / T33_CC).  Other blocks have their own targets above.
# T33 proof audit (openimp #643): every function a t33_binoracle conf lists in FUNCS / PROVES has a real ported body in its block
# (not a stub, not a callee-only extern / CALLS); known non-real FUNCS names are listed in the conf's STUBS and not counted
t32_real_audit:
	python3 t32_oracle/real_audit.py

t33_proof_audit:
	python3 t33_binoracle/proof_audit.py --check

t33_binoracle_blocks:
	@for c in t33_binoracle/*.conf; do b=$$(basename $$c .conf); case $$b in intp|math|rcfg*|msca-api*|top|ldc|irq|fd-*|dnglue|rdnspar|tmo1s|mipi|t33mem|fdmisc|attr*|misc1|aeldc|sw-*|binapp|append|mipiphy|bin|mcside|clkp|deinit|deinitto|linkd|chfd|chfdx|cscmisc|drvver|intp2|ccmsm|blcsw|blcwr|lscv|dpcpar|swsm2|swmid|lscmisc|msca-strm|msca-osd|msca-line|aemisc|aeint|ldcA|ldcB|tmoA|tmoSW|mdnsA|mdnsMem|rdnsEv|awbL|mscaInit|defbin|awbm|getA|getB|ldcI|cscP|cscQ|cscR|ccmP|bcshI|clmP|tmoP|mdnsP|initA|initB|initC|tmoQ|bcshK|mdnsQ|bcshO|bcshH|mdnsR|bcshN|tmoR|gammav|refA|refB|tgA|tgB|irqA|irqB|bcshQ|awbQ|defQ|aeQ|parA|parB|i9A|i9B|i9C|i9D|i9E|i9G|i9H|i9I|i9K|i9L|i9F|i9J|i9M|i9N|r11A|r11B|r11C|r11D|r11E|r11F|r11G|r11H|r12A|r12B|r12D|r12E|r12F|r12G|r12H|r12I|r13A|r13B|r13C|r13D|r13E|r13F|r13G|mscapop|mscachx|mscacur|mscanorm|mscacurc|hvflip|sharp|dsharp) ./t33_binoracle/run.sh $$b || exit 1;; esac; done

# T32 MSCA done address FIFO read (openimp #529): tisp_msca_addr_fifo_read of the vendor tx-isp-t32.ko vs
# driver/t32/tx_isp_t32_msca_fifo.h (the t33_binoracle harness on the T32 module; SKIP without T32_OEM_KO / T33_CC)
t32_binoracle_mscafifo:
	T33_OEM_KO="$(T32_OEM_KO)" ./t33_binoracle/run.sh t32-mscafifo

# T32 tisp_set_sharpness (openimp #711): the vendor tx-isp-t32.ko function (DMSC sharpness + refresh, YSP
# strength bytes + refresh, tisp_reg_write sequence) vs driver/t32/tx_isp_t32_sharp.h (SKIP without T32_OEM_KO / T33_CC)
t32_binoracle_sharp:
	T33_OEM_KO="$(T32_OEM_KO)" ./t33_binoracle/run.sh t32-sharp

# T32 tisp_s_module_control / tisp_lce_top_change_state / BCSH api setters vs the vendor tx-isp-t32.ko (openimp #717, #716)
t32_binoracle_modctl:
	T33_OEM_KO="$(T32_OEM_KO)" ./t33_binoracle/run.sh t32-modctl

t32_binoracle_lcetcs:
	T33_OEM_KO="$(T32_OEM_KO)" N=$${N:-300} MUT_N=$${MUT_N:-150} ./t33_binoracle/run.sh t32-lcetcs

t32_binoracle_bcshapi:
	T33_OEM_KO="$(T32_OEM_KO)" N=$${N:-500} ./t33_binoracle/run.sh t32-bcshapi

# T32 tisp_lsc_mirror_flip vs the vendor tx-isp-t32.ko (openimp #722): mesh exchange, counters, interp / write calls
t32_binoracle_lscmf:
	T33_OEM_KO="$(T32_OEM_KO)" N=$${N:-300} MUT_N=$${MUT_N:-100} ./t33_binoracle/run.sh t32-lscmf

# T32 tisp_func_ldc_dma_cfg / tisp_func_ldc_dma_stride (online LDC WDMA / RDMA at SET_ISP_IPC_MEM, openimp #751)
# vs driver/t32/tx_isp_t32_dma.h (SKIP without T32_OEM_KO / T33_CC)
t32_binoracle_ldcdma:
	T33_OEM_KO="$(T32_OEM_KO)" ./t33_binoracle/run.sh t32-ldcdma

# T32 tisp_top_ipc_get_mem_size / tisp_top_ipc_set_mem_cfg (top IPC words at GET / SET_ISP_IPC_MEM, openimp #759)
# vs driver/t32/tx_isp_t32_front.h (SKIP without T32_OEM_KO / T33_CC)
t32_binoracle_topipc:
	T33_OEM_KO="$(T32_OEM_KO)" ./t33_binoracle/run.sh t32-topipc

# T33 tisp_lsc_mirror_flip / do_mirror_flip (sensor mirror / flip on the LSC tables, openimp #727) vs
# driver/t32/tx_isp_t33_lscmf.h (SKIP without T33_OEM_KO / T33_CC)
t33_binoracle_lscmf:
	N=$${N:-300} MUT_N=$${MUT_N:-100} ./t33_binoracle/run.sh t33-lscmf

# T40 CCM leaf converters vs the OEM instructions (Unicorn, needs T40_OEM_KO, else SKIP)
t40_ccm_conv_host:
	./t40_ccm_conv_host.sh

# T40 CCM chain (driver/t40/tx_isp_t40_ccm_chain.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_ccm_chain_host:
	./t40_ccm_chain_host.sh

t40_ct_chain_host:
	./t40_ct_chain_host.sh

# T40 DMSC chain (driver/t40/tx_isp_t40_dmsc_chain.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_dmsc_chain_host:
	./t40_dmsc_chain_host.sh

# T40 MDNS chain (driver/t40/tx_isp_t40_mdns_chain.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_mdns_chain_host:
	./t40_mdns_chain_host.sh

# T40 YSP chain (driver/t40/tx_isp_t40_ysp_chain.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_ysp_chain_host:
	./t40_ysp_chain_host.sh

# T40 YDNS block (hand-written C of tx_isp_t40_recovered.c, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_ydns_host:
	./t40_ydns_host.sh

# T40 GIB block (hand-written C of tx_isp_t40_recovered.c, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_gib_host:
	./t40_gib_host.sh

# T40 BLC block (tx_isp_t40_blc.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_blc_host:
	./t40_blc_host.sh

# T40 AWB init / EV / process and gain / threshold chain (tx_isp_t40_awb_*.inc, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP; #84)
t40_vawb_oracle:
	./t40_vawb_oracle.sh

# T40 AE leaf / parameter functions (tx_isp_t40_ae_leaf.h, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO, T40_CC and T40_OEM_KO_FAC, else SKIP)
t40_ae_leaf_host:
	./t40_ae_leaf_host.sh

# T40 tisp_wdr_interplate vs the vendor ko instructions in Unicorn (openimp #1043; T40_OEM_KO + T40_CC, else SKIP)
t40_wdr_interplate_oracle:
	./t40_wdr_interplate_oracle.sh

# T40 CLM block vs the OEM instructions in Unicorn (driver/t40/tx_isp_t40_clm.h; T40_OEM_KO + T40_CC, else SKIP)
t40_clm_host:
	./t40_clm_host.sh

# T40 LSC chain (hand-written C of tx_isp_t40_lsc_lit.inc, built for mipsel) vs the OEM instructions (Unicorn, needs T40_OEM_KO and T40_CC, else SKIP)
t40_lsc_host:
	./t40_lsc_host.sh

# T40 ADR C chain vs literal OEM + AWB long_alogrithm/ct_detect C vs translated OEM (needs T40_TUNING_BIN
# [+ T40_OEM_DATA, T40_AWB_DUMPS], else SKIP)
t40_bitexact_host:
	./t40_bitexact_host.sh

# Lifted T40 calls: typed-pointer-scaled call arguments and dropped arguments (agg50/agg51).
# Known findings in dead or audited code are in t40_callarg_baseline.txt; a new one fails.
t40_callarg_check:
	python3 ../tools/check_ioctl_ptr_scale.py ../driver/t40/tx_isp_t40_recovered.c --call-args --baseline t40_callarg_baseline.txt

# Lifted T41 calls with dropped arguments (openimp #1114): only new findings fail; per-site triage in t41_callarg_triage.txt
t41_callarg_check:
	python3 ../tools/check_ioctl_ptr_scale.py ../driver/t41/tx_isp_t41_recovered.c --call-args --baseline t41_callarg_baseline.txt

# T41 tisp_wdr_softout_reg_refresh vs the stock function (fixtures: tools/gen_t41_wso_oracle.py, openimp #1109)
t41_wso_oracle_host: t41_wso_oracle_host.c t41_wso_oracle_expected.h ../driver/t41/tx_isp_t41_wdr_softout.h
	$(CC) -O1 -Wall -Wextra -Werror -o t41_wso_oracle_test t41_wso_oracle_host.c
	./t41_wso_oracle_test

# T41 VIC error counters: stock 13-word block, isp-w02 like stock (openimp #1112)
t41_vic_err_check:
	python3 ./t41_vic_err_check.py

# T41 user sensor register ioctl must run under the #134 sensor-release barrier mutex (#162)
t41_sensor_barrier_check:
	python3 ./t41_sensor_barrier_check.py

# T40 lifted pointers must not be bare integer literals; AWB algo deinit uses awb_algo_enable (#173)
t40_hardcoded_anchor_check:
	python3 ./t40_hardcoded_anchor_check.py

# Typed-pointer scaling in the lifted T40/T41 drivers (#186/#187 bug class): new findings fail, reviewed ones live in the baseline
# #463: cast-index / inline typed offsets / pointer loop counters (forms lifted_ptr_scale_check does not see)
t23_lift_1315_host:
	sh ./t23_lift_1315_host.sh

t21_lift_1315_check:
	sh ./t21_lift_1315_check.sh

t21_oob_1371_check:
	sh ./t21_oob_1371_check.sh

lifted_ptr_class_check:
	python3 ./lifted_ptr_class_check.py --selftest
	python3 ./lifted_ptr_class_check.py --baseline lifted_ptr_class_baseline.txt

lifted_ptr_scale_check:
	python3 ./lifted_ptr_scale_check.py --selftest
	python3 ./lifted_ptr_scale_check.py --baseline lifted_ptr_scale_baseline.txt
	python3 ./lifted_ptr_scale_check.py --expect-clean t41:tx_isp_suspend t41:tx_isp_resume t41:vic_frame_channel_streamon t41:vic_frame_channel_streamoff \
		t41:vic_frame_channel_qbuf t41:vic_frame_channel_set_fmt t41:isp_frame_done_wakeup t41:tisp_s_wdr_en t41:tx_isp_vic_start t41:isp_info_show_isra_6 \
		t41:isp_mbus_to_bayer_isra_1 t41:ivdc_core_ops_init t41:tisp_lce_clr_ram_part_0 t41:tx_isp_set_ae_algo_open_isra_23 t41:tx_isp_vin_suspend_module \
		t41:tx_isp_vin_resume_module t41:fs_resume_module t41:ispcore_suspend_module t41:vic_core_ops_init t41:tx_isp_switch_bin_isra_78 t41:tisp_switch_bin \
		t41:frame_channel_unlocked_ioctl t41:tx_isp_unlocked_ioctl t41:__fill_tisp_buffer
	@# #189 postret: OEM `jr ra` delay-slot statements restored in front of the return (class postret only)
	python3 ./lifted_ptr_scale_check.py --expect-clean t40:pop_buffer_fifo:postret t40:tisp_ae_main_mean_update:postret \
		t40:tisp_ae_params_transmit:postret t40:tisp_ae_sec_mean_update:postret t40:tisp_awb_set_statis_localtion:postret \
		t41:api_ae_set_exprinfo_attr:postret t41:tisp_msca_ch_curve_write:postret t41:tisp_wdr_get_lum_s:postret t41:vic_core_ops_init:postret \
		t40:tisp_ae_ir_en_update:postret t40:tisp_af_set_attr_refresh:postret t40:tisp_awb_get_frz:postret t40:tisp_defog_wdr_choose_para:postret \
		t40:tisp_sdns_wdr_en:postret t40:tisp_wdr_get_lum_s:postret t41:tisp_ae_api_get_antiflick:postret t41:tisp_awb_ev_update_Ywgt:postret
	@# #189 tailcall / argc: lost `jr t9` tail calls and one-argument system_reg_write calls restored (vendor41 compared)
	python3 ./lifted_ptr_scale_check.py --expect-clean t41:tisp_msca_ir_init:tailcall t41:tisp_msca_addr_ir_fifo_write:tailcall t41:system_reg_set_ae_trig:tailcall \
		t41:tisp_tstp_reg_cfg:tailcall t41:tisp_tstp_reg_cfg:argc t41:tisp_lce_clr_ram_part_0:tailcall t41:tisp_lce_clr_ram_part_0:argc \
		t41:tisp_gib_write_reg:argc t41:tisp_csc_yuv_dmo:tailcall t41:tisp_csccr_default_mode:tailcall t41:tisp_csccr_range_stretch_mode:tailcall \
		t41:tisp_csccr_range_compress_mode:tailcall t41:tisp_raw_rdma_fd_interrupt
	@# #189 pass 4 (T40, vendor T40 module + libt40-firmware compared): restored tail calls / the lost module-control mask
	python3 ./lifted_ptr_scale_check.py --expect-clean t40:system_reg_write_af:tailcall t40:tisp_s_module_control:tailcall		t40:tisp_csc_set_attr:tailcall
	@# #189 T40 layout pass: the VIC ISR has no typed-pointer finding left in any class
	python3 ./lifted_ptr_scale_check.py --expect-clean t40:isp_vic_interrupt_service_routine
	@# #189 pass 5 (T23, vendor tx-isp-t23.ko 1.3.0 compared): typed-pointer byte arithmetic restored in the live T23 functions
	python3 ./lifted_ptr_scale_check.py --expect-clean t23:ispcore_core_ops_ioctl t23:jz_isp_ccm t23:tisp_ae_mean_update
	@# #193 (from #140): lost call arguments (class arity, scanner = cast call with fewer parameters than the prototype), compared with the vendor tx-isp-t40.ko
	python3 ./lifted_ptr_scale_check.py --expect-clean t40:tisp_get_antiflicker_step:arity t40:subdev_sensor_ops_ioctl:arity t40:csi_sensor_ops_ioctl:arity \
		t40:tx_isp_vin_slake_subdev:arity t40:isp_main_pre_frame_dequeue:arity

# T40 VIC interrupt counter block and output format table are real objects, not stray anchors (#189 layout class)
t40_vic_layout_check:
	python3 ./t40_vic_layout_check.py

# T40 lost tail calls / ALU restored in lifted code, run against callee stubs (#189)
t40_lost_tail_host:
	sh ./t40_lost_tail_host.sh

t41_lift_1312_host:
	sh ./t41_lift_1312_host.sh

# T32 / T33: zeroing page allocations only through t32_dma_zpages (cache write-back, openimp #508 / #530)
t32_dma_zero_check:
	sh ./check_t32_dma_zero.sh

# T32: the defog statistics buffer lives until module exit and is cache-clean (openimp #892)
t32_defog_lifetime_check:
	sh ./check_t32_defog_lifetime.sh

# T32: IPC init, MDNS / defog DMA addresses and the zero-address guard before the IPC start (openimp #850)
t32_ipc_dma_check:
	sh ./check_t32_ipc_dma.sh

# T32 / T33: frame time stamps from the raw monotonic clock like the vendor frame_chan_event (openimp #884)
t32_frame_ts_check:
	sh ./check_t32_frame_ts.sh

# T40: private_getrawmonotonic timespec64 (no stack overwrite) + DQBUF raw monotonic stamp like the vendor frame_chan_event (openimp #886)
t40_frame_ts_check:
	sh ./check_t40_frame_ts.sh

# T40 day/night bank switch refreshes GIB from the new bank like stock (openimp #1198)
t40_dn_gib_1198_check:
	sh ./check_t40_dn_gib_1198.sh --mutate

# T40 ISP H/V flip does not survive into the next session, like the vendor (openimp #1210)
t40_flip_session_1210_check:
	sh ./check_t40_flip_session_1210.sh --mutate

# T41 tisp_suspend_all stores the save list in reg_list, vendor-equal (openimp #1213; oracle with T41_OEM_KO)
t41_suspend_all_1213_check:
	sh ./check_t41_suspend_all_1213.sh --mutate

# T41 msca init/params_update program the IR scaler like the vendor (openimp #1214; oracle with T41_OEM_KO)
t41_msca_irsca_1214_check:
	sh ./check_t41_msca_irsca_1214.sh --mutate

# T40 isp-m0 keeps the timps lines and prints the vendor antiflicker rows (openimp #1218)
t40_isp_info_1218_check:
	sh ./check_t40_isp_info_1218.sh --mutate

# T41 isp-m0 prints the stock AeDGain/AeIspDGain rows (openimp #1243)
t41_isp_info_1243_check:
	sh ./check_t41_isp_info_1243.sh --mutate

# T40 lift bugs vs the stock ko: isp_printf argument count (#1116), ISR dl print, slake 0x24 pulse (#1122), dual-MIPI channel (#1121)
t40_lift_fixes_check:
	sh ./check_t40_lift_fixes.sh --mutate

# T23: DQBUF raw monotonic stamp like the vendor frame_chan_event (openimp #887)
# Cross-SDK guards X1-X4 on the real driver source text, mutation checked (openimp #1042-#1045)
crosssdk_x1x4_check:
	sh ./check_crosssdk_x1x4.sh --mutate

t23_frame_ts_check:
	sh ./check_t23_frame_ts.sh

# T32 defog init (tx_isp_t32_defogd.c) write by write against the vendor tisp_defog_init QEMU trace (openimp #854)
t32_defog_trace_host:
	sh ./t32_defogtr/run.sh

# T33 per-frame defog (tx_isp_t33_defogpf.h: irq 10, event 3, LUT into list 12) against the T32 port on a moved section (openimp #878)
t33_defogpf_host:
	sh ./t33_defogpf/run.sh

# #505 T40 frame-start sensor apply: tx_isp_t40_expo_fs.h vs the OEM setters / workers / VIC ISR (Unicorn oracle, T40_OEM_KO)
t40_expo_fs_host:
	sh ./t40_expo_fs_host.sh

# T40 module exit gates the ISP/CSI clocks it enabled (#152)
t40_clk_teardown_check:
	sh ./check_t40_clk_teardown.sh

# T40 tisp_main_init shim runs the OEM tstp init: pipeline-top block cleared (#150)
t40_tstp_init_check:
	sh ./check_t40_tstp_init.sh

# T40 custom AE/AWB algorithm workers are woken like the vendor does (#65)
t40_custom_algo_wake_check:
	sh ./check_t40_custom_algo_wake.sh

t40_awb_ct_check:
	sh ./check_t40_awb_ct.sh

# T40 custom AE/AWB get-handle protocol: NULL / close race / interrupted wait (review 2026-11-03 H1), with mutation check
t40_algo_handle_host:
	sh ./t40_algo_handle_host.sh

# T40 tisp_wdr_log2 against the OEM instructions (unicorn; SKIP without T40_OEM_KO / T40_CC), with mutation check
t40_wdr_log2_host:
	sh ./t40_wdr_log2_host.sh

# T40 gamma EV follow-up (driver/t40/tx_isp_t40_gamma_ev.h, #204) vs the OEM instructions (Unicorn, needs T40_OEM_KO, else SKIP)
t40_gamma_ev_host:
	sh ./t40_gamma_ev_host.sh

# T40 defog soft step (driver/t40/tx_isp_t40_defog.h, #332) vs the OEM Tiziano_defog_soft (Unicorn, needs T40_OEM_KO, else SKIP)
t40_defog_host:
	sh ./t40_defog_host.sh

# T40 AE target / metering like the OEM (driver/t40/tx_isp_t40_ae_target.h, #84) vs the OEM instructions (Unicorn, needs T40_OEM_KO,
# else only the host inverse-gamma part runs and the oracle SKIPs)
t40_ae_target_host:
	sh ./t40_ae_target_host.sh

# T40 module imports no libgcc helper the kernel lacks (Kbuild guard present; built .ko checked with nm when T40_CC / T40_NM is set)
t40_ko_libgcc_check:
	sh ./t40_ko_libgcc_check.sh

# T31 module: no libgcc helper imports (openimp #1166)
t31_ko_libgcc_check:
	sh ./t31_ko_libgcc_check.sh

# T41 custom AE library path (#76)
t41_custom_ae_check:
	sh ./check_t41_custom_ae.sh

t41_custom_awb_check:
	sh ./check_t41_custom_awb.sh

t41_awb_algo_host:
	sh ./t41_awb_algo_host.sh

t41_ae_algo_host:
	sh ./t41_ae_algo_host.sh

# T20/T10 firmware -O0 vs -Os harness (builds driver/t20/tx_isp_t20_firmware.c as a host unit, so a
# missing include/type there breaks the build; openimp #373).  Needs the ingenic-sdk submodule and -m32.
t20_fw_check:
	@if [ ! -f ../external/ingenic-sdk/3.10.14/isp/t20/apical-isp/apical_static_calibrations.c ]; then \
		echo "t20_fw_check: SKIP (ingenic-sdk submodule not checked out)"; \
	else $(MAKE) --no-print-directory -C t20_fw check; fi

# T31 BCSH C curve in one array like the vendor tisp_BCSH_au32C (openimp #550)
t31_large_host:
	sh ./check_t31_large_host.sh

t31_bcsh_c_check:
	sh ./check_t31_bcsh_c.sh

# T31 AE max gains in the AE control object like the vendor (openimp #551)
t31_ae_ctrls_check:
	sh ./check_t31_ae_ctrls.sh

# T41 AF block stays off unless t41_af=1 (#179)
t41_af_gate_check:
	sh ./check_t41_af_gate.sh

# T41 RAW ring teardown / disable limit (openimp #345)
# openimp #1124: T41 IVDC REQBUFS line buffer via dma_alloc_coherent (stock mips_dma_map_ops fallback)
t41_ivdc_reqbufs_check:
	sh ./check_t41_ivdc_reqbufs.sh ../driver/t41

# openimp #1151: T41 private_dma_free_coherent = stock inline dma_free_coherent (no trap, real handle, attrs NULL)
t41_dma_free_1151_check:
	sh ./check_t41_dma_free_1151.sh --mutate ../driver/t41

# openimp #1152: T41 WDR enable/disable/set-buf send event 0x1000008 behind the WDR mode byte core+868 like stock
t41_wdr_event_1152_check:
	sh ./check_t41_wdr_event_1152.sh --mutate ../driver/t41

# openimp #1129: T41/T30 lifted isp_printf argument lists (stock format + arguments), --mutate self-test
printf_args_1129_check:
	sh ./check_printf_args_1129.sh --mutate ../driver

# openimp #1132: T41 tisp_wdr_get_data 24-bit unpack (stock lwl/lwr model + source guard)
t23_awb_ct_prior_1136_check:
	sh ./check_t23_awb_ct_prior_1136.sh --mutate ../driver/t23

t41_wdr_unpack_1132_check:
	sh ./check_t41_wdr_unpack_1132.sh --mutate ../driver/t41

# openimp #1165: T41 tisp_wdr_process + ev writers by symbol name (source guard; stock oracle with T41_OEM_KO/T41_OBJ)
t41_wdr_process_1165_check:
	sh ./check_t41_wdr_process_1165.sh --mutate ../driver/t41

# openimp #1167: no new &ivdc_threshold_line (lifted stock .bss anchor) use in compiled T41 code
t41_anchor_1167_check:
	python3 ./t41_anchor_1167_check.py --mutate

# openimp #1131 (T41 part): unresolved jalr -> isp_printf sites (stock tx-isp-t41.ko spot checks)
t41_jalr_1131_check:
	sh ./check_t41_jalr_1131.sh --mutate ../driver/t41

# openimp #1103 (T41): /proc/jz/isp isp-m2, isp-ivdc, isp-fs open/show like stock
t41_procfs_1103_check:
	sh ./check_t41_procfs_1103.sh --mutate ../driver/t41

t21_procfs_1103_check:
	sh ./check_t21_procfs_1103.sh --mutate ../driver/t21

# openimp #1103 (T40): isp-w02 write like stock isp_vic_cmd_set; #1232 VIC completion +0x2a0
t40_procfs_1103_check:
	sh ./check_t40_procfs_1103.sh --mutate ../driver/t40

t41_raw_teardown_check:
	sh ./check_t41_raw_teardown.sh

clean:
	$(RM) $(TESTS)
	$(MAKE) -C t20_fw clean
	$(RM) tx_isp_t31_wdr_test tx_isp_t31_wdr_runtime_test
	$(RM) tx_isp_t41_awb_frame_test
	$(RM) tx_isp_t41_awb_control_test
	$(RM) tx_isp_t41_awb_runtime_test
	$(RM) tx_isp_t41_awb_detect_test
	$(RM) tx_isp_t41_awb_long_test
	$(RM) t20_fifo_467_host_test t30_tuning_ctl_host_test t30_ae_manual_host_test t30_fps_cnt_host_test t30_ae_gain_host_test t30_system_item_host_test t31_awb_simd_host_test t31_awb_defs.inc t31_awb_region.inc tx_isp_t41_tuning_ctl_test t21_sepia_host_test t21_it_block_host_test t30_stab_host_test t30_gctrl_host_test t20_expr_time_host_test t31_sharpness_host_test t31_ae_step_host_test sinfo_vendor_host_test
	$(RM) tx_isp_t41_awb_stats_test
	$(RM) tx_isp_math_test tx_isp_modulation_test \
		tx_isp_awb_mesh_test \
		tx_isp_t41_tmo_test \
		tx_isp_t41_tmo_map_test \
		tx_isp_t41_awb_test \
		tx_isp_t41_modctl_test tx_isp_t41_drc_ratio_test tx_isp_t41_dpc_ratio_test tx_isp_t41_csc_ctl_test tx_isp_t41_ccm_manual_test tx_isp_t41_gamma_ctl_test tx_isp_t41_ccm_test tx_isp_t41_bcsh_test tx_isp_t41_hvflip_test tx_isp_t41_ae_test tx_isp_t41_gib_test tx_isp_t41_awb_gain_test tx_isp_t41_sensor_gain_test \
		tx_isp_t41_color_route_test \
		tx_isp_daynight_test \
		tx_isp_subdev_abi_test tx_isp_subdev_test \
		tx_isp_remote_event_test \
		tx_isp_state_test \
		tx_isp_sinfo_abi_test \
		tx_isp_sensor_format_test \
		tx_isp_reg_profile_test \
		tx_isp_callback_plan_test tx_isp_tuning_abi_test \
		tx_isp_frame_abi_test tx_isp_frame_channel_test \
		tx_isp_frame_format_test \
		tx_isp_frame_layout_test \
		tx_isp_video_queue_test \
		tx_isp_region_allocator_test \
		tx_isp_exposure_test tx_isp_t31_adr_test tx_isp_scaler_test \
		tx_isp_t31_mdns_test tx_isp_t31_sensor_policy_test tx_isp_t41_capture_gate_test

# T23/T31 GetAwbZone block: stock scaling and freshness (tx_isp_awb_zone.h)
TESTS += tx_isp_awb_zone_test
tx_isp_awb_zone_test: tx_isp_awb_zone_test.c \
		../driver/include/tx_isp/tx_isp_awb_zone.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<
clean: clean-awb-zone
.PHONY: clean-awb-zone t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t31_large_host
clean-awb-zone:
	$(RM) tx_isp_awb_zone_test

# T41 GetAwbStatistics planes: freshness contract (tx_isp_t41_awb_zone_report.h)
TESTS += tx_isp_t41_awb_zone_report_test
tx_isp_t41_awb_zone_report_test: tx_isp_t41_awb_zone_report_test.c \
		../driver/t41/tx_isp_t41_awb_zone_report.h ../driver/include/tx_isp/tx_isp_awb_zone.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<
clean: clean-t41-awb-zone-report
.PHONY: clean-t41-awb-zone-report t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t31_large_host
clean-t41-awb-zone-report:
	$(RM) tx_isp_t41_awb_zone_report_test

# T10/T20 GetAwbZone (driver/t20 tuning, T2X_CID_AWB_ZONE)
TESTS += tx_isp_t2x_awb_zone_test
tx_isp_t2x_awb_zone_test: tx_isp_t2x_awb_zone_test.c \
		../driver/include/tx_isp/tx_isp_t2x_awb_zone.h
	$(CC) $(CFLAGS) -I../driver/include -o $@ $<
clean: clean-t2x-awb-zone
.PHONY: clean-t2x-awb-zone t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_apiset_oracle t32_apiparset_oracle t32_apiattr_oracle t32_apiag_oracle t32_apiratio_oracle t32_apictl_oracle t32_apiscl_oracle t32_apidfg_oracle t32_apistat_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t32_ispisr_oracle t32_isppad_oracle t32_ispinit_oracle t32_ispioctl_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_lscm_oracle t32_ctio_oracle t31_large_host
clean-t2x-awb-zone:
	$(RM) tx_isp_t2x_awb_zone_test

t32_priv_oracle:
	sh ./t32_oracle/run.sh t32_priv_oracle

t32_privx_oracle:
	sh ./t32_oracle/run.sh t32_privx_oracle
t32_apiset_oracle:
	sh ./t32_oracle/run.sh t32_apiset_oracle

t32_apiattr_oracle:
	sh ./t32_oracle/run.sh t32_apiattr_oracle

t32_apiag_oracle:
	sh ./t32_oracle/run.sh t32_apiag_oracle

t32_apiratio_oracle:
	sh ./t32_oracle/run.sh t32_apiratio_oracle

t32_apictl_oracle:
	sh ./t32_oracle/run.sh t32_apictl_oracle

t32_apiscl_oracle:
	sh ./t32_oracle/run.sh t32_apiscl_oracle

t32_apidfg_oracle:
	sh ./t32_oracle/run.sh t32_apidfg_oracle

t32_apistat_oracle:
	sh ./t32_oracle/run.sh t32_apistat_oracle
.PHONY: clean-t2x-awb-zone t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_wrap_oracle t32_dispatch_oracle t32_wdr5_oracle t32_vin_oracle t32_param_oracle t32_tstp_oracle t32_sinfo_oracle t32_wdr6_oracle t32_vbuf_oracle t32_csi_oracle t32_event_oracle t32_vicops_oracle t32_wdr7_oracle t32_fspm_oracle t32_rcfgv_oracle t32_dma_oracle t32_freset_oracle t32_lcem_oracle t32_aetrig_oracle t32_ctune_oracle t32_regmap_oracle t32_blkglue_oracle t32_vicdev_oracle t32_aeinfo_oracle t31_large_host

t32_wrap_oracle:
	sh ./t32_oracle/run.sh t32_wrap_oracle

t32_dispatch_oracle:
	sh ./t32_oracle/run.sh t32_dispatch_oracle

t32_sysreg_oracle:
	sh ./t32_oracle/run.sh t32_sysreg_oracle
t32_misc_oracle:
	sh ./t32_oracle/run.sh t32_misc_oracle

t32_sensop_oracle:
	sh ./t32_oracle/run.sh t32_sensop_oracle

# T23 /dev/misc-ivdc ioctl vs the vendor flow (openimp #767)
# ae_speed set 2 on the lifted T21 / T23 law + T40 / T41 wiring guard (openimp #1157)
t2x_ae_set2_host:
	./t2x_ae_set2_host.sh
# ae_speed bin snapshot per word, reload hook, mode-3 clamp (openimp #1160)
# oimp_ae_plus on the Apical SoCs T10 / T20 / T30 (openimp #1188): switch-off identity, bounds, closed loop
ae_speed_apical_host:
	$(CC) -O1 -Wall -Wextra -Werror ae_speed_apical_host.c -lm -o /tmp/ae_speed_apical_host.$$$$ && /tmp/ae_speed_apical_host.$$$$; r=$$?; rm -f /tmp/ae_speed_apical_host.$$$$; exit $$r

# oimp_awb_plus on the Apical SoCs T10 / T20 / T30 (openimp #1133): sat weight vs the T32 leaf, gray world vs the T41 leaf
dn_vis_mod_host:
	$(CC) -O1 -Wall -Wextra -Werror dn_vis_mod_host.c -o /tmp/dn_vis_mod_host.$$$$ && /tmp/dn_vis_mod_host.$$$$; r=$$?; rm -f /tmp/dn_vis_mod_host.$$$$; exit $$r

check_dn_vis_t2x:
	sh ./check_dn_vis_t2x.sh

dn_vis_apical_host:
	$(CC) -O1 -Wall -Wextra -Werror dn_vis_apical_host.c -o /tmp/dn_vis_apical_host.$$$$ && /tmp/dn_vis_apical_host.$$$$; r=$$?; rm -f /tmp/dn_vis_apical_host.$$$$; exit $$r

check_dn_vis_7soc:
	sh ./check_dn_vis_7soc.sh

awb_gwfb_t2x_host:
	$(CC) -O1 -Wall -Wextra -Werror awb_gwfb_t2x_host.c -o /tmp/awb_gwfb_t2x_host.$$$$ && /tmp/awb_gwfb_t2x_host.$$$$; r=$$?; rm -f /tmp/awb_gwfb_t2x_host.$$$$; exit $$r

check_awb_gwfb_t21_t23:
	sh ./check_awb_gwfb_t21_t23.sh

awb_apical_host:
	$(CC) -O1 -Wall -Wextra -Werror awb_apical_host.c -o /tmp/awb_apical_host.$$$$ && /tmp/awb_apical_host.$$$$; r=$$?; rm -f /tmp/awb_apical_host.$$$$; exit $$r

t2x_ae_speed_snapshot_host:
	$(CC) -O1 -Wall -Wextra -Werror t2x_ae_speed_snapshot_host.c -o /tmp/t2x_ae_speed_snapshot_host.$$$$ && /tmp/t2x_ae_speed_snapshot_host.$$$$; r=$$?; rm -f /tmp/t2x_ae_speed_snapshot_host.$$$$; exit $$r

# T23 switchable AE fall speed, default off (openimp #1104)
t23_ae_speed_host:
	$(CC) -O1 -Wall -Wextra -Werror t23_ae_speed_host.c -o /tmp/t23_ae_speed_host.$$$$ && /tmp/t23_ae_speed_host.$$$$; r=$$?; rm -f /tmp/t23_ae_speed_host.$$$$; exit $$r

t23_ivmisc_host:
	$(CC) -O1 -Wall -Wextra -Werror t23_ivmisc_host.c -o /tmp/t23_ivmisc_host.$$$$ && /tmp/t23_ivmisc_host.$$$$; r=$$?; rm -f /tmp/t23_ivmisc_host.$$$$; exit $$r

# T23 core clock parents / rates from the module parameters like the vendor activation (openimp #813)
t23_clk_host:
	$(CC) -O1 -Wall -Wextra -Werror t23_clk_host.c -o /tmp/t23_clk_host.$$$$ && /tmp/t23_clk_host.$$$$; r=$$?; rm -f /tmp/t23_clk_host.$$$$; exit $$r

# T23 IVDC direct-mode register values vs the vendor QEMU trace (openimp #767)
# T23 flip routing: one source of truth for HV_FLIP / HFLIP / VFLIP mixes (openimp #829)
t23_hvflip_route_host:
	sh ./t23_hvflip_route_host.sh

t23_ivdc_direct_host:
	$(CC) -O1 -Wall -Wextra -Werror t23_ivdc_direct_host.c -o /tmp/t23_ivdc_direct_host.$$$$ && /tmp/t23_ivdc_direct_host.$$$$ t23/vendor-1.3.0-ivdc-regs.txt; r=$$?; rm -f /tmp/t23_ivdc_direct_host.$$$$; exit $$r

# T33/T32 IVDC soft-reset wait bounded to 1 s + one CPM retry, -110 (openimp #756, beyond vendor)
t33_ivdc_mode_host:
	$(CC) -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I./t32_oracle -I../driver/t32 t33_ivdc_mode_host.c t32_oracle/env.c -no-pie -o /tmp/t33_ivdc_mode_host.$$$$ && /tmp/t33_ivdc_mode_host.$$$$; r=$$?; rm -f /tmp/t33_ivdc_mode_host.$$$$; exit $$r

# T32 tisp_sdns_intp ratio tail, SDK 2.1.0 (openimp #928)
t32_sdns_ratio_host:
	$(CC) -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I./t32_oracle -I../driver/t32 t32_sdns_ratio_host.c t32_oracle/env.c -no-pie -o /tmp/t32_sdns_ratio_host.$$$$ && /tmp/t32_sdns_ratio_host.$$$$; r=$$?; rm -f /tmp/t32_sdns_ratio_host.$$$$; exit $$r

t33_tmo_hvflip_host:
	$(CC) -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I./t32_oracle -I../driver/t32 t33_tmo_hvflip_host.c t32_oracle/env.c -no-pie -o /tmp/t33_tmo_hvflip_host.$$$$ && /tmp/t33_tmo_hvflip_host.$$$$; r=$$?; rm -f /tmp/t33_tmo_hvflip_host.$$$$; exit $$r

t32_clk_defaults_check:
	sh ./check_t32_clk_defaults.sh

t33_tmo_flip_check:
	sh ./check_t33_tmo_flip.sh

t33_mem_slots_check:
	sh ./check_t33_mem_slots.sh

t32_flip_lock_check:
	sh ./check_t32_flip_lock.sh

t32_sensor_flip_abi_check:
	sh ./check_t32_sensor_flip_abi.sh

t32_vic_err_check:
	sh ./check_t32_vic_err.sh

# T32 AE exposure at the VIC frame start like the vendor fs_work_kthread (openimp #1327)
t32_expo_fs_1327_check:
	sh ./check_t32_expo_fs.sh ../driver/t32

t33_calgo_host:
	$(CC) -O1 -Wall -Wextra -Werror -Wno-unused-function -I. -I../driver/t32 t33_calgo_host.c -o /tmp/t33_calgo_host.$$$$ && /tmp/t33_calgo_host.$$$$; r=$$?; rm -f /tmp/t33_calgo_host.$$$$; exit $$r

t33_ivdc_timeout_host:
	$(CC) -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I./t32_oracle -I../driver/t32 t33_ivdc_timeout_host.c t32_oracle/env.c -no-pie -o /tmp/t33_ivdc_timeout_host.$$$$ && /tmp/t33_ivdc_timeout_host.$$$$; r=$$?; rm -f /tmp/t33_ivdc_timeout_host.$$$$; exit $$r

t32_ivdc_oracle:
	sh ./t32_oracle/run.sh t32_ivdc_oracle

t32_txcore6_oracle:
	sh ./t32_oracle/run.sh t32_txcore6_oracle

t32_vin_oracle:
	sh ./t32_oracle/run.sh t32_vin_oracle

t32_param_oracle:
	sh ./t32_oracle/run.sh t32_param_oracle

t32_tstp_oracle:
	sh ./t32_oracle/run.sh t32_tstp_oracle

t32_sinfo_oracle:
	sh ./t32_oracle/run.sh t32_sinfo_oracle

t32_vbuf_oracle:
	sh ./t32_oracle/run.sh t32_vbuf_oracle

t32_csi_oracle:
	sh ./t32_oracle/run.sh t32_csi_oracle

t32_event_oracle:
	sh ./t32_oracle/run.sh t32_event_oracle

t32_vicops_oracle:
	sh ./t32_oracle/run.sh t32_vicops_oracle

t32_fspm_oracle:
	sh ./t32_oracle/run.sh t32_fspm_oracle

t32_rcfgv_oracle:
	sh ./t32_oracle/run.sh t32_rcfgv_oracle

t32_dma_oracle:
	sh ./t32_oracle/run.sh t32_dma_oracle

t32_freset_oracle:
	sh ./t32_oracle/run.sh t32_freset_oracle

t32_lcem_oracle:
	sh ./t32_oracle/run.sh t32_lcem_oracle

t32_aetrig_oracle:
	sh ./t32_oracle/run.sh t32_aetrig_oracle

t32_ctune_oracle:
	sh ./t32_oracle/run.sh t32_ctune_oracle

t32_regmap_oracle:
	sh ./t32_oracle/run.sh t32_regmap_oracle

t32_blkglue_oracle:
	sh ./t32_oracle/run.sh t32_blkglue_oracle

t32_vicdev_oracle:
	sh ./t32_oracle/run.sh t32_vicdev_oracle

t32_aeinfo_oracle:
	sh ./t32_oracle/run.sh t32_aeinfo_oracle

t32_fch_oracle:
	sh ./t32_oracle/run.sh t32_fch_oracle

t32_ivmisc_oracle:
	sh ./t32_oracle/run.sh t32_ivmisc_oracle

t32_sinp_oracle:
	sh ./t32_oracle/run.sh t32_sinp_oracle

t32_fchdq_oracle:
	sh ./t32_oracle/run.sh t32_fchdq_oracle

t32_ivdcc_oracle:
	sh ./t32_oracle/run.sh t32_ivdcc_oracle

t32_ivdci_oracle:
	sh ./t32_oracle/run.sh t32_ivdci_oracle

t32_fchio_oracle:
	sh ./t32_oracle/run.sh t32_fchio_oracle

t32_fchrq_oracle:
	sh ./t32_oracle/run.sh t32_fchrq_oracle

t32_fchqb_oracle:
	sh ./t32_oracle/run.sh t32_fchqb_oracle
t32_fchev_oracle:
	sh ./t32_oracle/run.sh t32_fchev_oracle
t32_ivdcp_oracle:
	sh ./t32_oracle/run.sh t32_ivdcp_oracle
t32_vicio_oracle:
	sh ./t32_oracle/run.sh t32_vicio_oracle

t32_ssio_oracle:
	sh ./t32_oracle/run.sh t32_ssio_oracle

t32_ssior_oracle:
	sh ./t32_oracle/run.sh t32_ssior_oracle

t32_srel_oracle:
	sh ./t32_oracle/run.sh t32_srel_oracle

t32_fsioc_oracle:
	sh ./t32_oracle/run.sh t32_fsioc_oracle

t32_fsaov_oracle:
	sh ./t32_oracle/run.sh t32_fsaov_oracle

t32_vicstr_oracle:
	sh ./t32_oracle/run.sh t32_vicstr_oracle

t32_ivclk_oracle:
	sh ./t32_oracle/run.sh t32_ivclk_oracle

t32_sreg_oracle:
	sh ./t32_oracle/run.sh t32_sreg_oracle
.PHONY: clean-t2x-awb-zone t32_awbdv_oracle t32_awblg1_oracle t32_awblg2_oracle t32_awblg3_oracle t32_awblg4_oracle t32_awblg5_oracle t32_awblg6_oracle t32_awbpr1_oracle t32_awbpr2_oracle t32_awbpr3_oracle t32_ispcore_oracle t32_isptun_oracle t32_ispev_oracle t32_ispfw_oracle t32_ispmem_oracle t32_ispwork_oracle t32_isppm_oracle t32_ispclk_oracle t32_ispsync_oracle t32_ispprep_oracle t32_ispi2c_oracle t32_ispclkp_oracle t32_ispsoff_oracle t32_ispslake_oracle t32_ispss_oracle t32_ispact_oracle t32_ispfd_oracle t32_ispres_oracle t32_ispcmd_oracle t32_vicisr_oracle t31_large_host

t32_ispcore_oracle:
	sh ./t32_oracle/run.sh t32_ispcore_oracle

t32_isptun_oracle:
	sh ./t32_oracle/run.sh t32_isptun_oracle

t32_ispev_oracle:
	sh ./t32_oracle/run.sh t32_ispev_oracle

t32_ispfw_oracle:
	sh ./t32_oracle/run.sh t32_ispfw_oracle

t32_ispmem_oracle:
	sh ./t32_oracle/run.sh t32_ispmem_oracle

t32_ispwork_oracle:
	sh ./t32_oracle/run.sh t32_ispwork_oracle

t32_isppm_oracle:
	sh ./t32_oracle/run.sh t32_isppm_oracle

t32_ispclk_oracle:
	sh ./t32_oracle/run.sh t32_ispclk_oracle

t32_ispsync_oracle:
	sh ./t32_oracle/run.sh t32_ispsync_oracle

t32_ispprep_oracle:
	sh ./t32_oracle/run.sh t32_ispprep_oracle

t32_ispi2c_oracle:
	sh ./t32_oracle/run.sh t32_ispi2c_oracle

t32_ispclkp_oracle:
	sh ./t32_oracle/run.sh t32_ispclkp_oracle

t32_ispsoff_oracle:
	sh ./t32_oracle/run.sh t32_ispsoff_oracle

t32_ispslake_oracle:
	sh ./t32_oracle/run.sh t32_ispslake_oracle

t32_ispss_oracle:
	sh ./t32_oracle/run.sh t32_ispss_oracle

t32_ispact_oracle:
	sh ./t32_oracle/run.sh t32_ispact_oracle

t32_ispfd_oracle:
	sh ./t32_oracle/run.sh t32_ispfd_oracle

t32_ispres_oracle:
	sh ./t32_oracle/run.sh t32_ispres_oracle

t32_ispcmd_oracle:
	sh ./t32_oracle/run.sh t32_ispcmd_oracle

t32_vicisr_oracle:
	sh ./t32_oracle/run.sh t32_vicisr_oracle
t32_txriscv_oracle:
	sh ./t32_oracle/run.sh t32_txriscv_oracle

t32_txirq_oracle:
	sh ./t32_oracle/run.sh t32_txirq_oracle

t32_txattr_oracle:
	sh ./t32_oracle/run.sh t32_txattr_oracle

t32_fops_oracle:
	sh ./t32_oracle/run.sh t32_fops_oracle

t32_tuning_oracle:
	sh ./t32_oracle/run.sh t32_tuning_oracle

t32_aov_oracle:
	sh ./t32_oracle/run.sh t32_aov_oracle

t32_ldcattr_oracle:
	sh ./t32_oracle/run.sh t32_ldcattr_oracle

t32_txcore_oracle:
	sh ./t32_oracle/run.sh t32_txcore_oracle

t32_txvin_oracle:
	sh ./t32_oracle/run.sh t32_txvin_oracle

t32_txcsi_oracle:
	sh ./t32_oracle/run.sh t32_txcsi_oracle

t32_txvic_oracle:
	sh ./t32_oracle/run.sh t32_txvic_oracle

t32_txremove_oracle:
	sh ./t32_oracle/run.sh t32_txremove_oracle

t32_txsinfo_oracle:
	sh ./t32_oracle/run.sh t32_txsinfo_oracle

t32_txioctl_oracle:
	sh ./t32_oracle/run.sh t32_txioctl_oracle

t32_txlink_oracle:
	sh ./t32_oracle/run.sh t32_txlink_oracle

t32_txmisc_oracle:
	sh ./t32_oracle/run.sh t32_txmisc_oracle

t32_txprobe_oracle:
	sh ./t32_oracle/run.sh t32_txprobe_oracle

t32_txinit_oracle:
	sh ./t32_oracle/run.sh t32_txinit_oracle

t32_txbin_oracle:
	sh ./t32_oracle/run.sh t32_txbin_oracle

t32_txtick_oracle:
	sh ./t32_oracle/run.sh t32_txtick_oracle

t32_txgraph_oracle:
	sh ./t32_oracle/run.sh t32_txgraph_oracle

t32_txframe_oracle:
	sh ./t32_oracle/run.sh t32_txframe_oracle

t32_txivdc_oracle:
	sh ./t32_oracle/run.sh t32_txivdc_oracle

t32_txfs_oracle:
	sh ./t32_oracle/run.sh t32_txfs_oracle

t32_txsubdev_oracle:
	sh ./t32_oracle/run.sh t32_txsubdev_oracle

t32_txisp_oracle:
	sh ./t32_oracle/run.sh t32_txisp_oracle

t32_txcprobe_oracle:
	sh ./t32_oracle/run.sh t32_txcprobe_oracle

t32_txgctrl_oracle:
	sh ./t32_oracle/run.sh t32_txgctrl_oracle

t32_txsctrl_oracle:
	sh ./t32_oracle/run.sh t32_txsctrl_oracle

t32_txuio_oracle:
	sh ./t32_oracle/run.sh t32_txuio_oracle

t32_corefd_oracle:
	sh ./t32_oracle/run.sh t32_corefd_oracle

t32_kmod_oracle:
	sh ./t32_oracle/run.sh t32_kmod_oracle

t32_binfile_oracle:
	sh ./t32_oracle/run.sh t32_binfile_oracle

t32_ctrl_oracle:
	sh ./t32_oracle/run.sh t32_ctrl_oracle

t32_tabcpy_oracle:
	sh ./t32_oracle/run.sh t32_tabcpy_oracle

t32_defogw_oracle:
	sh ./t32_oracle/run.sh t32_defogw_oracle

t32_lsf_oracle:
	sh ./t32_oracle/run.sh t32_lsf_oracle

t32_creset_oracle:
	sh ./t32_oracle/run.sh t32_creset_oracle

t32_treset_oracle:
	sh ./t32_oracle/run.sh t32_treset_oracle

t32_vincmd_oracle:
	sh ./t32_oracle/run.sh t32_vincmd_oracle

t32_mipi_oracle:
	sh ./t32_oracle/run.sh t32_mipi_oracle

t32_vicmd_oracle:
	sh ./t32_oracle/run.sh t32_vicmd_oracle

t32_defogcw_oracle:
	sh ./t32_oracle/run.sh t32_defogcw_oracle

t32_loadpar_oracle:
	sh ./t32_oracle/run.sh t32_loadpar_oracle

t32_lce41l_oracle:
	sh ./t32_oracle/run.sh t32_lce41l_oracle

t32_lce41_oracle:
	sh ./t32_oracle/run.sh t32_lce41_oracle

t32_defogs_oracle:
	sh ./t32_oracle/run.sh t32_defogs_oracle

t32_tmo14_oracle:
	sh ./t32_oracle/run.sh t32_tmo14_oracle

t32_tmo14a_oracle:
	sh ./t32_oracle/run.sh t32_tmo14a_oracle

t32_tmo14b_oracle:
	sh ./t32_oracle/run.sh t32_tmo14b_oracle

t32_tmo14c_oracle:
	sh ./t32_oracle/run.sh t32_tmo14c_oracle

t32_tmo14d_oracle:
	sh ./t32_oracle/run.sh t32_tmo14d_oracle

t32_tmo14e_oracle:
	sh ./t32_oracle/run.sh t32_tmo14e_oracle

# openimp #280: the vendor tables of tx_isp_t32_tmotab.h equal data.c of the recovered tree (2e2e06bc)
t32_tmotab_check:
	python3 ./t32_oracle/tmotab_check.py ..

# openimp #234: the RDNS row table of tx_isp_t32_rdnstab.h equals data.c of the recovered tree (2e2e06bc)
t32_rdnstab_check:
	python3 ./t32_oracle/rdnstab_check.py ..


t32_ispisr_oracle:
	sh ./t32_oracle/run.sh t32_ispisr_oracle

t32_isppad_oracle:
	sh ./t32_oracle/run.sh t32_isppad_oracle

t32_ispinit_oracle:
	sh ./t32_oracle/run.sh t32_ispinit_oracle

t32_ispioctl_oracle:
	sh ./t32_oracle/run.sh t32_ispioctl_oracle
	sh ./t32_oracle/run.sh t32_aeinfo_oracle t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_awbdein_oracle:
	sh ./t32_oracle/run.sh t32_awbdein_oracle t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_vicmdma_oracle:
	sh ./t32_oracle/run.sh t32_vicmdma_oracle t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_aealgo_oracle:
	sh ./t32_oracle/run.sh t32_aealgo_oracle t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_aeirq_oracle:
	sh ./t32_oracle/run.sh t32_aeirq_oracle t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_aeupd_oracle:
	sh ./t32_oracle/run.sh t32_aeupd_oracle t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_lcepar_oracle:
	sh ./t32_oracle/run.sh t32_lcepar_oracle t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_lceirq_oracle:
	sh ./t32_oracle/run.sh t32_lceirq_oracle t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_apiget_oracle:
	sh ./t32_oracle/run.sh t32_apiget_oracle t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_dnref_oracle:
	sh ./t32_oracle/run.sh t32_dnref_oracle t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_dnctl_oracle:
	sh ./t32_oracle/run.sh t32_dnctl_oracle t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_longev_oracle:
	sh ./t32_oracle/run.sh t32_longev_oracle t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_lcewake_oracle:
	sh ./t32_oracle/run.sh t32_lcewake_oracle t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle

t32_longtg_oracle:
	sh ./t32_oracle/run.sh t32_longtg_oracle t32_apiset_oracle t32_apiparset_oracle t32_lscm_oracle t32_ctio_oracle
t32_lscm_oracle:
	sh ./t32_oracle/run.sh t32_lscm_oracle t32_ctio_oracle
t32_ctio_oracle:
	sh ./t32_oracle/run.sh t32_ctio_oracle

t32_apiparset_oracle:
	sh ./t32_oracle/run.sh t32_apiparset_oracle

t32_aedein_oracle:
	sh ./t32_oracle/run.sh t32_aedein_oracle

t32_intpclr_oracle:
	sh ./t32_oracle/run.sh t32_intpclr_oracle

t32_sfraw_oracle:
	sh ./t32_oracle/run.sh t32_sfraw_oracle

t32_swdr_oracle:
	sh ./t32_oracle/run.sh t32_swdr_oracle

t32_lcetg_oracle:
	sh ./t32_oracle/run.sh t32_lcetg_oracle

t32_lceinit_oracle:
	sh ./t32_oracle/run.sh t32_lceinit_oracle

t32_blkirq_oracle:
	sh ./t32_oracle/run.sh t32_blkirq_oracle

t32_tmoblk_oracle:
	sh ./t32_oracle/run.sh t32_tmoblk_oracle

t32_dbg_oracle:
	sh ./t32_oracle/run.sh t32_dbg_oracle

t32_dbgp_oracle:
	sh ./t32_oracle/run.sh t32_dbgp_oracle

t32_dbgi_oracle:
	sh ./t32_oracle/run.sh t32_dbgi_oracle
t32_info1_oracle:
	sh ./t32_oracle/run.sh t32_info1_oracle
t32_info2_oracle:
	sh ./t32_oracle/run.sh t32_info2_oracle
t32_info3_oracle:
	sh ./t32_oracle/run.sh t32_info3_oracle
t32_info4_oracle:
	sh ./t32_oracle/run.sh t32_info4_oracle
t32_pshow_oracle:
	sh ./t32_oracle/run.sh t32_pshow_oracle

t32_sh1_oracle:
	sh ./t32_oracle/run.sh t32_sh1_oracle

t32_tpr1_oracle:
	sh ./t32_oracle/run.sh t32_tpr1_oracle

t32_tpr2_oracle:
	sh ./t32_oracle/run.sh t32_tpr2_oracle

t32_tpr3_oracle:
	sh ./t32_oracle/run.sh t32_tpr3_oracle

t32_sh2_oracle:
	sh ./t32_oracle/run.sh t32_sh2_oracle

t32_sh3_oracle:
	sh ./t32_oracle/run.sh t32_sh3_oracle

t32_tmo_ev_1332_check:
	sh ./check_t32_tmo_ev_1332.sh ../driver/t32

t32_csc_api_1321_check:
	sh ./check_t32_csc_api_1321.sh ../driver/t32

t32_ydns_thr_1321_check:
	sh ./check_t32_ydns_thr_1321.sh ../driver/t32

t32_gc4653_port_check:
	sh ./check_t32_gc4653_port.sh ../sensor-src/t32/gc4653.c

# T32 isp-m0 vendor ISP INFO Ae / AWB / GIB items for the light-box sampler (openimp #1345)
t32_ispinfo_1345_check:
	sh ./check_t32_ispinfo_1345.sh ../driver/t32

# T32 lock order aec_lock -> pf_lock: no AE work cancel / aec_lock under pf_lock (openimp #1352, stream-stop deadlock)
t32_pf_aec_lock_1352_check:
	sh ./check_t32_pf_aec_lock_1352.sh --mutate ../driver/t32

t32_antiflick_1355_check:
	sh ./check_t32_antiflick_1355.sh --mutate ../driver/t32

antiflick_xsoc_1357_check:
	sh ./check_antiflick_xsoc_1357.sh --mutate ../driver

ae_presets_1358_check:
	sh ./check_ae_presets_1358.sh --mutate ../driver

# T32/T33 SetFaceAwb on the live AWB + replay, getters before the first attach (openimp #1359, #1358)
faceawb_getters_1359_check:
	sh ./check_faceawb_getters_1359.sh --mutate ../driver

# T40 tuning sets before the session's block init kept + replayed; T31/T21/T30/T41 context at core init (openimp #1360)
ae_presets_xsoc_1360_check:
	sh ./check_ae_presets_xsoc_1360.sh --mutate ../driver

t32_ldc_reset_check:
	sh ./check_t32_ldc_reset.sh ../driver/t32

t32_last_close_check:
	sh ./check_t32_last_close.sh ../driver/t32

t33_ldc_lut_1c_check:
	sh ./check_t33_ldc_lut_1c.sh ../driver/t32

t32_ldc_guards_check:
	sh ./check_t32_ldc_guards.sh ../driver/t32

t21_ae_speed_host:
	$(CC) -O1 -Wall -Wextra -Werror t21_ae_speed_host.c -o /tmp/t21_ae_speed_host.$$$$ && /tmp/t21_ae_speed_host.$$$$; r=$$?; rm -f /tmp/t21_ae_speed_host.$$$$; exit $$r

ae_speed_guard_host:
	$(CC) -O1 -Wall -Wextra -Werror ae_speed_guard_host.c -o /tmp/ae_speed_guard_host.$$$$ && /tmp/ae_speed_guard_host.$$$$; r=$$?; rm -f /tmp/ae_speed_guard_host.$$$$; exit $$r

t4x_ae_speed_host:
	$(CC) -O1 -Wall -Wextra -Werror t4x_ae_speed_host.c -o /tmp/t4x_ae_speed_host.$$$$ && /tmp/t4x_ae_speed_host.$$$$; r=$$?; rm -f /tmp/t4x_ae_speed_host.$$$$; exit $$r

t41_printf_1139_check:
	sh ./check_t41_printf_1139.sh --mutate ../driver/t41

t40_printf_1146_check:
	sh ./check_t40_printf_1146.sh --mutate ../driver/t40

oracle_fix_1205_check:
	python3 ./oracle_fix_1205_check.py --mutate

oracle_fix_1205b_check:
	python3 ./oracle_fix_1205b_check.py --mutate

t41_wdr_en_host:
	sh ./t41_wdr_en_host.sh --mutate

t41_lc_1144_check:
	sh ./check_t41_lc_1144.sh --mutate ../driver/t41

# T31 isp_memopt default 0 like the stock module (Lu-Fi/openimp#1154)
t31_memopt_1154_check:
	sh ./check_t31_memopt_1154.sh ../driver/t31

awb_grayworld_host:
	sh ./awb_grayworld_host.sh

# AWB hold point hygiene: mean of the last 4 good points, dropped on reload (#1133 M5)
awb_hold_hygiene_host:
	$(CC) -O1 -Wall -Wextra -Werror awb_hold_hygiene_host.c -o /tmp/awb_hold_hygiene_host.$$$$ && /tmp/awb_hold_hygiene_host.$$$$; r=$$?; rm -f /tmp/awb_hold_hygiene_host.$$$$; exit $$r

# AWB study (#1133, A' / B / C): shared hold / EV-blend / saturation leaves vs the T41 / T32 ports, tiziano-1 adapter
# switch-off byte identity; with T23_OEM_KO also the EV blend vs the vendor T23 JZ_Isp_Awb (Unicorn)
awb_ext_host:
	sh ./awb_ext_host.sh

lifted_delay_slot_check:
	python3 ./lifted_delay_slot_check.py --mutate

# T40 frame-channel pipeline park: vendor-equal stream off/on inside one session (openimp #1207)
t40_pipe_park_1207_host:
	sh ./t40_pipe_park_1207_host.sh

# openimp #1182: T23 0xd050 staged word (flip skip compares against the last written word, not the read-back)
t23_msca_staged_1182_host:
	sh ./t23_msca_staged_1182_host.sh --mutate

# openimp #1235 (T41): ISP pool base/size from the kernel exports ispmem_base / ispmem_size
t41_ispmem_1235_check:
	sh ./check_t41_ispmem_1235.sh --mutate ../driver/t41
# openimp #1237 (T41): IVDC direct mode reqbufs / QBUF count / streamoff / ISR like stock
t41_ivdc_1237_check:
	sh ./check_t41_ivdc_1237.sh --mutate ../driver/t41
# openimp #1262/#1261 (T41, beyond vendor): bounded IVDC reset, 0x5c clear, slake/remove quiesce; #1261 A quiet console
t41_ivdc_reset_1262_check:
	sh ./check_t41_ivdc_reset_1262.sh --mutate ../driver/t41
# openimp #1323 (T41, vendor-equal): HV flip LSC cache = stock tuning word +20, reset by every tuning open
t41_lsc_flip_open_1323_check:
	sh ./check_t41_lsc_flip_open_1323.sh --mutate ../driver/t41
# openimp #1308 (T41/T21/T31, beyond vendor): snapraw timeout disarms the VIC MDMA before the buffer is freed
snapraw_timeout_1308_check:
	sh ./check_snapraw_timeout_1308.sh --mutate ../driver

# ae_speed=4 on SoCs without the T31 latency-compensated law: runs as set 1 (common law) / 0 (Apical), texts say so (openimp #1231)
ae_speed_set4_1231_host:
	$(CC) -O1 -Wall -Wextra -Werror ae_speed_set4_1231_host.c -lm -o /tmp/ae_speed_set4_1231_host.$$$$ && /tmp/ae_speed_set4_1231_host.$$$$; r=$$?; rm -f /tmp/ae_speed_set4_1231_host.$$$$; exit $$r

# OIMP Plus on T41 (openimp #1164 awb_mix, #1133 awb_sat_weight, #1162 dn_vis): switch 0 = vendor frame byte for byte.
# Parts 2-3 need a T41 sensor bin: make t41_awb_plus_host T41_AWB_BIN=/path/sc5336.bin (else SKIP).
t41_awb_plus_host:
	$(CC) -O1 -Wall -Wextra -Werror t41_awb_plus_host.c -o /tmp/t41_awb_plus_host.$$$$ && T41_AWB_BIN="$(T41_AWB_BIN)" /tmp/t41_awb_plus_host.$$$$; r=$$?; rm -f /tmp/t41_awb_plus_host.$$$$; exit $$r

check_t41_oimp_plus:
	sh ./check_t41_oimp_plus.sh

# OIMP Plus P1 (openimp #1164 / #1133 / #1271): T41 AWB replay bench, every switch on identical statistics
# (synthetic scenes from the bin's locus; real /proc/t41_awb_dump captures with T41_AWB_DUMPS="a b"). SKIP without T41_AWB_BIN.
t41_awb_replay_host:
	$(CC) -O2 -Wall -Wextra -Werror t41_awb_replay_host.c -o /tmp/t41_awb_replay_host.$$$$ && T41_AWB_BIN="$(T41_AWB_BIN)" T41_AWB_DUMPS="$(T41_AWB_DUMPS)" /tmp/t41_awb_replay_host.$$$$; r=$$?; rm -f /tmp/t41_awb_replay_host.$$$$; exit $$r

t41_antiflick_1259_check:
	sh ./check_t41_antiflick_1259.sh --mutate ../driver/t41

# openimp #1264 (T41): vic_mdma_enable pointer arithmetic (snapraw oops with a pool)
t41_vicmdma_1264_check:
	sh ./check_t41_vicmdma_1264.sh --mutate ../driver/t41

# openimp #1335: oimp_ae_plus ae_speed on T32 / T33 (default 0 = vendor)
t32_ae_speed_1335_host:
	$(CC) -O1 -Wall -Wextra -Werror t32_ae_speed_1335_host.c -o /tmp/t32_ae_speed_1335_host.$$$$ && /tmp/t32_ae_speed_1335_host.$$$$; r=$$?; rm -f /tmp/t32_ae_speed_1335_host.$$$$; exit $$r

t32_ae_speed_1335_check:
	sh ./check_t32_ae_speed_1335.sh ../driver/t32
	sh ./check_t32_ae_speed_1335.sh ../driver/t32 --mutate
# T32 ae_speed luma predictor (openimp #1351)
t32_ae_speed_1351_check:
	sh ./check_t32_ae_speed_1351.sh ../driver/t32
	sh ./check_t32_ae_speed_1351.sh ../driver/t32 --mutate
# oimp_awb_plus awb_sat_weight on T32 / T33 (openimp #1341)
t32_awb_plus_1341_host:
	$(CC) -O1 -Wall -Wextra -Werror t32_awb_plus_1341_host.c -o /tmp/t32_awb_plus_1341_host.$$$$ && /tmp/t32_awb_plus_1341_host.$$$$; r=$$?; rm -f /tmp/t32_awb_plus_1341_host.$$$$; exit $$r

t32_awb_plus_1341_check:
	sh ./check_t32_awb_plus_1341.sh ../driver
	sh ./check_t32_awb_plus_1341.sh ../driver --mutate
# oimp_gamma_plus on T10 / T20 / T30 (openimp #1337)
gamma_plus_apical_host:
	$(CC) -O1 -Wall -Wextra -Werror gamma_plus_apical_host.c -o /tmp/gamma_plus_apical_host.$$$$ && /tmp/gamma_plus_apical_host.$$$$; r=$$?; rm -f /tmp/gamma_plus_apical_host.$$$$; exit $$r

# T32 gamma EV law wiring + oimp_gamma_plus (openimp #1341)
t32_gamma_plus_1341_host:
	$(CC) -O1 -Wall -Wextra -Werror t32_gamma_plus_1341_host.c -o /tmp/t32_gamma_plus_1341_host.$$$$ && /tmp/t32_gamma_plus_1341_host.$$$$; r=$$?; rm -f /tmp/t32_gamma_plus_1341_host.$$$$; exit $$r

t32_gamma_ev_1341_check:
	sh ./check_t32_gamma_ev_1341.sh ../driver
	sh ./check_t32_gamma_ev_1341.sh ../driver --mutate

check_gamma_plus_apical_1337:
	sh ./check_gamma_plus_apical_1337.sh ..

t30_sbus_1304_check:
	sh ./t30_sbus_1304_check.sh

t40_wdr_minmax_1302_check:
	sh ./t40_wdr_minmax_1302_check.sh
	sh ./t40_wdr_minmax_1302_check.sh --mutate

t40_ioctl_enoioctlcmd_1305_check:
	sh ./t40_ioctl_enoioctlcmd_1305_check.sh
	sh ./t40_ioctl_enoioctlcmd_1305_check.sh --mutate

t23_info_show_1298_check:
	sh ./t23_info_show_1298_check.sh
	sh ./t23_info_show_1298_check.sh --mutate

t23_ccm_1294_check:
	sh ./t23_ccm_1294_check.sh
	sh ./t23_ccm_1294_check.sh --mutate

t41_tmo_fpga_1268_check:
	sh ./t41_tmo_fpga_1268_check.sh
	sh ./t41_tmo_fpga_1268_check.sh --mutate

t41_link_destroy_1363_host:
	sh ./t41_link_destroy_1363_host.sh

t40_fs_slake_1366_host:
	sh ./t40_fs_slake_1366_host.sh

t21_ccm_z_check:
	sh ./t21_ccm_z_check.sh
	sh ./t21_ccm_z_check.sh --mutate

t21_ccm_leaf_check:
	sh ./t21_ccm_leaf_check.sh
	sh ./t21_ccm_leaf_check.sh --mutate

t21_lsc_ct_check:
	sh ./t21_lsc_ct_check.sh
	sh ./t21_lsc_ct_check.sh --mutate

t21_awb_check:
	sh ./t21_awb_check.sh
	sh ./t21_awb_check.sh --mutate

t21_ae_hw_check:
	sh ./t21_ae_hw_check.sh
	sh ./t21_ae_hw_check.sh --mutate

t21_ae_refresh_check:
	sh ./t21_ae_refresh_check.sh
	sh ./t21_ae_refresh_check.sh --mutate

t21_ae_param_check:
	sh ./t21_ae_param_check.sh
	sh ./t21_ae_param_check.sh --mutate

t21_af_param_check:
	sh ./t21_af_param_check.sh
	sh ./t21_af_param_check.sh --mutate

t21_af_regs_check:
	sh ./t21_af_regs_check.sh
	sh ./t21_af_regs_check.sh --mutate

t21_regw_check:
	sh ./t21_regw_check.sh
	sh ./t21_regw_check.sh --mutate

t21_submap_check:
	sh ./t21_submap_check.sh
	sh ./t21_submap_check.sh --mutate

t40_obj_size_1375_check:
	python3 ./t40_obj_size_1375_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

# openimp #1375 part 2: live T40 out-of-object stores on their vendor objects (source guard + Unicorn oracle, SKIP without T40_OEM_KO/T40_RECOVERED_O)
t40_oob_1375b_check:
	python3 ./t40_oob_1375b_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_oob_1375_oracle:
	sh ./t40_oob_1375_oracle.sh

# openimp #1365: T40 tisp_set_fps vendor-equal (source guard + Unicorn oracle, SKIP without T40_OEM_KO/T40_RECOVERED_O)
t40_set_fps_1365_check:
	python3 ./t40_set_fps_1365_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_set_fps_1365_oracle:
	sh ./t40_set_fps_1365_oracle.sh

# openimp #1383: T40 tisp_bcsh_ev_update / tisp_bcsh_ev_set_parameter keep their vendor tail calls (source guard + Unicorn oracle)
t40_bcsh_ev_1383_check:
	python3 ./t40_bcsh_ev_1383_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_bcsh_ev_1383_oracle:
	sh ./t40_bcsh_ev_1383_oracle.sh

# openimp #539: T40 tisp_bcsh_ev_update_TransitParam + StrenCal / RGB2YUV helpers vendor-equal (source guard; Unicorn oracle needs T40_OEM_KO)
t40_bcsh_transit_check:
	python3 ./t40_bcsh_transit_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_bcsh_transit_oracle:
	sh ./t40_bcsh_transit_oracle.sh

# openimp #1388, #539: T40 tx_isp_core_ops_s_ctrl readable + vendor-equal (source guard; Unicorn oracle needs T40_OEM_KO and a no-inline T40_RECOVERED_O)
t40_s_ctrl_check:
	python3 ./t40_s_ctrl_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_s_ctrl_oracle:
	sh ./t40_s_ctrl_oracle.sh

# openimp #539: T40 tisp_ae_params_refresh readable (source guard; Unicorn oracle needs T40_OEM_KO/T40_RECOVERED_O)
t40_ae_refresh_check:
	python3 ./t40_ae_refresh_check.py --mutate ../driver/t40/tx_isp_t40_recovered.c

t40_ae_refresh_oracle:
	sh ./t40_ae_refresh_oracle.sh
