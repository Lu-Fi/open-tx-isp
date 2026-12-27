# hand spec (openimp #2505): vendor tisp_lce_curve_init_default (tx-isp-t40.ko b311092b, 0x4ba14).  The generated spec has a
# random word as the parameter block pointer: every case faults on its first store.  Here both sensors have a block.
tisp_lce_curve_init_default tisp_lce_curve_init_default none u32
tisp_lce_curve_init_default tisp_lce_curve_init_default none r:0:1
CALLS tisp_lce_write_all_reg:1
GLOBAL lce_main_save_para lce_main_save_para 4 p:0:13876
GLOBAL lce_seco_save_para lce_seco_save_para 4 p:0:13876
