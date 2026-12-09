/* Packed views of the T23 tuning parameter blocks (offsets asserted, bit-exact with the vendor layout). */
/* t23_bcsh_params: block read by tisp_bcsh_param_array_set (offsets asserted) */
struct t23_bcsh_params {
	uint32_t tisp_BCSH_au32CCMMatrix_d2[9];	/* 0x0 */
	uint32_t tisp_BCSH_au32CCMMatrix_d[9];	/* 0x24 */
	uint32_t tisp_BCSH_au32CCMMatrix_t[9];	/* 0x48 */
	uint32_t tisp_BCSH_au32CCMMatrix_a[9];	/* 0x6c */
	uint32_t bcsh_ccm_en;	/* 0x90 */
	uint32_t bcsh_ct_list[4];	/* 0x94 */
	uint32_t tisp_BCSH_au32HDP[3];	/* 0xa4 */
	uint32_t tisp_BCSH_au32HBP[3];	/* 0xb0 */
	uint32_t tisp_BCSH_au32HLSP[3];	/* 0xbc */
	uint32_t tisp_BCSH_au32Sthres[3];	/* 0xc8 */
	uint32_t tisp_BCSH_au32EvList[9];	/* 0xd4 */
	uint32_t tisp_BCSH_au32SminListS[9];	/* 0xf8 */
	uint32_t tisp_BCSH_au32SmaxListS[9];	/* 0x11c */
	uint32_t tisp_BCSH_au32SminListM[9];	/* 0x140 */
	uint32_t tisp_BCSH_au32SmaxListM[9];	/* 0x164 */
	uint32_t tisp_BCSH_au32C[5];	/* 0x188 */
	uint32_t tisp_BCSH_au32Cxl[9];	/* 0x19c */
	uint32_t tisp_BCSH_au32Cxh[9];	/* 0x1c0 */
	uint32_t tisp_BCSH_au32Cyl[9];	/* 0x1e4 */
	uint32_t tisp_BCSH_au32Cyh[9];	/* 0x208 */
	uint32_t tisp_BCSH_u32B;	/* 0x22c */
	uint32_t tisp_BCSH_au32OffsetRGB[3];	/* 0x230 */
	uint32_t tisp_BCSH_au32OffsetYUVy[2];	/* 0x23c */
	uint32_t tisp_BCSH_au32clip0[4];	/* 0x244 */
	uint32_t tisp_BCSH_au32clip1[4];	/* 0x254 */
	uint32_t tisp_BCSH_au32CCMMatrix_d_wdr[9];	/* 0x264 */
	uint32_t tisp_BCSH_au32CCMMatrix_t_wdr[9];	/* 0x288 */
	uint32_t tisp_BCSH_au32CCMMatrix_a_wdr[9];	/* 0x2ac */
	uint32_t tisp_BCSH_au32HDP_wdr[3];	/* 0x2d0 */
	uint32_t tisp_BCSH_au32HBP_wdr[3];	/* 0x2dc */
	uint32_t tisp_BCSH_au32HLSP_wdr[3];	/* 0x2e8 */
	uint32_t tisp_BCSH_au32Sthres_wdr[3];	/* 0x2f4 */
	uint32_t tisp_BCSH_au32EvList_wdr[9];	/* 0x300 */
	uint32_t tisp_BCSH_au32SminListS_wdr[9];	/* 0x324 */
	uint32_t tisp_BCSH_au32SmaxListS_wdr[9];	/* 0x348 */
	uint32_t tisp_BCSH_au32SminListM_wdr[9];	/* 0x36c */
	uint32_t tisp_BCSH_au32SmaxListM_wdr[9];	/* 0x390 */
	uint32_t tisp_BCSH_au32OffsetRGB_wdr[3];	/* 0x3b4 */
	uint32_t MMatrix[9];	/* 0x3c0 */
	uint32_t MinvMatrix[9];	/* 0x3e4 */
	uint32_t tisp_BCSH_au32clip2[4];	/* 0x408 */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_d2) == 0x0, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_d) == 0x24, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_t) == 0x48, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_a) == 0x6c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, bcsh_ccm_en) == 0x90, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, bcsh_ct_list) == 0x94, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HDP) == 0xa4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HBP) == 0xb0, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HLSP) == 0xbc, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Sthres) == 0xc8, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32EvList) == 0xd4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SminListS) == 0xf8, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SmaxListS) == 0x11c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SminListM) == 0x140, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SmaxListM) == 0x164, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32C) == 0x188, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Cxl) == 0x19c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Cxh) == 0x1c0, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Cyl) == 0x1e4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Cyh) == 0x208, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_u32B) == 0x22c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32OffsetRGB) == 0x230, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32OffsetYUVy) == 0x23c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32clip0) == 0x244, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32clip1) == 0x254, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_d_wdr) == 0x264, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_t_wdr) == 0x288, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32CCMMatrix_a_wdr) == 0x2ac, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HDP_wdr) == 0x2d0, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HBP_wdr) == 0x2dc, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32HLSP_wdr) == 0x2e8, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32Sthres_wdr) == 0x2f4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32EvList_wdr) == 0x300, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SminListS_wdr) == 0x324, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SmaxListS_wdr) == 0x348, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SminListM_wdr) == 0x36c, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32SmaxListM_wdr) == 0x390, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32OffsetRGB_wdr) == 0x3b4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, MMatrix) == 0x3c0, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, MinvMatrix) == 0x3e4, "t23_bcsh_params");
_Static_assert(offsetof(struct t23_bcsh_params, tisp_BCSH_au32clip2) == 0x408, "t23_bcsh_params");

/* t23_dpc_params: block read by tisp_dpc_param_array_set (offsets asserted) */
struct t23_dpc_params {
	uint32_t ctr_md_np_array[16];	/* 0x0 */
	uint32_t ctr_std_np_array[16];	/* 0x40 */
	uint32_t dpc_s_con_par_array[5];	/* 0x80 */
	uint32_t dpc_d_m1_fthres_array[9];	/* 0x94 */
	uint32_t dpc_d_m1_dthres_array[9];	/* 0xb8 */
	uint32_t dpc_d_m1_con_par_array[3];	/* 0xdc */
	uint32_t dpc_d_m2_level_array[9];	/* 0xe8 */
	uint32_t dpc_d_m2_hthres_array[9];	/* 0x10c */
	uint32_t dpc_d_m2_lthres_array[9];	/* 0x130 */
	uint32_t dpc_d_m2_p0_d1_thres_array[9];	/* 0x154 */
	uint32_t dpc_d_m2_p1_d1_thres_array[9];	/* 0x178 */
	uint32_t dpc_d_m2_p2_d1_thres_array[9];	/* 0x19c */
	uint32_t dpc_d_m2_p3_d1_thres_array[9];	/* 0x1c0 */
	uint32_t dpc_d_m2_p0_d2_thres_array[9];	/* 0x1e4 */
	uint32_t dpc_d_m2_p1_d2_thres_array[9];	/* 0x208 */
	uint32_t dpc_d_m2_p2_d2_thres_array[9];	/* 0x22c */
	uint32_t dpc_d_m2_p3_d2_thres_array[9];	/* 0x250 */
	uint32_t dpc_d_m2_con_par_array[5];	/* 0x274 */
	uint32_t dpc_d_m3_fthres_array[9];	/* 0x288 */
	uint32_t dpc_d_m3_dthres_array[9];	/* 0x2ac */
	uint32_t dpc_d_m3_con_par_array[4];	/* 0x2d0 */
	uint32_t dpc_d_cor_par_array[11];	/* 0x2e0 */
	uint32_t ctr_stren_array[9];	/* 0x30c */
	uint32_t ctr_md_thres_array[9];	/* 0x330 */
	uint32_t ctr_el_thres_array[9];	/* 0x354 */
	uint32_t ctr_eh_thres_array[9];	/* 0x378 */
	uint32_t dpc_d_m1_fthres_wdr_array[9];	/* 0x39c */
	uint32_t dpc_d_m1_dthres_wdr_array[9];	/* 0x3c0 */
	uint32_t dpc_d_m3_fthres_wdr_array[9];	/* 0x3e4 */
	uint32_t dpc_d_m3_dthres_wdr_array[9];	/* 0x408 */
	uint32_t ctr_con_par_array[7];	/* 0x42c */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_dpc_params, ctr_md_np_array) == 0x0, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_std_np_array) == 0x40, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_s_con_par_array) == 0x80, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m1_fthres_array) == 0x94, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m1_dthres_array) == 0xb8, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m1_con_par_array) == 0xdc, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_level_array) == 0xe8, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_hthres_array) == 0x10c, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_lthres_array) == 0x130, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p0_d1_thres_array) == 0x154, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p1_d1_thres_array) == 0x178, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p2_d1_thres_array) == 0x19c, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p3_d1_thres_array) == 0x1c0, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p0_d2_thres_array) == 0x1e4, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p1_d2_thres_array) == 0x208, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p2_d2_thres_array) == 0x22c, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_p3_d2_thres_array) == 0x250, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m2_con_par_array) == 0x274, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m3_fthres_array) == 0x288, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m3_dthres_array) == 0x2ac, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m3_con_par_array) == 0x2d0, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_cor_par_array) == 0x2e0, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_stren_array) == 0x30c, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_md_thres_array) == 0x330, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_el_thres_array) == 0x354, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_eh_thres_array) == 0x378, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m1_fthres_wdr_array) == 0x39c, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m1_dthres_wdr_array) == 0x3c0, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m3_fthres_wdr_array) == 0x3e4, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, dpc_d_m3_dthres_wdr_array) == 0x408, "t23_dpc_params");
_Static_assert(offsetof(struct t23_dpc_params, ctr_con_par_array) == 0x42c, "t23_dpc_params");

/* t23_awb_params: block read by tisp_awb_param_array_set (offsets asserted) */
struct t23_awb_params {
	uint32_t _awb_parameter[45];	/* 0x0 */
	uint32_t _pixel_cnt_th;	/* 0xb4 */
	uint32_t _awb_lowlight_rg_th[2];	/* 0xb8 */
	uint32_t _AwbPointPos[2];	/* 0xc0 */
	uint32_t _awb_cof[2];	/* 0xc8 */
	uint32_t _awb_mf_para[6];	/* 0xd0 */
	uint32_t _awb_mode[3];	/* 0xe8 */
	uint32_t _awb_ct;	/* 0xf4 */
	uint32_t _awb_ct_last;	/* 0xf8 */
	uint32_t _wb_static[2];	/* 0xfc */
	uint32_t _light_src[20];	/* 0x104 */
	uint32_t _light_src_num;	/* 0x154 */
	uint32_t _rg_pos[15];	/* 0x158 */
	uint32_t _bg_pos[15];	/* 0x194 */
	uint32_t _awb_ct_th_ot_luxhigh[4];	/* 0x1d0 */
	uint32_t _awb_ct_th_ot_luxlow[4];	/* 0x1e0 */
	uint32_t _awb_ct_th_in[4];	/* 0x1f0 */
	uint32_t _awb_ct_para_ot[2];	/* 0x200 */
	uint32_t _awb_ct_para_in[2];	/* 0x208 */
	uint32_t _awb_dis_tw[3];	/* 0x210 */
	uint32_t _rgbg_weight[225];	/* 0x21c */
	uint32_t _color_temp_mesh[225];	/* 0x5a0 */
	uint32_t _awb_wght[225];	/* 0x924 */
	uint32_t _rgbg_weight_ot[225];	/* 0xca8 */
	uint32_t _ls_w_lut[514];	/* 0x102c */
	uint32_t awb_cluster_api_status[2];	/* 0x1834 */
	uint32_t awb_cluster_api_para[10];	/* 0x183c */
	uint32_t awb_trend_api_status_blk[2];	/* 0x1864 */
	uint32_t awb_trend_api_para[7];	/* 0x186c */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_awb_params, _awb_parameter) == 0x0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _pixel_cnt_th) == 0xb4, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_lowlight_rg_th) == 0xb8, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _AwbPointPos) == 0xc0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_cof) == 0xc8, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_mf_para) == 0xd0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_mode) == 0xe8, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct) == 0xf4, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_last) == 0xf8, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _wb_static) == 0xfc, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _light_src) == 0x104, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _light_src_num) == 0x154, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _rg_pos) == 0x158, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _bg_pos) == 0x194, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_th_ot_luxhigh) == 0x1d0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_th_ot_luxlow) == 0x1e0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_th_in) == 0x1f0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_para_ot) == 0x200, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_ct_para_in) == 0x208, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_dis_tw) == 0x210, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _rgbg_weight) == 0x21c, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _color_temp_mesh) == 0x5a0, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _awb_wght) == 0x924, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _rgbg_weight_ot) == 0xca8, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, _ls_w_lut) == 0x102c, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, awb_cluster_api_status) == 0x1834, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, awb_cluster_api_para) == 0x183c, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, awb_trend_api_status_blk) == 0x1864, "t23_awb_params");
_Static_assert(offsetof(struct t23_awb_params, awb_trend_api_para) == 0x186c, "t23_awb_params");

/* t23_awb_tuning: block read by tiziano_awb_params_refresh (offsets asserted) */
struct t23_awb_tuning {
	uint32_t _awb_parameter[45];	/* 0x0 */
	uint32_t _pixel_cnt_th;	/* 0xb4 */
	uint32_t _awb_lowlight_rg_th[2];	/* 0xb8 */
	uint32_t _AwbPointPos[2];	/* 0xc0 */
	uint32_t _awb_cof[2];	/* 0xc8 */
	uint32_t _awb_mf_para[6];	/* 0xd0 */
	uint32_t _awb_mode[3];	/* 0xe8 */
	uint32_t _awb_ct;	/* 0xf4 */
	uint32_t _awb_ct_last;	/* 0xf8 */
	uint32_t _wb_static[2];	/* 0xfc */
	uint32_t _light_src[20];	/* 0x104 */
	uint32_t _light_src_num;	/* 0x154 */
	uint32_t _rg_pos[15];	/* 0x158 */
	uint32_t _bg_pos[15];	/* 0x194 */
	uint32_t _awb_ct_th_ot_luxhigh[4];	/* 0x1d0 */
	uint32_t _awb_ct_th_ot_luxlow[4];	/* 0x1e0 */
	uint32_t _awb_ct_th_in[4];	/* 0x1f0 */
	uint32_t _awb_ct_para_ot[2];	/* 0x200 */
	uint32_t _awb_ct_para_in[2];	/* 0x208 */
	uint32_t _awb_dis_tw[3];	/* 0x210 */
	uint32_t _rgbg_weight[225];	/* 0x21c */
	uint32_t _color_temp_mesh[225];	/* 0x5a0 */
	uint32_t _awb_wght[225];	/* 0x924 */
	uint32_t _rgbg_weight_ot[225];	/* 0xca8 */
	uint32_t _ls_w_lut[514];	/* 0x102c */
	uint8_t pad_1834[8];
	uint32_t awb_cluster_api_para[10];	/* 0x183c */
	uint8_t pad_1864[8];
	uint32_t awb_trend_api_para[7];	/* 0x186c */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_awb_tuning, _awb_parameter) == 0x0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _pixel_cnt_th) == 0xb4, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_lowlight_rg_th) == 0xb8, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _AwbPointPos) == 0xc0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_cof) == 0xc8, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_mf_para) == 0xd0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_mode) == 0xe8, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct) == 0xf4, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_last) == 0xf8, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _wb_static) == 0xfc, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _light_src) == 0x104, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _light_src_num) == 0x154, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _rg_pos) == 0x158, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _bg_pos) == 0x194, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_th_ot_luxhigh) == 0x1d0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_th_ot_luxlow) == 0x1e0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_th_in) == 0x1f0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_para_ot) == 0x200, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_ct_para_in) == 0x208, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_dis_tw) == 0x210, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _rgbg_weight) == 0x21c, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _color_temp_mesh) == 0x5a0, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _awb_wght) == 0x924, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _rgbg_weight_ot) == 0xca8, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, _ls_w_lut) == 0x102c, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, awb_cluster_api_para) == 0x183c, "t23_awb_tuning");
_Static_assert(offsetof(struct t23_awb_tuning, awb_trend_api_para) == 0x186c, "t23_awb_tuning");

/* t23_dpc_tuning: block read by tiziano_dpc_params_refresh (offsets asserted) */
struct t23_dpc_tuning {
	uint32_t ctr_md_np_array[16];	/* 0x0 */
	uint32_t ctr_std_np_array[16];	/* 0x40 */
	uint32_t dpc_s_con_par_array[5];	/* 0x80 */
	uint32_t dpc_d_m1_fthres_array[9];	/* 0x94 */
	uint32_t dpc_d_m1_dthres_array[9];	/* 0xb8 */
	uint32_t dpc_d_m1_con_par_array[3];	/* 0xdc */
	uint32_t dpc_d_m2_level_array[9];	/* 0xe8 */
	uint32_t dpc_d_m2_hthres_array[9];	/* 0x10c */
	uint32_t dpc_d_m2_lthres_array[9];	/* 0x130 */
	uint32_t dpc_d_m2_p0_d1_thres_array[9];	/* 0x154 */
	uint32_t dpc_d_m2_p1_d1_thres_array[9];	/* 0x178 */
	uint32_t dpc_d_m2_p2_d1_thres_array[9];	/* 0x19c */
	uint32_t dpc_d_m2_p3_d1_thres_array[9];	/* 0x1c0 */
	uint32_t dpc_d_m2_p0_d2_thres_array[9];	/* 0x1e4 */
	uint32_t dpc_d_m2_p1_d2_thres_array[9];	/* 0x208 */
	uint32_t dpc_d_m2_p2_d2_thres_array[9];	/* 0x22c */
	uint32_t dpc_d_m2_p3_d2_thres_array[9];	/* 0x250 */
	uint32_t dpc_d_m2_con_par_array[5];	/* 0x274 */
	uint32_t dpc_d_m3_fthres_array[9];	/* 0x288 */
	uint32_t dpc_d_m3_dthres_array[9];	/* 0x2ac */
	uint32_t dpc_d_m3_con_par_array[4];	/* 0x2d0 */
	uint32_t dpc_d_cor_par_array[11];	/* 0x2e0 */
	uint32_t ctr_stren_array[9];	/* 0x30c */
	uint32_t ctr_md_thres_array[9];	/* 0x330 */
	uint32_t ctr_el_thres_array[9];	/* 0x354 */
	uint32_t ctr_eh_thres_array[9];	/* 0x378 */
	uint32_t dpc_d_m1_fthres_wdr_array[9];	/* 0x39c */
	uint32_t dpc_d_m1_dthres_wdr_array[9];	/* 0x3c0 */
	uint32_t dpc_d_m3_fthres_wdr_array[9];	/* 0x3e4 */
	uint32_t dpc_d_m3_dthres_wdr_array[9];	/* 0x408 */
	uint32_t ctr_con_par_array[7];	/* 0x42c */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_md_np_array) == 0x0, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_std_np_array) == 0x40, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_s_con_par_array) == 0x80, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m1_fthres_array) == 0x94, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m1_dthres_array) == 0xb8, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m1_con_par_array) == 0xdc, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_level_array) == 0xe8, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_hthres_array) == 0x10c, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_lthres_array) == 0x130, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p0_d1_thres_array) == 0x154, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p1_d1_thres_array) == 0x178, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p2_d1_thres_array) == 0x19c, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p3_d1_thres_array) == 0x1c0, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p0_d2_thres_array) == 0x1e4, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p1_d2_thres_array) == 0x208, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p2_d2_thres_array) == 0x22c, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_p3_d2_thres_array) == 0x250, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m2_con_par_array) == 0x274, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m3_fthres_array) == 0x288, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m3_dthres_array) == 0x2ac, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m3_con_par_array) == 0x2d0, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_cor_par_array) == 0x2e0, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_stren_array) == 0x30c, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_md_thres_array) == 0x330, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_el_thres_array) == 0x354, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_eh_thres_array) == 0x378, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m1_fthres_wdr_array) == 0x39c, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m1_dthres_wdr_array) == 0x3c0, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m3_fthres_wdr_array) == 0x3e4, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, dpc_d_m3_dthres_wdr_array) == 0x408, "t23_dpc_tuning");
_Static_assert(offsetof(struct t23_dpc_tuning, ctr_con_par_array) == 0x42c, "t23_dpc_tuning");

/* t23_ccm_tuning: block read by tiziano_ccm_params_refresh (offsets asserted) */
struct t23_ccm_tuning {
	uint32_t tiziano_ccm_dp_cfg[5];	/* 0x0 */
	uint32_t tiziano_ccm_a_linear[9];	/* 0x14 */
	uint32_t tiziano_ccm_t_linear[9];	/* 0x38 */
	uint32_t tiziano_ccm_d_linear[9];	/* 0x5c */
	uint32_t tiziano_ccm_d2_linear[9];	/* 0x80 */
	uint32_t cm_ev_list[9];	/* 0xa4 */
	uint32_t cm_sat_list[9];	/* 0xc8 */
	uint32_t tiziano_ccm_a_wdr[9];	/* 0xec */
	uint32_t tiziano_ccm_t_wdr[9];	/* 0x110 */
	uint32_t tiziano_ccm_d_wdr[9];	/* 0x134 */
	uint32_t cm_ev_list_wdr[9];	/* 0x158 */
	uint32_t cm_sat_list_wdr[9];	/* 0x17c */
	uint32_t ccm_ct_list[4];	/* 0x1a0 */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_dp_cfg) == 0x0, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_a_linear) == 0x14, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_t_linear) == 0x38, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_d_linear) == 0x5c, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_d2_linear) == 0x80, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, cm_ev_list) == 0xa4, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, cm_sat_list) == 0xc8, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_a_wdr) == 0xec, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_t_wdr) == 0x110, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, tiziano_ccm_d_wdr) == 0x134, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, cm_ev_list_wdr) == 0x158, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, cm_sat_list_wdr) == 0x17c, "t23_ccm_tuning");
_Static_assert(offsetof(struct t23_ccm_tuning, ccm_ct_list) == 0x1a0, "t23_ccm_tuning");

