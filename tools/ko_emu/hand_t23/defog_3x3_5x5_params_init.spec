# hand state spec (openimp #1632): oracle_auto --hand tools/ko_emu/hand_t23 --only defog_3x3_5x5_params_init; vmalloc returns a heap block (=alloc: the success path; the auto spec returns NULL, where stock dereferences it), sizes bounded so a case stays far below the instruction budget
defog_3x3_5x5_params_init defog_3x3_5x5_params_init v0 r:0:300 r:0:300
# RUN-VENDOR private_vfree private_vmalloc
CALLS vmalloc:1=alloc defog_wei_interpcot:4 vfree:1
KEEPV1
GLOBAL defog_rgbra_list defog_rgbra_list 36
GLOBAL param_defog_cent3_w_dis_array_tmp param_defog_cent3_w_dis_array_tmp 96
GLOBAL param_defog_cent5_w_dis_array_tmp param_defog_cent5_w_dis_array_tmp 124
