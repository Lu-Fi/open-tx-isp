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

/* t23_mdns_tuning: block read by tiziano_mdns_params_refresh (offsets asserted) */
struct t23_mdns_tuning {
	uint32_t mdns_y_filter_en_array;	/* 0x0 */
	uint32_t mdns_y_sf_cur_en_array;	/* 0x4 */
	uint32_t mdns_y_sf_ref_en_array;	/* 0x8 */
	uint32_t mdns_y_debug_array;	/* 0xc */
	uint32_t mdns_uv_filter_en_array;	/* 0x10 */
	uint32_t mdns_uv_sf_cur_en_array;	/* 0x14 */
	uint32_t mdns_uv_sf_ref_en_array;	/* 0x18 */
	uint32_t mdns_uv_debug_array;	/* 0x1c */
	uint32_t mdns_ass_enable_array;	/* 0x20 */
	uint32_t mdns_sta_inter_en_array;	/* 0x24 */
	uint32_t mdns_sta_group_num_array;	/* 0x28 */
	uint32_t mdns_sta_max_num_array;	/* 0x2c */
	uint32_t mdns_bgm_enable_array;	/* 0x30 */
	uint32_t mdns_bgm_inter_en_array;	/* 0x34 */
	uint32_t mdns_psn_enable_array;	/* 0x38 */
	uint32_t mdns_psn_max_num_array;	/* 0x3c */
	uint32_t mdns_ref_wei_byps_array;	/* 0x40 */
	uint32_t mdns_out_adj_mode_y_array;	/* 0x44 */
	uint32_t mdns_out_adj_mode_c_array;	/* 0x48 */
	uint32_t mdns_y_sad_win_opt_array[9];	/* 0x4c */
	uint32_t mdns_y_sad_ave_thres_array[9];	/* 0x70 */
	uint32_t mdns_y_sad_ave_slope_array[9];	/* 0x94 */
	uint32_t mdns_y_sad_dtb_thres_array[9];	/* 0xb8 */
	uint32_t mdns_y_sad_ass_thres_array[9];	/* 0xdc */
	uint32_t mdns_y_sta_blk_size_array[9];	/* 0x100 */
	uint32_t mdns_y_sta_win_opt_array[9];	/* 0x124 */
	uint32_t mdns_y_sta_ave_thres_array[9];	/* 0x148 */
	uint32_t mdns_y_sta_dtb_thres_array[9];	/* 0x16c */
	uint32_t mdns_y_sta_ass_thres_array[9];	/* 0x190 */
	uint32_t mdns_y_sta_motion_thres_array[9];	/* 0x1b4 */
	uint32_t mdns_y_ref_wei_sta_array[16];	/* 0x1d8 */
	uint32_t mdns_y_ref_wei_psn_array[16];	/* 0x218 */
	uint32_t mdns_y_ref_wei_mv_array[9];	/* 0x258 */
	uint32_t mdns_y_ref_wei_fake_array[9];	/* 0x27c */
	uint32_t mdns_y_ref_wei_sta_fs_opt_array[9];	/* 0x2a0 */
	uint32_t mdns_y_ref_wei_psn_fs_opt_array[9];	/* 0x2c4 */
	uint32_t mdns_y_ref_wei_f_max_array[9];	/* 0x2e8 */
	uint32_t mdns_y_ref_wei_f_min_array[9];	/* 0x30c */
	uint32_t mdns_y_ref_wei_b_max_array[9];	/* 0x330 */
	uint32_t mdns_y_ref_wei_b_min_array[9];	/* 0x354 */
	uint32_t mdns_y_ref_wei_r_max_array[9];	/* 0x378 */
	uint32_t mdns_y_ref_wei_r_min_array[9];	/* 0x39c */
	uint32_t mdns_y_ref_wei_increase_array[9];	/* 0x3c0 */
	uint32_t mdns_y_corner_length_t_array[9];	/* 0x3e4 */
	uint32_t mdns_y_corner_length_b_array[9];	/* 0x408 */
	uint32_t mdns_y_corner_length_l_array[9];	/* 0x42c */
	uint32_t mdns_y_corner_length_r_array[9];	/* 0x450 */
	uint32_t mdns_y_edge_win_opt_array[9];	/* 0x474 */
	uint32_t mdns_y_edge_div_opt_array[9];	/* 0x498 */
	uint32_t mdns_y_edge_type_opt_array[9];	/* 0x4bc */
	uint32_t mdns_y_luma_win_opt_array[9];	/* 0x4e0 */
	uint32_t mdns_y_dtb_div_opt_array[9];	/* 0x504 */
	uint32_t mdns_y_dtb_squ_en_array[9];	/* 0x528 */
	uint32_t mdns_y_dtb_squ_div_opt_array[9];	/* 0x54c */
	uint32_t mdns_y_ass_win_opt_array[9];	/* 0x570 */
	uint32_t mdns_y_ass_div_opt_array[9];	/* 0x594 */
	uint32_t mdns_y_hist_sad_en_array[9];	/* 0x5b8 */
	uint32_t mdns_y_hist_sta_en_array[9];	/* 0x5dc */
	uint32_t mdns_y_hist_num_thres_array[9];	/* 0x600 */
	uint32_t mdns_y_hist_cmp_thres0_array[9];	/* 0x624 */
	uint32_t mdns_y_hist_cmp_thres1_array[9];	/* 0x648 */
	uint32_t mdns_y_hist_cmp_thres2_array[9];	/* 0x66c */
	uint32_t mdns_y_hist_cmp_thres3_array[9];	/* 0x690 */
	uint32_t mdns_y_hist_thres0_array[9];	/* 0x6b4 */
	uint32_t mdns_y_hist_thres1_array[9];	/* 0x6d8 */
	uint32_t mdns_y_hist_thres2_array[9];	/* 0x6fc */
	uint32_t mdns_y_hist_thres3_array[9];	/* 0x720 */
	uint32_t mdns_y_edge_thr_adj_seg_array[9];	/* 0x744 */
	uint32_t mdns_y_luma_thr_adj_seg_array[9];	/* 0x768 */
	uint32_t mdns_y_dtb_thr_adj_seg_array[9];	/* 0x78c */
	uint32_t mdns_y_ass_thr_adj_seg_array[9];	/* 0x7b0 */
	uint32_t mdns_y_corner_thr_adj_value_array[9];	/* 0x7d4 */
	uint32_t mdns_y_edge_thr_adj_value0_array[9];	/* 0x7f8 */
	uint32_t mdns_y_edge_thr_adj_value1_array[9];	/* 0x81c */
	uint32_t mdns_y_edge_thr_adj_value2_array[9];	/* 0x840 */
	uint32_t mdns_y_edge_thr_adj_value3_array[9];	/* 0x864 */
	uint32_t mdns_y_edge_thr_adj_value4_array[9];	/* 0x888 */
	uint32_t mdns_y_edge_thr_adj_value5_array[9];	/* 0x8ac */
	uint32_t mdns_y_luma_thr_adj_value0_array[9];	/* 0x8d0 */
	uint32_t mdns_y_luma_thr_adj_value1_array[9];	/* 0x8f4 */
	uint32_t mdns_y_luma_thr_adj_value2_array[9];	/* 0x918 */
	uint32_t mdns_y_luma_thr_adj_value3_array[9];	/* 0x93c */
	uint32_t mdns_y_luma_thr_adj_value4_array[9];	/* 0x960 */
	uint32_t mdns_y_luma_thr_adj_value5_array[9];	/* 0x984 */
	uint32_t mdns_y_dtb_thr_adj_value0_array[9];	/* 0x9a8 */
	uint32_t mdns_y_dtb_thr_adj_value1_array[9];	/* 0x9cc */
	uint32_t mdns_y_dtb_thr_adj_value2_array[9];	/* 0x9f0 */
	uint32_t mdns_y_dtb_thr_adj_value3_array[9];	/* 0xa14 */
	uint32_t mdns_y_dtb_thr_adj_value4_array[9];	/* 0xa38 */
	uint32_t mdns_y_dtb_thr_adj_value5_array[9];	/* 0xa5c */
	uint32_t mdns_y_ass_thr_adj_value0_array[9];	/* 0xa80 */
	uint32_t mdns_y_ass_thr_adj_value1_array[9];	/* 0xaa4 */
	uint32_t mdns_y_ass_thr_adj_value2_array[9];	/* 0xac8 */
	uint32_t mdns_y_ass_thr_adj_value3_array[9];	/* 0xaec */
	uint32_t mdns_y_ass_thr_adj_value4_array[9];	/* 0xb10 */
	uint32_t mdns_y_ass_thr_adj_value5_array[9];	/* 0xb34 */
	uint32_t mdns_y_edge_wei_adj_seg_array[9];	/* 0xb58 */
	uint32_t mdns_y_luma_wei_adj_seg_array[9];	/* 0xb7c */
	uint32_t mdns_y_dtb_wei_adj_seg_array[9];	/* 0xba0 */
	uint32_t mdns_y_ass_wei_adj_seg_array[9];	/* 0xbc4 */
	uint32_t mdns_y_sad_wei_adj_seg_array[9];	/* 0xbe8 */
	uint32_t mdns_y_corner_wei_adj_value_array[9];	/* 0xc0c */
	uint32_t mdns_y_edge_wei_adj_value0_array[9];	/* 0xc30 */
	uint32_t mdns_y_edge_wei_adj_value1_array[9];	/* 0xc54 */
	uint32_t mdns_y_edge_wei_adj_value2_array[9];	/* 0xc78 */
	uint32_t mdns_y_edge_wei_adj_value3_array[9];	/* 0xc9c */
	uint32_t mdns_y_edge_wei_adj_value4_array[9];	/* 0xcc0 */
	uint32_t mdns_y_edge_wei_adj_value5_array[9];	/* 0xce4 */
	uint32_t mdns_y_luma_wei_adj_value0_array[9];	/* 0xd08 */
	uint32_t mdns_y_luma_wei_adj_value1_array[9];	/* 0xd2c */
	uint32_t mdns_y_luma_wei_adj_value2_array[9];	/* 0xd50 */
	uint32_t mdns_y_luma_wei_adj_value3_array[9];	/* 0xd74 */
	uint32_t mdns_y_luma_wei_adj_value4_array[9];	/* 0xd98 */
	uint32_t mdns_y_luma_wei_adj_value5_array[9];	/* 0xdbc */
	uint32_t mdns_y_dtb_wei_adj_value0_array[9];	/* 0xde0 */
	uint32_t mdns_y_dtb_wei_adj_value1_array[9];	/* 0xe04 */
	uint32_t mdns_y_dtb_wei_adj_value2_array[9];	/* 0xe28 */
	uint32_t mdns_y_dtb_wei_adj_value3_array[9];	/* 0xe4c */
	uint32_t mdns_y_dtb_wei_adj_value4_array[9];	/* 0xe70 */
	uint32_t mdns_y_dtb_wei_adj_value5_array[9];	/* 0xe94 */
	uint32_t mdns_y_ass_wei_adj_value0_array[9];	/* 0xeb8 */
	uint32_t mdns_y_ass_wei_adj_value1_array[9];	/* 0xedc */
	uint32_t mdns_y_ass_wei_adj_value2_array[9];	/* 0xf00 */
	uint32_t mdns_y_ass_wei_adj_value3_array[9];	/* 0xf24 */
	uint32_t mdns_y_ass_wei_adj_value4_array[9];	/* 0xf48 */
	uint32_t mdns_y_ass_wei_adj_value5_array[9];	/* 0xf6c */
	uint32_t mdns_y_sad_wei_adj_value0_array[9];	/* 0xf90 */
	uint32_t mdns_y_sad_wei_adj_value1_array[9];	/* 0xfb4 */
	uint32_t mdns_y_sad_wei_adj_value2_array[9];	/* 0xfd8 */
	uint32_t mdns_y_sad_wei_adj_value3_array[9];	/* 0xffc */
	uint32_t mdns_y_sad_wei_adj_value4_array[9];	/* 0x1020 */
	uint32_t mdns_y_sad_wei_adj_value5_array[9];	/* 0x1044 */
	uint32_t mdns_y_sad_ave_thres_wdr_array[9];	/* 0x1068 */
	uint32_t mdns_y_sad_ass_thres_wdr_array[9];	/* 0x108c */
	uint32_t mdns_y_sta_ave_thres_wdr_array[9];	/* 0x10b0 */
	uint32_t mdns_y_sta_ass_thres_wdr_array[9];	/* 0x10d4 */
	uint32_t mdns_y_sta_motion_thres_wdr_array[9];	/* 0x10f8 */
	uint32_t mdns_y_ref_wei_b_max_wdr_array[9];	/* 0x111c */
	uint32_t mdns_y_ref_wei_b_min_wdr_array[9];	/* 0x1140 */
	uint32_t mdns_y_pspa_cur_median_win_opt_array[9];	/* 0x1164 */
	uint32_t mdns_y_pspa_cur_bi_thres_array[9];	/* 0x1188 */
	uint32_t mdns_y_pspa_cur_bi_wei_seg_array[9];	/* 0x11ac */
	uint32_t mdns_y_pspa_cur_bi_wei0_array[9];	/* 0x11d0 */
	uint32_t mdns_y_pspa_cur_bi_wei1_array[9];	/* 0x11f4 */
	uint32_t mdns_y_pspa_cur_bi_wei2_array[9];	/* 0x1218 */
	uint32_t mdns_y_pspa_cur_bi_wei3_array[9];	/* 0x123c */
	uint32_t mdns_y_pspa_cur_bi_wei4_array[9];	/* 0x1260 */
	uint32_t mdns_y_pspa_cur_lmt_op_en_array[9];	/* 0x1284 */
	uint32_t mdns_y_pspa_cur_lmt_wei_array[9];	/* 0x12a8 */
	uint32_t mdns_y_pspa_ref_median_win_opt_array[9];	/* 0x12cc */
	uint32_t mdns_y_pspa_ref_bi_thres_array[9];	/* 0x12f0 */
	uint32_t mdns_y_pspa_ref_bi_wei_seg_array[9];	/* 0x1314 */
	uint32_t mdns_y_pspa_ref_bi_wei0_array[9];	/* 0x1338 */
	uint32_t mdns_y_pspa_ref_bi_wei1_array[9];	/* 0x135c */
	uint32_t mdns_y_pspa_ref_bi_wei2_array[9];	/* 0x1380 */
	uint32_t mdns_y_pspa_ref_bi_wei3_array[9];	/* 0x13a4 */
	uint32_t mdns_y_pspa_ref_bi_wei4_array[9];	/* 0x13c8 */
	uint32_t mdns_y_pspa_ref_lmt_op_en_array[9];	/* 0x13ec */
	uint32_t mdns_y_pspa_ref_lmt_wei_array[9];	/* 0x1410 */
	uint32_t mdns_y_piir_edge_thres0_array[9];	/* 0x1434 */
	uint32_t mdns_y_piir_edge_thres1_array[9];	/* 0x1458 */
	uint32_t mdns_y_piir_edge_thres2_array[9];	/* 0x147c */
	uint32_t mdns_y_piir_edge_wei0_array[9];	/* 0x14a0 */
	uint32_t mdns_y_piir_edge_wei1_array[9];	/* 0x14c4 */
	uint32_t mdns_y_piir_edge_wei2_array[9];	/* 0x14e8 */
	uint32_t mdns_y_piir_edge_wei3_array[9];	/* 0x150c */
	uint32_t mdns_y_piir_cur_fs_wei_array[9];	/* 0x1530 */
	uint32_t mdns_y_piir_ref_fs_wei_array[9];	/* 0x1554 */
	uint32_t mdns_y_pspa_fnl_fus_thres_array[9];	/* 0x1578 */
	uint32_t mdns_y_pspa_fnl_fus_swei_array[9];	/* 0x159c */
	uint32_t mdns_y_pspa_fnl_fus_dwei_array[9];	/* 0x15c0 */
	uint32_t mdns_y_fspa_cur_fus_seg_array[9];	/* 0x15e4 */
	uint32_t mdns_y_fspa_cur_fus_wei_0_array[9];	/* 0x1608 */
	uint32_t mdns_y_fspa_cur_fus_wei_16_array[9];	/* 0x162c */
	uint32_t mdns_y_fspa_cur_fus_wei_32_array[9];	/* 0x1650 */
	uint32_t mdns_y_fspa_cur_fus_wei_48_array[9];	/* 0x1674 */
	uint32_t mdns_y_fspa_cur_fus_wei_64_array[9];	/* 0x1698 */
	uint32_t mdns_y_fspa_cur_fus_wei_80_array[9];	/* 0x16bc */
	uint32_t mdns_y_fspa_cur_fus_wei_96_array[9];	/* 0x16e0 */
	uint32_t mdns_y_fspa_cur_fus_wei_112_array[9];	/* 0x1704 */
	uint32_t mdns_y_fspa_cur_fus_wei_128_array[9];	/* 0x1728 */
	uint32_t mdns_y_fspa_cur_fus_wei_144_array[9];	/* 0x174c */
	uint32_t mdns_y_fspa_cur_fus_wei_160_array[9];	/* 0x1770 */
	uint32_t mdns_y_fspa_cur_fus_wei_176_array[9];	/* 0x1794 */
	uint32_t mdns_y_fspa_cur_fus_wei_192_array[9];	/* 0x17b8 */
	uint32_t mdns_y_fspa_cur_fus_wei_208_array[9];	/* 0x17dc */
	uint32_t mdns_y_fspa_cur_fus_wei_224_array[9];	/* 0x1800 */
	uint32_t mdns_y_fspa_cur_fus_wei_240_array[9];	/* 0x1824 */
	uint32_t mdns_y_fspa_ref_fus_seg_array[9];	/* 0x1848 */
	uint32_t mdns_y_fspa_ref_fus_wei_0_array[9];	/* 0x186c */
	uint32_t mdns_y_fspa_ref_fus_wei_16_array[9];	/* 0x1890 */
	uint32_t mdns_y_fspa_ref_fus_wei_32_array[9];	/* 0x18b4 */
	uint32_t mdns_y_fspa_ref_fus_wei_48_array[9];	/* 0x18d8 */
	uint32_t mdns_y_fspa_ref_fus_wei_64_array[9];	/* 0x18fc */
	uint32_t mdns_y_fspa_ref_fus_wei_80_array[9];	/* 0x1920 */
	uint32_t mdns_y_fspa_ref_fus_wei_96_array[9];	/* 0x1944 */
	uint32_t mdns_y_fspa_ref_fus_wei_112_array[9];	/* 0x1968 */
	uint32_t mdns_y_fspa_ref_fus_wei_128_array[9];	/* 0x198c */
	uint32_t mdns_y_fspa_ref_fus_wei_144_array[9];	/* 0x19b0 */
	uint32_t mdns_y_fspa_ref_fus_wei_160_array[9];	/* 0x19d4 */
	uint32_t mdns_y_fspa_ref_fus_wei_176_array[9];	/* 0x19f8 */
	uint32_t mdns_y_fspa_ref_fus_wei_192_array[9];	/* 0x1a1c */
	uint32_t mdns_y_fspa_ref_fus_wei_208_array[9];	/* 0x1a40 */
	uint32_t mdns_y_fspa_ref_fus_wei_224_array[9];	/* 0x1a64 */
	uint32_t mdns_y_fspa_ref_fus_wei_240_array[9];	/* 0x1a88 */
	uint32_t mdns_y_fiir_edge_thres0_array[9];	/* 0x1aac */
	uint32_t mdns_y_fiir_edge_thres1_array[9];	/* 0x1ad0 */
	uint32_t mdns_y_fiir_edge_thres2_array[9];	/* 0x1af4 */
	uint32_t mdns_y_fiir_edge_wei0_array[9];	/* 0x1b18 */
	uint32_t mdns_y_fiir_edge_wei1_array[9];	/* 0x1b3c */
	uint32_t mdns_y_fiir_edge_wei2_array[9];	/* 0x1b60 */
	uint32_t mdns_y_fiir_edge_wei3_array[9];	/* 0x1b84 */
	uint32_t mdns_y_fiir_fus_seg_array[9];	/* 0x1ba8 */
	uint32_t mdns_y_fiir_fus_wei0_array[9];	/* 0x1bcc */
	uint32_t mdns_y_fiir_fus_wei1_array[9];	/* 0x1bf0 */
	uint32_t mdns_y_fiir_fus_wei2_array[9];	/* 0x1c14 */
	uint32_t mdns_y_fiir_fus_wei3_array[9];	/* 0x1c38 */
	uint32_t mdns_y_fiir_fus_wei4_array[9];	/* 0x1c5c */
	uint32_t mdns_y_fiir_fus_wei5_array[9];	/* 0x1c80 */
	uint32_t mdns_y_fiir_fus_wei6_array[9];	/* 0x1ca4 */
	uint32_t mdns_y_fiir_fus_wei7_array[9];	/* 0x1cc8 */
	uint32_t mdns_y_fiir_fus_wei8_array[9];	/* 0x1cec */
	uint32_t mdns_y_con_thres_array[9];	/* 0x1d10 */
	uint32_t mdns_y_con_stren_array[9];	/* 0x1d34 */
	uint32_t mdns_y_pspa_cur_median_win_opt_wdr_array[9];	/* 0x1d58 */
	uint32_t mdns_y_pspa_cur_bi_thres_wdr_array[9];	/* 0x1d7c */
	uint32_t mdns_y_pspa_cur_bi_wei0_wdr_array[9];	/* 0x1da0 */
	uint32_t mdns_y_pspa_ref_median_win_opt_wdr_array[9];	/* 0x1dc4 */
	uint32_t mdns_y_pspa_ref_bi_thres_wdr_array[9];	/* 0x1de8 */
	uint32_t mdns_y_pspa_ref_bi_wei0_wdr_array[9];	/* 0x1e0c */
	uint32_t mdns_y_piir_cur_fs_wei_wdr_array[9];	/* 0x1e30 */
	uint32_t mdns_y_piir_ref_fs_wei_wdr_array[9];	/* 0x1e54 */
	uint32_t mdns_y_fspa_cur_fus_wei_144_wdr_array[9];	/* 0x1e78 */
	uint32_t mdns_y_fspa_cur_fus_wei_160_wdr_array[9];	/* 0x1e9c */
	uint32_t mdns_y_fspa_cur_fus_wei_176_wdr_array[9];	/* 0x1ec0 */
	uint32_t mdns_y_fspa_cur_fus_wei_192_wdr_array[9];	/* 0x1ee4 */
	uint32_t mdns_y_fspa_cur_fus_wei_208_wdr_array[9];	/* 0x1f08 */
	uint32_t mdns_y_fspa_cur_fus_wei_224_wdr_array[9];	/* 0x1f2c */
	uint32_t mdns_y_fspa_cur_fus_wei_240_wdr_array[9];	/* 0x1f50 */
	uint32_t mdns_y_fspa_ref_fus_wei_144_wdr_array[9];	/* 0x1f74 */
	uint32_t mdns_y_fspa_ref_fus_wei_160_wdr_array[9];	/* 0x1f98 */
	uint32_t mdns_y_fspa_ref_fus_wei_176_wdr_array[9];	/* 0x1fbc */
	uint32_t mdns_y_fspa_ref_fus_wei_192_wdr_array[9];	/* 0x1fe0 */
	uint32_t mdns_y_fspa_ref_fus_wei_208_wdr_array[9];	/* 0x2004 */
	uint32_t mdns_y_fspa_ref_fus_wei_224_wdr_array[9];	/* 0x2028 */
	uint32_t mdns_y_fspa_ref_fus_wei_240_wdr_array[9];	/* 0x204c */
	uint32_t mdns_y_fiir_fus_wei0_wdr_array[9];	/* 0x2070 */
	uint32_t mdns_y_fiir_fus_wei1_wdr_array[9];	/* 0x2094 */
	uint32_t mdns_y_fiir_fus_wei2_wdr_array[9];	/* 0x20b8 */
	uint32_t mdns_y_fiir_fus_wei3_wdr_array[9];	/* 0x20dc */
	uint32_t mdns_y_fiir_fus_wei4_wdr_array[9];	/* 0x2100 */
	uint32_t mdns_y_fiir_fus_wei5_wdr_array[9];	/* 0x2124 */
	uint32_t mdns_y_fiir_fus_wei6_wdr_array[9];	/* 0x2148 */
	uint32_t mdns_y_fiir_fus_wei7_wdr_array[9];	/* 0x216c */
	uint32_t mdns_y_fiir_fus_wei8_wdr_array[9];	/* 0x2190 */
	uint32_t mdns_c_sad_win_opt_array[9];	/* 0x21b4 */
	uint32_t mdns_c_sad_ave_thres_array[9];	/* 0x21d8 */
	uint32_t mdns_c_sad_ave_slope_array[9];	/* 0x21fc */
	uint32_t mdns_c_sad_dtb_thres_array[9];	/* 0x2220 */
	uint32_t mdns_c_sad_ass_thres_array[9];	/* 0x2244 */
	uint32_t mdns_c_ref_wei_mv_array[9];	/* 0x2268 */
	uint32_t mdns_c_ref_wei_fake_array[9];	/* 0x228c */
	uint32_t mdns_c_ref_wei_f_max_array[9];	/* 0x22b0 */
	uint32_t mdns_c_ref_wei_f_min_array[9];	/* 0x22d4 */
	uint32_t mdns_c_ref_wei_b_max_array[9];	/* 0x22f8 */
	uint32_t mdns_c_ref_wei_b_min_array[9];	/* 0x231c */
	uint32_t mdns_c_ref_wei_r_max_array[9];	/* 0x2340 */
	uint32_t mdns_c_ref_wei_r_min_array[9];	/* 0x2364 */
	uint32_t mdns_c_ref_wei_increase_array[9];	/* 0x2388 */
	uint32_t mdns_c_edge_thr_adj_seg_array[9];	/* 0x23ac */
	uint32_t mdns_c_luma_thr_adj_seg_array[9];	/* 0x23d0 */
	uint32_t mdns_c_dtb_thr_adj_seg_array[9];	/* 0x23f4 */
	uint32_t mdns_c_ass_thr_adj_seg_array[9];	/* 0x2418 */
	uint32_t mdns_c_corner_thr_adj_value_array[9];	/* 0x243c */
	uint32_t mdns_c_edge_thr_adj_value0_array[9];	/* 0x2460 */
	uint32_t mdns_c_edge_thr_adj_value1_array[9];	/* 0x2484 */
	uint32_t mdns_c_edge_thr_adj_value2_array[9];	/* 0x24a8 */
	uint32_t mdns_c_edge_thr_adj_value3_array[9];	/* 0x24cc */
	uint32_t mdns_c_edge_thr_adj_value4_array[9];	/* 0x24f0 */
	uint32_t mdns_c_edge_thr_adj_value5_array[9];	/* 0x2514 */
	uint32_t mdns_c_luma_thr_adj_value0_array[9];	/* 0x2538 */
	uint32_t mdns_c_luma_thr_adj_value1_array[9];	/* 0x255c */
	uint32_t mdns_c_luma_thr_adj_value2_array[9];	/* 0x2580 */
	uint32_t mdns_c_luma_thr_adj_value3_array[9];	/* 0x25a4 */
	uint32_t mdns_c_luma_thr_adj_value4_array[9];	/* 0x25c8 */
	uint32_t mdns_c_luma_thr_adj_value5_array[9];	/* 0x25ec */
	uint32_t mdns_c_dtb_thr_adj_value0_array[9];	/* 0x2610 */
	uint32_t mdns_c_dtb_thr_adj_value1_array[9];	/* 0x2634 */
	uint32_t mdns_c_dtb_thr_adj_value2_array[9];	/* 0x2658 */
	uint32_t mdns_c_dtb_thr_adj_value3_array[9];	/* 0x267c */
	uint32_t mdns_c_dtb_thr_adj_value4_array[9];	/* 0x26a0 */
	uint32_t mdns_c_dtb_thr_adj_value5_array[9];	/* 0x26c4 */
	uint32_t mdns_c_ass_thr_adj_value0_array[9];	/* 0x26e8 */
	uint32_t mdns_c_ass_thr_adj_value1_array[9];	/* 0x270c */
	uint32_t mdns_c_ass_thr_adj_value2_array[9];	/* 0x2730 */
	uint32_t mdns_c_ass_thr_adj_value3_array[9];	/* 0x2754 */
	uint32_t mdns_c_ass_thr_adj_value4_array[9];	/* 0x2778 */
	uint32_t mdns_c_ass_thr_adj_value5_array[9];	/* 0x279c */
	uint32_t mdns_c_edge_wei_adj_seg_array[9];	/* 0x27c0 */
	uint32_t mdns_c_luma_wei_adj_seg_array[9];	/* 0x27e4 */
	uint32_t mdns_c_dtb_wei_adj_seg_array[9];	/* 0x2808 */
	uint32_t mdns_c_ass_wei_adj_seg_array[9];	/* 0x282c */
	uint32_t mdns_c_sad_wei_adj_seg_array[9];	/* 0x2850 */
	uint32_t mdns_c_corner_wei_adj_value_array[9];	/* 0x2874 */
	uint32_t mdns_c_edge_wei_adj_value0_array[9];	/* 0x2898 */
	uint32_t mdns_c_edge_wei_adj_value1_array[9];	/* 0x28bc */
	uint32_t mdns_c_edge_wei_adj_value2_array[9];	/* 0x28e0 */
	uint32_t mdns_c_edge_wei_adj_value3_array[9];	/* 0x2904 */
	uint32_t mdns_c_edge_wei_adj_value4_array[9];	/* 0x2928 */
	uint32_t mdns_c_edge_wei_adj_value5_array[9];	/* 0x294c */
	uint32_t mdns_c_luma_wei_adj_value0_array[9];	/* 0x2970 */
	uint32_t mdns_c_luma_wei_adj_value1_array[9];	/* 0x2994 */
	uint32_t mdns_c_luma_wei_adj_value2_array[9];	/* 0x29b8 */
	uint32_t mdns_c_luma_wei_adj_value3_array[9];	/* 0x29dc */
	uint32_t mdns_c_luma_wei_adj_value4_array[9];	/* 0x2a00 */
	uint32_t mdns_c_luma_wei_adj_value5_array[9];	/* 0x2a24 */
	uint32_t mdns_c_dtb_wei_adj_value0_array[9];	/* 0x2a48 */
	uint32_t mdns_c_dtb_wei_adj_value1_array[9];	/* 0x2a6c */
	uint32_t mdns_c_dtb_wei_adj_value2_array[9];	/* 0x2a90 */
	uint32_t mdns_c_dtb_wei_adj_value3_array[9];	/* 0x2ab4 */
	uint32_t mdns_c_dtb_wei_adj_value4_array[9];	/* 0x2ad8 */
	uint32_t mdns_c_dtb_wei_adj_value5_array[9];	/* 0x2afc */
	uint32_t mdns_c_ass_wei_adj_value0_array[9];	/* 0x2b20 */
	uint32_t mdns_c_ass_wei_adj_value1_array[9];	/* 0x2b44 */
	uint32_t mdns_c_ass_wei_adj_value2_array[9];	/* 0x2b68 */
	uint32_t mdns_c_ass_wei_adj_value3_array[9];	/* 0x2b8c */
	uint32_t mdns_c_ass_wei_adj_value4_array[9];	/* 0x2bb0 */
	uint32_t mdns_c_ass_wei_adj_value5_array[9];	/* 0x2bd4 */
	uint32_t mdns_c_sad_wei_adj_value0_array[9];	/* 0x2bf8 */
	uint32_t mdns_c_sad_wei_adj_value1_array[9];	/* 0x2c1c */
	uint32_t mdns_c_sad_wei_adj_value2_array[9];	/* 0x2c40 */
	uint32_t mdns_c_sad_wei_adj_value3_array[9];	/* 0x2c64 */
	uint32_t mdns_c_sad_wei_adj_value4_array[9];	/* 0x2c88 */
	uint32_t mdns_c_sad_wei_adj_value5_array[9];	/* 0x2cac */
	uint32_t mdns_c_sad_ave_thres_wdr_array[9];	/* 0x2cd0 */
	uint32_t mdns_c_sad_ass_thres_wdr_array[9];	/* 0x2cf4 */
	uint32_t mdns_c_ref_wei_b_max_wdr_array[9];	/* 0x2d18 */
	uint32_t mdns_c_ref_wei_b_min_wdr_array[9];	/* 0x2d3c */
	uint32_t mdns_c_median_smj_thres_array[9];	/* 0x2d60 */
	uint32_t mdns_c_median_edg_thres_array[9];	/* 0x2d84 */
	uint32_t mdns_c_median_cur_lmt_op_en_array[9];	/* 0x2da8 */
	uint32_t mdns_c_median_cur_lmt_wei_array[9];	/* 0x2dcc */
	uint32_t mdns_c_median_cur_ss_wei_array[9];	/* 0x2df0 */
	uint32_t mdns_c_median_cur_se_wei_array[9];	/* 0x2e14 */
	uint32_t mdns_c_median_cur_ms_wei_array[9];	/* 0x2e38 */
	uint32_t mdns_c_median_cur_me_wei_array[9];	/* 0x2e5c */
	uint32_t mdns_c_median_ref_lmt_op_en_array[9];	/* 0x2e80 */
	uint32_t mdns_c_median_ref_lmt_wei_array[9];	/* 0x2ea4 */
	uint32_t mdns_c_median_ref_ss_wei_array[9];	/* 0x2ec8 */
	uint32_t mdns_c_median_ref_se_wei_array[9];	/* 0x2eec */
	uint32_t mdns_c_median_ref_ms_wei_array[9];	/* 0x2f10 */
	uint32_t mdns_c_median_ref_me_wei_array[9];	/* 0x2f34 */
	uint32_t mdns_c_bgm_win_opt_array[9];	/* 0x2f58 */
	uint32_t mdns_c_bgm_cur_src_array[9];	/* 0x2f7c */
	uint32_t mdns_c_bgm_ref_src_array[9];	/* 0x2fa0 */
	uint32_t mdns_c_bgm_false_thres_array[9];	/* 0x2fc4 */
	uint32_t mdns_c_bgm_false_step_array[9];	/* 0x2fe8 */
	uint32_t mdns_c_piir_edge_thres0_array[9];	/* 0x300c */
	uint32_t mdns_c_piir_edge_thres1_array[9];	/* 0x3030 */
	uint32_t mdns_c_piir_edge_thres2_array[9];	/* 0x3054 */
	uint32_t mdns_c_piir_edge_wei0_array[9];	/* 0x3078 */
	uint32_t mdns_c_piir_edge_wei1_array[9];	/* 0x309c */
	uint32_t mdns_c_piir_edge_wei2_array[9];	/* 0x30c0 */
	uint32_t mdns_c_piir_edge_wei3_array[9];	/* 0x30e4 */
	uint32_t mdns_c_piir_cur_fs_wei_array[9];	/* 0x3108 */
	uint32_t mdns_c_piir_ref_fs_wei_array[9];	/* 0x312c */
	uint32_t mdns_c_fspa_cur_fus_seg_array[9];	/* 0x3150 */
	uint32_t mdns_c_fspa_cur_fus_wei_0_array[9];	/* 0x3174 */
	uint32_t mdns_c_fspa_cur_fus_wei_16_array[9];	/* 0x3198 */
	uint32_t mdns_c_fspa_cur_fus_wei_32_array[9];	/* 0x31bc */
	uint32_t mdns_c_fspa_cur_fus_wei_48_array[9];	/* 0x31e0 */
	uint32_t mdns_c_fspa_cur_fus_wei_64_array[9];	/* 0x3204 */
	uint32_t mdns_c_fspa_cur_fus_wei_80_array[9];	/* 0x3228 */
	uint32_t mdns_c_fspa_cur_fus_wei_96_array[9];	/* 0x324c */
	uint32_t mdns_c_fspa_cur_fus_wei_112_array[9];	/* 0x3270 */
	uint32_t mdns_c_fspa_cur_fus_wei_128_array[9];	/* 0x3294 */
	uint32_t mdns_c_fspa_cur_fus_wei_144_array[9];	/* 0x32b8 */
	uint32_t mdns_c_fspa_cur_fus_wei_160_array[9];	/* 0x32dc */
	uint32_t mdns_c_fspa_cur_fus_wei_176_array[9];	/* 0x3300 */
	uint32_t mdns_c_fspa_cur_fus_wei_192_array[9];	/* 0x3324 */
	uint32_t mdns_c_fspa_cur_fus_wei_208_array[9];	/* 0x3348 */
	uint32_t mdns_c_fspa_cur_fus_wei_224_array[9];	/* 0x336c */
	uint32_t mdns_c_fspa_cur_fus_wei_240_array[9];	/* 0x3390 */
	uint32_t mdns_c_fspa_ref_fus_seg_array[9];	/* 0x33b4 */
	uint32_t mdns_c_fspa_ref_fus_wei_0_array[9];	/* 0x33d8 */
	uint32_t mdns_c_fspa_ref_fus_wei_16_array[9];	/* 0x33fc */
	uint32_t mdns_c_fspa_ref_fus_wei_32_array[9];	/* 0x3420 */
	uint32_t mdns_c_fspa_ref_fus_wei_48_array[9];	/* 0x3444 */
	uint32_t mdns_c_fspa_ref_fus_wei_64_array[9];	/* 0x3468 */
	uint32_t mdns_c_fspa_ref_fus_wei_80_array[9];	/* 0x348c */
	uint32_t mdns_c_fspa_ref_fus_wei_96_array[9];	/* 0x34b0 */
	uint32_t mdns_c_fspa_ref_fus_wei_112_array[9];	/* 0x34d4 */
	uint32_t mdns_c_fspa_ref_fus_wei_128_array[9];	/* 0x34f8 */
	uint32_t mdns_c_fspa_ref_fus_wei_144_array[9];	/* 0x351c */
	uint32_t mdns_c_fspa_ref_fus_wei_160_array[9];	/* 0x3540 */
	uint32_t mdns_c_fspa_ref_fus_wei_176_array[9];	/* 0x3564 */
	uint32_t mdns_c_fspa_ref_fus_wei_192_array[9];	/* 0x3588 */
	uint32_t mdns_c_fspa_ref_fus_wei_208_array[9];	/* 0x35ac */
	uint32_t mdns_c_fspa_ref_fus_wei_224_array[9];	/* 0x35d0 */
	uint32_t mdns_c_fspa_ref_fus_wei_240_array[9];	/* 0x35f4 */
	uint32_t mdns_c_fiir_edge_thres0_array[9];	/* 0x3618 */
	uint32_t mdns_c_fiir_edge_thres1_array[9];	/* 0x363c */
	uint32_t mdns_c_fiir_edge_thres2_array[9];	/* 0x3660 */
	uint32_t mdns_c_fiir_edge_wei0_array[9];	/* 0x3684 */
	uint32_t mdns_c_fiir_edge_wei1_array[9];	/* 0x36a8 */
	uint32_t mdns_c_fiir_edge_wei2_array[9];	/* 0x36cc */
	uint32_t mdns_c_fiir_edge_wei3_array[9];	/* 0x36f0 */
	uint32_t mdns_c_fiir_fus_seg_array[9];	/* 0x3714 */
	uint32_t mdns_c_fiir_fus_wei0_array[9];	/* 0x3738 */
	uint32_t mdns_c_fiir_fus_wei1_array[9];	/* 0x375c */
	uint32_t mdns_c_fiir_fus_wei2_array[9];	/* 0x3780 */
	uint32_t mdns_c_fiir_fus_wei3_array[9];	/* 0x37a4 */
	uint32_t mdns_c_fiir_fus_wei4_array[9];	/* 0x37c8 */
	uint32_t mdns_c_fiir_fus_wei5_array[9];	/* 0x37ec */
	uint32_t mdns_c_fiir_fus_wei6_array[9];	/* 0x3810 */
	uint32_t mdns_c_fiir_fus_wei7_array[9];	/* 0x3834 */
	uint32_t mdns_c_fiir_fus_wei8_array[9];	/* 0x3858 */
	uint32_t mdns_c_false_smj_thres_array[9];	/* 0x387c */
	uint32_t mdns_c_false_edg_thres0_array[9];	/* 0x38a0 */
	uint32_t mdns_c_false_edg_thres1_array[9];	/* 0x38c4 */
	uint32_t mdns_c_false_edg_thres2_array[9];	/* 0x38e8 */
	uint32_t mdns_c_false_thres_s0_array[9];	/* 0x390c */
	uint32_t mdns_c_false_thres_s1_array[9];	/* 0x3930 */
	uint32_t mdns_c_false_thres_s2_array[9];	/* 0x3954 */
	uint32_t mdns_c_false_thres_s3_array[9];	/* 0x3978 */
	uint32_t mdns_c_false_step_s0_array[9];	/* 0x399c */
	uint32_t mdns_c_false_step_s1_array[9];	/* 0x39c0 */
	uint32_t mdns_c_false_step_s2_array[9];	/* 0x39e4 */
	uint32_t mdns_c_false_step_s3_array[9];	/* 0x3a08 */
	uint32_t mdns_c_false_thres_m0_array[9];	/* 0x3a2c */
	uint32_t mdns_c_false_thres_m1_array[9];	/* 0x3a50 */
	uint32_t mdns_c_false_thres_m2_array[9];	/* 0x3a74 */
	uint32_t mdns_c_false_thres_m3_array[9];	/* 0x3a98 */
	uint32_t mdns_c_false_step_m0_array[9];	/* 0x3abc */
	uint32_t mdns_c_false_step_m1_array[9];	/* 0x3ae0 */
	uint32_t mdns_c_false_step_m2_array[9];	/* 0x3b04 */
	uint32_t mdns_c_false_step_m3_array[9];	/* 0x3b28 */
	uint32_t mdns_c_sat_lmt_thres_array[9];	/* 0x3b4c */
	uint32_t mdns_c_sat_lmt_stren_array[9];	/* 0x3b70 */
	uint32_t mdns_c_median_cur_ss_wei_wdr_array[9];	/* 0x3b94 */
	uint32_t mdns_c_median_cur_se_wei_wdr_array[9];	/* 0x3bb8 */
	uint32_t mdns_c_median_cur_ms_wei_wdr_array[9];	/* 0x3bdc */
	uint32_t mdns_c_median_cur_me_wei_wdr_array[9];	/* 0x3c00 */
	uint32_t mdns_c_median_ref_ss_wei_wdr_array[9];	/* 0x3c24 */
	uint32_t mdns_c_median_ref_se_wei_wdr_array[9];	/* 0x3c48 */
	uint32_t mdns_c_median_ref_ms_wei_wdr_array[9];	/* 0x3c6c */
	uint32_t mdns_c_median_ref_me_wei_wdr_array[9];	/* 0x3c90 */
	uint32_t mdns_c_piir_cur_fs_wei_wdr_array[9];	/* 0x3cb4 */
	uint32_t mdns_c_piir_ref_fs_wei_wdr_array[9];	/* 0x3cd8 */
	uint32_t mdns_c_fspa_cur_fus_wei_144_wdr_array[9];	/* 0x3cfc */
	uint32_t mdns_c_fspa_cur_fus_wei_160_wdr_array[9];	/* 0x3d20 */
	uint32_t mdns_c_fspa_cur_fus_wei_176_wdr_array[9];	/* 0x3d44 */
	uint32_t mdns_c_fspa_cur_fus_wei_192_wdr_array[9];	/* 0x3d68 */
	uint32_t mdns_c_fspa_cur_fus_wei_208_wdr_array[9];	/* 0x3d8c */
	uint32_t mdns_c_fspa_cur_fus_wei_224_wdr_array[9];	/* 0x3db0 */
	uint32_t mdns_c_fspa_cur_fus_wei_240_wdr_array[9];	/* 0x3dd4 */
	uint32_t mdns_c_fspa_ref_fus_wei_144_wdr_array[9];	/* 0x3df8 */
	uint32_t mdns_c_fspa_ref_fus_wei_160_wdr_array[9];	/* 0x3e1c */
	uint32_t mdns_c_fspa_ref_fus_wei_176_wdr_array[9];	/* 0x3e40 */
	uint32_t mdns_c_fspa_ref_fus_wei_192_wdr_array[9];	/* 0x3e64 */
	uint32_t mdns_c_fspa_ref_fus_wei_208_wdr_array[9];	/* 0x3e88 */
	uint32_t mdns_c_fspa_ref_fus_wei_224_wdr_array[9];	/* 0x3eac */
	uint32_t mdns_c_fspa_ref_fus_wei_240_wdr_array[9];	/* 0x3ed0 */
	uint32_t mdns_c_fiir_fus_wei0_wdr_array[9];	/* 0x3ef4 */
	uint32_t mdns_c_fiir_fus_wei1_wdr_array[9];	/* 0x3f18 */
	uint32_t mdns_c_fiir_fus_wei2_wdr_array[9];	/* 0x3f3c */
	uint32_t mdns_c_fiir_fus_wei3_wdr_array[9];	/* 0x3f60 */
	uint32_t mdns_c_fiir_fus_wei4_wdr_array[9];	/* 0x3f84 */
	uint32_t mdns_c_fiir_fus_wei5_wdr_array[9];	/* 0x3fa8 */
	uint32_t mdns_c_fiir_fus_wei6_wdr_array[9];	/* 0x3fcc */
	uint32_t mdns_c_fiir_fus_wei7_wdr_array[9];	/* 0x3ff0 */
	uint32_t mdns_c_fiir_fus_wei8_wdr_array[9];	/* 0x4014 */
	uint32_t mdns_c_sat_nml_stren_array[9];	/* 0x4038 */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_filter_en_array) == 0x0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sf_cur_en_array) == 0x4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sf_ref_en_array) == 0x8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_debug_array) == 0xc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_uv_filter_en_array) == 0x10, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_uv_sf_cur_en_array) == 0x14, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_uv_sf_ref_en_array) == 0x18, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_uv_debug_array) == 0x1c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_ass_enable_array) == 0x20, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_sta_inter_en_array) == 0x24, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_sta_group_num_array) == 0x28, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_sta_max_num_array) == 0x2c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_bgm_enable_array) == 0x30, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_bgm_inter_en_array) == 0x34, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_psn_enable_array) == 0x38, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_psn_max_num_array) == 0x3c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_ref_wei_byps_array) == 0x40, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_out_adj_mode_y_array) == 0x44, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_out_adj_mode_c_array) == 0x48, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_win_opt_array) == 0x4c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_ave_thres_array) == 0x70, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_ave_slope_array) == 0x94, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_dtb_thres_array) == 0xb8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_ass_thres_array) == 0xdc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_blk_size_array) == 0x100, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_win_opt_array) == 0x124, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_ave_thres_array) == 0x148, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_dtb_thres_array) == 0x16c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_ass_thres_array) == 0x190, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_motion_thres_array) == 0x1b4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_sta_array) == 0x1d8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_psn_array) == 0x218, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_mv_array) == 0x258, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_fake_array) == 0x27c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_sta_fs_opt_array) == 0x2a0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_psn_fs_opt_array) == 0x2c4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_f_max_array) == 0x2e8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_f_min_array) == 0x30c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_b_max_array) == 0x330, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_b_min_array) == 0x354, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_r_max_array) == 0x378, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_r_min_array) == 0x39c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_increase_array) == 0x3c0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_length_t_array) == 0x3e4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_length_b_array) == 0x408, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_length_l_array) == 0x42c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_length_r_array) == 0x450, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_win_opt_array) == 0x474, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_div_opt_array) == 0x498, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_type_opt_array) == 0x4bc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_win_opt_array) == 0x4e0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_div_opt_array) == 0x504, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_squ_en_array) == 0x528, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_squ_div_opt_array) == 0x54c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_win_opt_array) == 0x570, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_div_opt_array) == 0x594, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_sad_en_array) == 0x5b8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_sta_en_array) == 0x5dc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_num_thres_array) == 0x600, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_cmp_thres0_array) == 0x624, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_cmp_thres1_array) == 0x648, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_cmp_thres2_array) == 0x66c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_cmp_thres3_array) == 0x690, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_thres0_array) == 0x6b4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_thres1_array) == 0x6d8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_thres2_array) == 0x6fc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_hist_thres3_array) == 0x720, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_seg_array) == 0x744, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_seg_array) == 0x768, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_seg_array) == 0x78c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_seg_array) == 0x7b0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_thr_adj_value_array) == 0x7d4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value0_array) == 0x7f8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value1_array) == 0x81c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value2_array) == 0x840, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value3_array) == 0x864, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value4_array) == 0x888, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_thr_adj_value5_array) == 0x8ac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value0_array) == 0x8d0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value1_array) == 0x8f4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value2_array) == 0x918, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value3_array) == 0x93c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value4_array) == 0x960, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_thr_adj_value5_array) == 0x984, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value0_array) == 0x9a8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value1_array) == 0x9cc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value2_array) == 0x9f0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value3_array) == 0xa14, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value4_array) == 0xa38, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_thr_adj_value5_array) == 0xa5c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value0_array) == 0xa80, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value1_array) == 0xaa4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value2_array) == 0xac8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value3_array) == 0xaec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value4_array) == 0xb10, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_thr_adj_value5_array) == 0xb34, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_seg_array) == 0xb58, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_seg_array) == 0xb7c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_seg_array) == 0xba0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_seg_array) == 0xbc4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_seg_array) == 0xbe8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_corner_wei_adj_value_array) == 0xc0c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value0_array) == 0xc30, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value1_array) == 0xc54, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value2_array) == 0xc78, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value3_array) == 0xc9c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value4_array) == 0xcc0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_edge_wei_adj_value5_array) == 0xce4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value0_array) == 0xd08, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value1_array) == 0xd2c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value2_array) == 0xd50, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value3_array) == 0xd74, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value4_array) == 0xd98, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_luma_wei_adj_value5_array) == 0xdbc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value0_array) == 0xde0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value1_array) == 0xe04, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value2_array) == 0xe28, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value3_array) == 0xe4c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value4_array) == 0xe70, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_dtb_wei_adj_value5_array) == 0xe94, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value0_array) == 0xeb8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value1_array) == 0xedc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value2_array) == 0xf00, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value3_array) == 0xf24, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value4_array) == 0xf48, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ass_wei_adj_value5_array) == 0xf6c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value0_array) == 0xf90, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value1_array) == 0xfb4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value2_array) == 0xfd8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value3_array) == 0xffc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value4_array) == 0x1020, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_wei_adj_value5_array) == 0x1044, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_ave_thres_wdr_array) == 0x1068, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sad_ass_thres_wdr_array) == 0x108c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_ave_thres_wdr_array) == 0x10b0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_ass_thres_wdr_array) == 0x10d4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_sta_motion_thres_wdr_array) == 0x10f8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_b_max_wdr_array) == 0x111c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_ref_wei_b_min_wdr_array) == 0x1140, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_median_win_opt_array) == 0x1164, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_thres_array) == 0x1188, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei_seg_array) == 0x11ac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei0_array) == 0x11d0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei1_array) == 0x11f4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei2_array) == 0x1218, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei3_array) == 0x123c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei4_array) == 0x1260, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_lmt_op_en_array) == 0x1284, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_lmt_wei_array) == 0x12a8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_median_win_opt_array) == 0x12cc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_thres_array) == 0x12f0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei_seg_array) == 0x1314, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei0_array) == 0x1338, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei1_array) == 0x135c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei2_array) == 0x1380, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei3_array) == 0x13a4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei4_array) == 0x13c8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_lmt_op_en_array) == 0x13ec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_lmt_wei_array) == 0x1410, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_thres0_array) == 0x1434, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_thres1_array) == 0x1458, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_thres2_array) == 0x147c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_wei0_array) == 0x14a0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_wei1_array) == 0x14c4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_wei2_array) == 0x14e8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_edge_wei3_array) == 0x150c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_cur_fs_wei_array) == 0x1530, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_ref_fs_wei_array) == 0x1554, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_fnl_fus_thres_array) == 0x1578, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_fnl_fus_swei_array) == 0x159c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_fnl_fus_dwei_array) == 0x15c0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_seg_array) == 0x15e4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_0_array) == 0x1608, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_16_array) == 0x162c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_32_array) == 0x1650, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_48_array) == 0x1674, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_64_array) == 0x1698, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_80_array) == 0x16bc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_96_array) == 0x16e0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_112_array) == 0x1704, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_128_array) == 0x1728, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_144_array) == 0x174c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_160_array) == 0x1770, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_176_array) == 0x1794, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_192_array) == 0x17b8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_208_array) == 0x17dc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_224_array) == 0x1800, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_240_array) == 0x1824, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_seg_array) == 0x1848, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_0_array) == 0x186c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_16_array) == 0x1890, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_32_array) == 0x18b4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_48_array) == 0x18d8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_64_array) == 0x18fc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_80_array) == 0x1920, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_96_array) == 0x1944, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_112_array) == 0x1968, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_128_array) == 0x198c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_144_array) == 0x19b0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_160_array) == 0x19d4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_176_array) == 0x19f8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_192_array) == 0x1a1c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_208_array) == 0x1a40, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_224_array) == 0x1a64, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_240_array) == 0x1a88, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_thres0_array) == 0x1aac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_thres1_array) == 0x1ad0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_thres2_array) == 0x1af4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_wei0_array) == 0x1b18, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_wei1_array) == 0x1b3c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_wei2_array) == 0x1b60, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_edge_wei3_array) == 0x1b84, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_seg_array) == 0x1ba8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei0_array) == 0x1bcc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei1_array) == 0x1bf0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei2_array) == 0x1c14, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei3_array) == 0x1c38, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei4_array) == 0x1c5c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei5_array) == 0x1c80, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei6_array) == 0x1ca4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei7_array) == 0x1cc8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei8_array) == 0x1cec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_con_thres_array) == 0x1d10, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_con_stren_array) == 0x1d34, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_median_win_opt_wdr_array) == 0x1d58, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_thres_wdr_array) == 0x1d7c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_cur_bi_wei0_wdr_array) == 0x1da0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_median_win_opt_wdr_array) == 0x1dc4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_thres_wdr_array) == 0x1de8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_pspa_ref_bi_wei0_wdr_array) == 0x1e0c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_cur_fs_wei_wdr_array) == 0x1e30, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_piir_ref_fs_wei_wdr_array) == 0x1e54, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_144_wdr_array) == 0x1e78, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_160_wdr_array) == 0x1e9c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_176_wdr_array) == 0x1ec0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_192_wdr_array) == 0x1ee4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_208_wdr_array) == 0x1f08, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_224_wdr_array) == 0x1f2c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_cur_fus_wei_240_wdr_array) == 0x1f50, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_144_wdr_array) == 0x1f74, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_160_wdr_array) == 0x1f98, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_176_wdr_array) == 0x1fbc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_192_wdr_array) == 0x1fe0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_208_wdr_array) == 0x2004, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_224_wdr_array) == 0x2028, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fspa_ref_fus_wei_240_wdr_array) == 0x204c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei0_wdr_array) == 0x2070, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei1_wdr_array) == 0x2094, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei2_wdr_array) == 0x20b8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei3_wdr_array) == 0x20dc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei4_wdr_array) == 0x2100, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei5_wdr_array) == 0x2124, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei6_wdr_array) == 0x2148, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei7_wdr_array) == 0x216c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_y_fiir_fus_wei8_wdr_array) == 0x2190, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_win_opt_array) == 0x21b4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_ave_thres_array) == 0x21d8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_ave_slope_array) == 0x21fc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_dtb_thres_array) == 0x2220, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_ass_thres_array) == 0x2244, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_mv_array) == 0x2268, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_fake_array) == 0x228c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_f_max_array) == 0x22b0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_f_min_array) == 0x22d4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_b_max_array) == 0x22f8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_b_min_array) == 0x231c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_r_max_array) == 0x2340, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_r_min_array) == 0x2364, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_increase_array) == 0x2388, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_seg_array) == 0x23ac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_seg_array) == 0x23d0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_seg_array) == 0x23f4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_seg_array) == 0x2418, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_corner_thr_adj_value_array) == 0x243c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value0_array) == 0x2460, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value1_array) == 0x2484, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value2_array) == 0x24a8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value3_array) == 0x24cc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value4_array) == 0x24f0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_thr_adj_value5_array) == 0x2514, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value0_array) == 0x2538, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value1_array) == 0x255c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value2_array) == 0x2580, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value3_array) == 0x25a4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value4_array) == 0x25c8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_thr_adj_value5_array) == 0x25ec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value0_array) == 0x2610, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value1_array) == 0x2634, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value2_array) == 0x2658, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value3_array) == 0x267c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value4_array) == 0x26a0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_thr_adj_value5_array) == 0x26c4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value0_array) == 0x26e8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value1_array) == 0x270c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value2_array) == 0x2730, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value3_array) == 0x2754, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value4_array) == 0x2778, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_thr_adj_value5_array) == 0x279c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_seg_array) == 0x27c0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_seg_array) == 0x27e4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_seg_array) == 0x2808, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_seg_array) == 0x282c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_seg_array) == 0x2850, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_corner_wei_adj_value_array) == 0x2874, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value0_array) == 0x2898, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value1_array) == 0x28bc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value2_array) == 0x28e0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value3_array) == 0x2904, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value4_array) == 0x2928, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_edge_wei_adj_value5_array) == 0x294c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value0_array) == 0x2970, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value1_array) == 0x2994, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value2_array) == 0x29b8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value3_array) == 0x29dc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value4_array) == 0x2a00, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_luma_wei_adj_value5_array) == 0x2a24, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value0_array) == 0x2a48, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value1_array) == 0x2a6c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value2_array) == 0x2a90, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value3_array) == 0x2ab4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value4_array) == 0x2ad8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_dtb_wei_adj_value5_array) == 0x2afc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value0_array) == 0x2b20, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value1_array) == 0x2b44, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value2_array) == 0x2b68, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value3_array) == 0x2b8c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value4_array) == 0x2bb0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ass_wei_adj_value5_array) == 0x2bd4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value0_array) == 0x2bf8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value1_array) == 0x2c1c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value2_array) == 0x2c40, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value3_array) == 0x2c64, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value4_array) == 0x2c88, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_wei_adj_value5_array) == 0x2cac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_ave_thres_wdr_array) == 0x2cd0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sad_ass_thres_wdr_array) == 0x2cf4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_b_max_wdr_array) == 0x2d18, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_ref_wei_b_min_wdr_array) == 0x2d3c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_smj_thres_array) == 0x2d60, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_edg_thres_array) == 0x2d84, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_lmt_op_en_array) == 0x2da8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_lmt_wei_array) == 0x2dcc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_ss_wei_array) == 0x2df0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_se_wei_array) == 0x2e14, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_ms_wei_array) == 0x2e38, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_me_wei_array) == 0x2e5c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_lmt_op_en_array) == 0x2e80, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_lmt_wei_array) == 0x2ea4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_ss_wei_array) == 0x2ec8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_se_wei_array) == 0x2eec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_ms_wei_array) == 0x2f10, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_me_wei_array) == 0x2f34, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_bgm_win_opt_array) == 0x2f58, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_bgm_cur_src_array) == 0x2f7c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_bgm_ref_src_array) == 0x2fa0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_bgm_false_thres_array) == 0x2fc4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_bgm_false_step_array) == 0x2fe8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_thres0_array) == 0x300c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_thres1_array) == 0x3030, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_thres2_array) == 0x3054, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_wei0_array) == 0x3078, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_wei1_array) == 0x309c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_wei2_array) == 0x30c0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_edge_wei3_array) == 0x30e4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_cur_fs_wei_array) == 0x3108, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_ref_fs_wei_array) == 0x312c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_seg_array) == 0x3150, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_0_array) == 0x3174, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_16_array) == 0x3198, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_32_array) == 0x31bc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_48_array) == 0x31e0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_64_array) == 0x3204, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_80_array) == 0x3228, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_96_array) == 0x324c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_112_array) == 0x3270, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_128_array) == 0x3294, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_144_array) == 0x32b8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_160_array) == 0x32dc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_176_array) == 0x3300, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_192_array) == 0x3324, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_208_array) == 0x3348, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_224_array) == 0x336c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_240_array) == 0x3390, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_seg_array) == 0x33b4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_0_array) == 0x33d8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_16_array) == 0x33fc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_32_array) == 0x3420, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_48_array) == 0x3444, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_64_array) == 0x3468, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_80_array) == 0x348c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_96_array) == 0x34b0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_112_array) == 0x34d4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_128_array) == 0x34f8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_144_array) == 0x351c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_160_array) == 0x3540, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_176_array) == 0x3564, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_192_array) == 0x3588, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_208_array) == 0x35ac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_224_array) == 0x35d0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_240_array) == 0x35f4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_thres0_array) == 0x3618, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_thres1_array) == 0x363c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_thres2_array) == 0x3660, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_wei0_array) == 0x3684, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_wei1_array) == 0x36a8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_wei2_array) == 0x36cc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_edge_wei3_array) == 0x36f0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_seg_array) == 0x3714, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei0_array) == 0x3738, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei1_array) == 0x375c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei2_array) == 0x3780, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei3_array) == 0x37a4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei4_array) == 0x37c8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei5_array) == 0x37ec, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei6_array) == 0x3810, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei7_array) == 0x3834, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei8_array) == 0x3858, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_smj_thres_array) == 0x387c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_edg_thres0_array) == 0x38a0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_edg_thres1_array) == 0x38c4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_edg_thres2_array) == 0x38e8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_s0_array) == 0x390c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_s1_array) == 0x3930, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_s2_array) == 0x3954, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_s3_array) == 0x3978, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_s0_array) == 0x399c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_s1_array) == 0x39c0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_s2_array) == 0x39e4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_s3_array) == 0x3a08, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_m0_array) == 0x3a2c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_m1_array) == 0x3a50, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_m2_array) == 0x3a74, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_thres_m3_array) == 0x3a98, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_m0_array) == 0x3abc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_m1_array) == 0x3ae0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_m2_array) == 0x3b04, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_false_step_m3_array) == 0x3b28, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sat_lmt_thres_array) == 0x3b4c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sat_lmt_stren_array) == 0x3b70, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_ss_wei_wdr_array) == 0x3b94, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_se_wei_wdr_array) == 0x3bb8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_ms_wei_wdr_array) == 0x3bdc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_cur_me_wei_wdr_array) == 0x3c00, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_ss_wei_wdr_array) == 0x3c24, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_se_wei_wdr_array) == 0x3c48, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_ms_wei_wdr_array) == 0x3c6c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_median_ref_me_wei_wdr_array) == 0x3c90, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_cur_fs_wei_wdr_array) == 0x3cb4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_piir_ref_fs_wei_wdr_array) == 0x3cd8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_144_wdr_array) == 0x3cfc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_160_wdr_array) == 0x3d20, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_176_wdr_array) == 0x3d44, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_192_wdr_array) == 0x3d68, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_208_wdr_array) == 0x3d8c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_224_wdr_array) == 0x3db0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_cur_fus_wei_240_wdr_array) == 0x3dd4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_144_wdr_array) == 0x3df8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_160_wdr_array) == 0x3e1c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_176_wdr_array) == 0x3e40, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_192_wdr_array) == 0x3e64, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_208_wdr_array) == 0x3e88, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_224_wdr_array) == 0x3eac, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fspa_ref_fus_wei_240_wdr_array) == 0x3ed0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei0_wdr_array) == 0x3ef4, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei1_wdr_array) == 0x3f18, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei2_wdr_array) == 0x3f3c, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei3_wdr_array) == 0x3f60, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei4_wdr_array) == 0x3f84, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei5_wdr_array) == 0x3fa8, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei6_wdr_array) == 0x3fcc, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei7_wdr_array) == 0x3ff0, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_fiir_fus_wei8_wdr_array) == 0x4014, "t23_mdns_tuning");
_Static_assert(offsetof(struct t23_mdns_tuning, mdns_c_sat_nml_stren_array) == 0x4038, "t23_mdns_tuning");

/* t23_ae_tuning: block read by tiziano_ae_params_refresh (offsets asserted) */
struct t23_ae_tuning {
	uint32_t _ae_parameter[42];	/* 0x0 */
	uint32_t ae_exp_th[20];	/* 0xa8 */
	uint32_t _AePointPos[2];	/* 0xf8 */
	uint32_t _exp_parameter[11];	/* 0x100 */
	uint32_t ae_ev_step[5];	/* 0x12c */
	uint32_t ae_stable_tol[4];	/* 0x140 */
	uint32_t ae0_ev_list[10];	/* 0x150 */
	uint32_t _lum_list[10];	/* 0x178 */
	uint32_t _at_list[10];	/* 0x1a0 */
	uint32_t _deflicker_para[3];	/* 0x1c8 */
	uint32_t _flicker_t[6];	/* 0x1d4 */
	uint32_t _scene_para[11];	/* 0x1ec */
	uint32_t ae_scene_mode_th[4];	/* 0x218 */
	uint32_t _log2_lut[20];	/* 0x228 */
	uint32_t _weight_lut[20];	/* 0x278 */
	uint32_t _ae_zone_weight[225];	/* 0x2c8 */
	uint32_t _scene_roui_weight[225];	/* 0x64c */
	uint32_t _scene_roi_weight[225];	/* 0x9d0 */
	uint32_t _ae_result[6];	/* 0xd54 */
	uint32_t _ae_stat[5];	/* 0xd6c */
	uint32_t _ae_wm_q[15];	/* 0xd80 */
	uint32_t ae_comp_param[6];	/* 0xdbc */
	uint32_t ae_comp_ev_list[10];	/* 0xdd4 */
	uint32_t ae_comp_at_list[10];	/* 0xdfc */
	uint32_t ae_extra_at_list[10];	/* 0xe24 */
	uint32_t ae1_ev_list[10];	/* 0xe4c */
	uint32_t ae0_ev_list_wdr[10];	/* 0xe74 */
	uint32_t _lum_list_wdr[10];	/* 0xe9c */
	uint32_t _at_list_wdr[10];	/* 0xec4 */
	uint32_t _scene_para_wdr[11];	/* 0xeec */
	uint32_t ae_scene_mode_th_wdr[4];	/* 0xf18 */
	uint32_t ae_comp_param_wdr[6];	/* 0xf28 */
	uint32_t ae_extra_at_list_wdr[10];	/* 0xf40 */
	uint32_t ae1_comp_ev_list[10];	/* 0xf68 */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_ae_tuning, _ae_parameter) == 0x0, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_exp_th) == 0xa8, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _AePointPos) == 0xf8, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _exp_parameter) == 0x100, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_ev_step) == 0x12c, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_stable_tol) == 0x140, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae0_ev_list) == 0x150, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _lum_list) == 0x178, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _at_list) == 0x1a0, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _deflicker_para) == 0x1c8, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _flicker_t) == 0x1d4, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _scene_para) == 0x1ec, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_scene_mode_th) == 0x218, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _log2_lut) == 0x228, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _weight_lut) == 0x278, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _ae_zone_weight) == 0x2c8, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _scene_roui_weight) == 0x64c, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _scene_roi_weight) == 0x9d0, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _ae_result) == 0xd54, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _ae_stat) == 0xd6c, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _ae_wm_q) == 0xd80, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_comp_param) == 0xdbc, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_comp_ev_list) == 0xdd4, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_comp_at_list) == 0xdfc, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_extra_at_list) == 0xe24, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae1_ev_list) == 0xe4c, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae0_ev_list_wdr) == 0xe74, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _lum_list_wdr) == 0xe9c, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _at_list_wdr) == 0xec4, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, _scene_para_wdr) == 0xeec, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_scene_mode_th_wdr) == 0xf18, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_comp_param_wdr) == 0xf28, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae_extra_at_list_wdr) == 0xf40, "t23_ae_tuning");
_Static_assert(offsetof(struct t23_ae_tuning, ae1_comp_ev_list) == 0xf68, "t23_ae_tuning");

/* t23_msca_tuning: block read by tisp_msca_params_refresh (offsets asserted) */
struct t23_msca_tuning {
	uint32_t msca_ch0_scale_paras[8];	/* 0x0 */
	uint32_t msca_ch1_scale_paras[8];	/* 0x20 */
	uint32_t msca_ch2_scale_paras[8];	/* 0x40 */
	uint32_t msca_ch0_scale_ctl_h[2];	/* 0x60 */
	uint32_t msca_ch0_scale_ctl_w[2];	/* 0x68 */
	uint32_t msca_ch1_scale_ctl_h[2];	/* 0x70 */
	uint32_t msca_ch1_scale_ctl_w[2];	/* 0x78 */
	uint32_t msca_ch2_scale_ctl_h[2];	/* 0x80 */
	uint32_t msca_ch2_scale_ctl_w[2];	/* 0x88 */
	uint8_t msca_ch_work[3];	/* 0x90 */
	uint8_t msca_ch_out[6];	/* 0x93 */
	uint8_t msca_ch_ctl_mode[6];	/* 0x99 */
	uint8_t msca_ch_uv_type[3];	/* 0x9f */
} __attribute__((packed));
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch0_scale_paras) == 0x0, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch1_scale_paras) == 0x20, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch2_scale_paras) == 0x40, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch0_scale_ctl_h) == 0x60, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch0_scale_ctl_w) == 0x68, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch1_scale_ctl_h) == 0x70, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch1_scale_ctl_w) == 0x78, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch2_scale_ctl_h) == 0x80, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch2_scale_ctl_w) == 0x88, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch_work) == 0x90, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch_out) == 0x93, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch_ctl_mode) == 0x99, "t23_msca_tuning");
_Static_assert(offsetof(struct t23_msca_tuning, msca_ch_uv_type) == 0x9f, "t23_msca_tuning");

