/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Data that only functions without a caller use (openimp #2505).  With section anchors all objects of the unit share one
 * .data and one .bss, so the linker kept them although it drops the functions.  In a section of its own each one goes
 * with its last user; a build that uses it again keeps it.  tests/check_t23_ram_2505.sh lists new candidates.
 */
#define T23_DEAD_BSS(n) __attribute__((section(".bss.dead_" #n)))
#define T23_DEAD_DATA(n) __attribute__((section(".data.dead_" #n)))
#define T23_DEAD_RODATA(n) __attribute__((section(".rodata.dead_" #n)))
static unsigned char awb_array_b[900] T23_DEAD_BSS(awb_array_b);
static unsigned char awb_array_g[900] T23_DEAD_BSS(awb_array_g);
static unsigned char awb_array_ir[900] T23_DEAD_BSS(awb_array_ir);
static unsigned char awb_array_p[900] T23_DEAD_BSS(awb_array_p);
static unsigned char awb_array_r[900] T23_DEAD_BSS(awb_array_r);
static unsigned char _awb_parameter[192] T23_DEAD_DATA(_awb_parameter);
static unsigned char _bg_pos[60] T23_DEAD_DATA(_bg_pos);
static unsigned char _color_temp_mesh[900] T23_DEAD_DATA(_color_temp_mesh);
static unsigned char _ls_w_lut[2056] T23_DEAD_DATA(_ls_w_lut);
static unsigned char _rg_pos[60] T23_DEAD_DATA(_rg_pos);
static unsigned char _rgbg_weight[900] T23_DEAD_DATA(_rgbg_weight);
static unsigned char _rgbg_weight_ot[900] T23_DEAD_DATA(_rgbg_weight_ot);
static unsigned char zone_pix_cnt[900] T23_DEAD_BSS(zone_pix_cnt);
static unsigned char zone_rgbg[1800] T23_DEAD_BSS(zone_rgbg);
static unsigned char zone_rgbg_last[1800] T23_DEAD_BSS(zone_rgbg_last);
static unsigned char IspAwbCtDetectParam[64] T23_DEAD_BSS(IspAwbCtDetectParam);
static unsigned char IspAwbFpgaParam[44] T23_DEAD_BSS(IspAwbFpgaParam);
static unsigned char _ccm_a_parameter[36] T23_DEAD_BSS(_ccm_a_parameter);
static unsigned char cm_sat_list_wdr[36] T23_DEAD_BSS(cm_sat_list_wdr);
static unsigned char _ccm_t_parameter[36] T23_DEAD_BSS(_ccm_t_parameter);
static unsigned char _ccm_d_parameter[36] T23_DEAD_BSS(_ccm_d_parameter);
static unsigned char _ccm_d2_parameter[36] T23_DEAD_BSS(_ccm_d2_parameter);
static unsigned char ccm_parameter_itp[36] T23_DEAD_BSS(ccm_parameter_itp);
static unsigned char cm_ev_list_wdr[36] T23_DEAD_BSS(cm_ev_list_wdr);
static unsigned char tiziano_ccm_a_wdr[36] T23_DEAD_BSS(tiziano_ccm_a_wdr);
static unsigned char tiziano_ccm_d_wdr[36] T23_DEAD_BSS(tiziano_ccm_d_wdr);
static unsigned char tiziano_ccm_t_wdr[36] T23_DEAD_BSS(tiziano_ccm_t_wdr);
static unsigned char adr_block_hist[960] T23_DEAD_BSS(adr_block_hist);
static unsigned char adr_block_y[192] T23_DEAD_BSS(adr_block_y);
static unsigned char adr_hist[2048] T23_DEAD_BSS(adr_hist);
static unsigned char defog_block_hist_info[2160] T23_DEAD_BSS(defog_block_hist_info);
static unsigned char defog_sum_block_b[720] T23_DEAD_BSS(defog_sum_block_b);
static unsigned char defog_sum_block_g[720] T23_DEAD_BSS(defog_sum_block_g);
static unsigned char defog_sum_block_r[720] T23_DEAD_BSS(defog_sum_block_r);
static unsigned char defog_block_sizem[44] T23_DEAD_DATA(defog_block_sizem);
static unsigned char defog_block_sizen[76] T23_DEAD_DATA(defog_block_sizen);
static unsigned char IspAeTuneParam[92] T23_DEAD_BSS(IspAeTuneParam);
static unsigned char IspAeExp[64] T23_DEAD_BSS(IspAeExp);
static unsigned char ae_extra_at_list_wdr[40] T23_DEAD_DATA(ae_extra_at_list_wdr);
static unsigned char IspAe0WmeanParam[72] T23_DEAD_BSS(IspAe0WmeanParam);
static unsigned char _ae_parameter[168] T23_DEAD_DATA(_ae_parameter);
static unsigned char data_98300[1024] T23_DEAD_BSS(data_98300);
static unsigned char data_986c0[32] T23_DEAD_BSS(data_986c0);
static unsigned char data_98848[256] T23_DEAD_BSS(data_98848);
static unsigned char data_986dc[32] T23_DEAD_BSS(data_986dc);
static unsigned char data_98734[32] T23_DEAD_BSS(data_98734);
static unsigned char data_98744[64] T23_DEAD_BSS(data_98744);
static unsigned char data_98764[64] T23_DEAD_BSS(data_98764);
static unsigned char data_9878c[32] T23_DEAD_BSS(data_9878c);
static unsigned char data_9879c[64] T23_DEAD_BSS(data_9879c);
static unsigned char data_987bc[32] T23_DEAD_BSS(data_987bc);
static unsigned char data_987d0[32] T23_DEAD_BSS(data_987d0);
static unsigned char data_98800[32] T23_DEAD_BSS(data_98800);
static unsigned char data_98814[64] T23_DEAD_BSS(data_98814);
static unsigned char data_987e0[64] T23_DEAD_BSS(data_987e0);
static unsigned char data_9870c[64] T23_DEAD_BSS(data_9870c);
static unsigned char data_986ec[64] T23_DEAD_BSS(data_986ec);
static unsigned char data_98684[64] T23_DEAD_BSS(data_98684);
static unsigned char tisp_wb_zone_attr[676] T23_DEAD_BSS(tisp_wb_zone_attr);
static unsigned char lsc_a_lut[8188] T23_DEAD_BSS(lsc_a_lut);
static uint32_t t23_awb_rg_hist[15] T23_DEAD_DATA(t23_awb_rg_hist);
static uint32_t t23_awb_bg_hist[15] T23_DEAD_DATA(t23_awb_bg_hist);
static uint32_t t23_awb_ct_hist[15] T23_DEAD_DATA(t23_awb_ct_hist);
